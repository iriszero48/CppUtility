#pragma once

/**
 * @file Context_STB.hpp
 * @brief STB（stb_image）连续缓冲与 GIF 多帧上下文。
 *
 * @par 启用宏
 * - @c CU_IMG_HAS_STB ：启用本头内容。
 *
 * @par 特殊初始化（必须）
 * 在**恰好一个**翻译单元中，于包含 @c stb_image.h 之前定义：
 * @code
 * #define STB_IMAGE_IMPLEMENTATION
 * #include <stb_image.h>
 * @endcode
 * 库头文件**不会**定义 @c STB_IMAGE_IMPLEMENTATION（避免多 TU 重复符号）。
 *
 * @note 缓冲由 @c std::unique_ptr 持有：load 路径用 @c stbi_image_free ，@c Create 路径用 @c new[] / @c delete[] 。
 * @note @c StbSubImageContext 为共享缓冲上的引用视图（浅拷贝）；@c MultiStbContext 支持 @c Create(n,w,h) 与深拷贝。
 * @note 像素：Gray/Gray16/RGB/RGB16/RGB32f/RGBA/RGBA16；多帧子图仅 Gray/RGB/RGBA。
 */

#ifdef CU_IMG_HAS_STB
#include "Color.hpp"
#include "IContext.hpp"
#include "Exception.hpp"

#include <stb_image.h>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

namespace CuImg
{
	/** @brief STB 像素释放：区分 @c stbi_image_free 与 @c delete[] 。 */
	struct StbPixelDeleter
	{
		enum class Alloc : std::uint8_t
		{
			Stbi,
			New
		} alloc = Alloc::Stbi;

		template <typename U>
		void operator()(U *p) const noexcept
		{
			if (!p)
				return;
			if (alloc == Alloc::Stbi)
				stbi_image_free(p);
			else
				delete[] p;
		}
	};

	/**
	 * @brief STB 拥有像素缓冲的连续图像上下文。
	 * @tparam T 像素类型
	 * @note @c Create 以 @c new[] 分配；拷贝为 Create + 像素深拷贝（结果始终为 New 分配）。
	 */
	template <typename T>
	struct StbContext : IImageContext<StbContext<T>, T>, ICreateable<StbContext<T>>
	{
		using ChanType = typename T::Type;
		using PixelPtr = std::unique_ptr<ChanType[], StbPixelDeleter>;

		/** @brief 加载侧信息。 */
		struct LoadInfo
		{
			int ChannelsInFile = 0; /**< 文件中原始通道数 */
		} Info{};

		/** @brief 保存参数。 */
		struct SaveParam
		{
			int JpgQuality = 100; /**< JPEG 质量 1–100 */
		} Param{};

		PixelPtr ImageData{};
		size_t ImageWidth = 0;
		size_t ImageHeight = 0;

		StbContext() = default;
		StbContext(const StbContext &other) { copyFrom(other); }
		StbContext &operator=(const StbContext &other)
		{
			if (this != &other)
				copyFrom(other);
			return *this;
		}
		StbContext(StbContext &&) noexcept = default;
		StbContext &operator=(StbContext &&) noexcept = default;
		~StbContext() = default;

		/** @brief 空白建图（@c new[] 零初始化）；字节数 = linesize × height。 */
		void Create(const size_t width, const size_t height)
		{
			ImageWidth = width;
			ImageHeight = height;
			Info = {};
			const size_t bytes = Linesize() * height;
			ImageData = PixelPtr(new ChanType[bytes / sizeof(ChanType)]{}, StbPixelDeleter{StbPixelDeleter::Alloc::New});
		}

		/** @brief 接管 @c stbi_load* 返回的缓冲。 */
		void AdoptStbi(ChanType *pixels, const size_t width, const size_t height)
		{
			ImageWidth = width;
			ImageHeight = height;
			ImageData = PixelPtr(pixels, StbPixelDeleter{StbPixelDeleter::Alloc::Stbi});
		}

		[[nodiscard]] const std::uint8_t *DataBytes() const { return reinterpret_cast<const std::uint8_t *>(ImageData.get()); }
		[[nodiscard]] std::uint8_t *DataBytes() { return reinterpret_cast<std::uint8_t *>(ImageData.get()); }
		[[nodiscard]] size_t Width() const { return ImageWidth; }
		[[nodiscard]] size_t Height() const { return ImageHeight; }
		[[nodiscard]] size_t Size() const { return Linesize() * ImageHeight; }
		[[nodiscard]] size_t Count() const { return Width() * Height(); }
		[[nodiscard]] size_t Linesize() const { return Width() * T::ColorSize(); }
		[[nodiscard]] bool Empty() const { return ImageData == nullptr; }

		[[nodiscard]] const ChanType *Raw() const { return ImageData.get(); }
		[[nodiscard]] ChanType *Raw() { return ImageData.get(); }

		[[nodiscard]] const LoadInfo &GetInfo() const { return Info; }
		[[nodiscard]] LoadInfo &GetInfo() { return Info; }
		[[nodiscard]] const SaveParam &GetParam() const { return Param; }
		[[nodiscard]] SaveParam &GetParam() { return Param; }

	private:
		void copyFrom(const StbContext &other)
		{
			if (other.Empty())
			{
				ImageData.reset();
				ImageWidth = ImageHeight = 0;
				Info = other.Info;
				Param = other.Param;
				return;
			}
			Create(other.Width(), other.Height());
			Info = other.Info;
			Param = other.Param;
			std::copy_n(other.DataBytes(), other.Size(), DataBytes());
		}
	};

	template <typename T>
	/**
	 * @brief STB 多帧中的单帧引用视图（共享 @c RawData，可拷贝，不拥有独立像素缓冲）。
	 * @tparam T 仅支持 CuGray / CuRGB / CuRGBA
	 */
	struct StbSubImageContext : IImageContext<StbSubImageContext<T>, T>
	{
		static_assert(std::is_same_v<T, CuGray> || std::is_same_v<T, CuRGB> || std::is_same_v<T, CuRGBA>,
					  "StbSubImageContext supports Gray/RGB/RGBA");

		using Type = T;
		using ChanType = typename T::Type;

		/** @brief 多帧加载信息（含 GIF 帧延时）。 */
		struct LoadInfo
		{
			int ChannelsInFile = 0;
			std::vector<int> Delays{}; /**< 各帧延时（毫秒，来自 stbi GIF） */
		};

		struct SaveParam
		{
		};

		struct RawData
		{
			std::unique_ptr<stbi_uc[], StbPixelDeleter> Pixels{};
			int Width = 0;
			int Height = 0;
			int FrameCount = 0;
			LoadInfo Info{};
			SaveParam Param{};

			RawData() = default;
			RawData(const RawData &) = delete;
			RawData &operator=(const RawData &) = delete;
			RawData(RawData &&) noexcept = default;
			RawData &operator=(RawData &&) noexcept = default;
			~RawData() = default;

			void Reset()
			{
				Pixels.reset();
				Width = Height = FrameCount = 0;
				Info = {};
			}

			void AdoptStbi(stbi_uc *pixels, const int width, const int height, const int frames)
			{
				Pixels = std::unique_ptr<stbi_uc[], StbPixelDeleter>(pixels, StbPixelDeleter{StbPixelDeleter::Alloc::Stbi});
				Width = width;
				Height = height;
				FrameCount = frames;
			}

			/** @brief 空白多帧缓冲（@c new[] 零初始化）；每帧字节数 = linesize × height。 */
			void Create(const size_t n, const size_t width, const size_t height)
			{
				const size_t frameBytes = width * T::ColorSize() * height;
				Pixels = std::unique_ptr<stbi_uc[], StbPixelDeleter>(new stbi_uc[n * frameBytes]{}, StbPixelDeleter{StbPixelDeleter::Alloc::New});
				Width = static_cast<int>(width);
				Height = static_cast<int>(height);
				FrameCount = static_cast<int>(n);
				Info = {};
				Info.ChannelsInFile = static_cast<int>(T::ComponentCount());
				Info.Delays.assign(n, 0);
			}
		};

		std::shared_ptr<RawData> raw{};
		size_t Index = 0;

		void EnsureRaw()
		{
			if (!raw)
				raw = std::make_shared<RawData>();
		}

		[[nodiscard]] std::shared_ptr<RawData> &Raw()
		{
			EnsureRaw();
			return raw;
		}
		[[nodiscard]] const std::shared_ptr<RawData> &Raw() const { return raw; }

		[[nodiscard]] const LoadInfo &GetInfo() const
		{
			const_cast<StbSubImageContext *>(this)->EnsureRaw();
			return raw->Info;
		}
		[[nodiscard]] LoadInfo &GetInfo()
		{
			EnsureRaw();
			return raw->Info;
		}
		[[nodiscard]] const SaveParam &GetParam() const
		{
			const_cast<StbSubImageContext *>(this)->EnsureRaw();
			return raw->Param;
		}
		[[nodiscard]] SaveParam &GetParam()
		{
			EnsureRaw();
			return raw->Param;
		}

		[[nodiscard]] ChanType *FramePtr()
		{
			if (!raw || !raw->Pixels || Index >= static_cast<size_t>(raw->FrameCount))
				return nullptr;
			
			return reinterpret_cast<ChanType *>(raw->Pixels.get() + Index * Size());
		}

		[[nodiscard]] const ChanType *FramePtr() const
		{
			return const_cast<StbSubImageContext *>(this)->FramePtr();
		}

		[[nodiscard]] const std::uint8_t *DataBytes() const { return reinterpret_cast<const std::uint8_t *>(FramePtr()); }
		[[nodiscard]] std::uint8_t *DataBytes() { return reinterpret_cast<std::uint8_t *>(FramePtr()); }
		[[nodiscard]] size_t Width() const { return raw ? static_cast<size_t>(raw->Width) : 0; }
		[[nodiscard]] size_t Height() const { return raw ? static_cast<size_t>(raw->Height) : 0; }
		[[nodiscard]] size_t Linesize() const { return Width() * T::ColorSize(); }
		[[nodiscard]] size_t Size() const { return Linesize() * Height(); }
		[[nodiscard]] size_t Count() const { return Width() * Height(); }
		[[nodiscard]] bool Empty() const { return FramePtr() == nullptr; }
	};

	template <typename T>
	/**
	 * @brief STB 多帧容器；@c Size() 为帧数。
	 * @tparam T 仅支持 CuGray / CuRGB / CuRGBA
	 * @note 子图 @c At(i) 返回引用视图 @c StbSubImageContext ，共享同一 @c RawData （浅拷贝）。
	 * @note @c Create(n,w,h) 以 @c new[] 分配连续多帧缓冲；拷贝为深拷贝。
	 */
	struct MultiStbContext : IMultiImageContext<MultiStbContext<T>, StbSubImageContext<T>>,
							 IMultiCreateable<MultiStbContext<T>>
	{
		static_assert(std::is_same_v<T, CuGray> || std::is_same_v<T, CuRGB> || std::is_same_v<T, CuRGBA>,
					  "MultiStbContext supports Gray/RGB/RGBA");

		std::shared_ptr<typename StbSubImageContext<T>::RawData> raw{};

		MultiStbContext() = default;
		MultiStbContext(const MultiStbContext &other) { copyFrom(other); }
		MultiStbContext &operator=(const MultiStbContext &other)
		{
			if (this != &other)
				copyFrom(other);
			return *this;
		}
		MultiStbContext(MultiStbContext &&) noexcept = default;
		MultiStbContext &operator=(MultiStbContext &&) noexcept = default;

		void EnsureRaw()
		{
			if (!raw)
				raw = std::make_shared<typename StbSubImageContext<T>::RawData>();
		}

		void Create(const size_t n, const size_t width, const size_t height)
		{
			EnsureRaw();
			raw->Create(n, width, height);
		}

		[[nodiscard]] std::shared_ptr<typename StbSubImageContext<T>::RawData> &Raw()
		{
			EnsureRaw();
			return raw;
		}
		[[nodiscard]] const std::shared_ptr<typename StbSubImageContext<T>::RawData> &Raw() const { return raw; }

		[[nodiscard]] const std::vector<int> &GetDelays() const
		{
			static const std::vector<int> empty{};
			return raw ? raw->Info.Delays : empty;
		}

		[[nodiscard]] const typename StbSubImageContext<T>::LoadInfo &GetInfo() const
		{
			const_cast<MultiStbContext *>(this)->EnsureRaw();
			return raw->Info;
		}
		[[nodiscard]] typename StbSubImageContext<T>::LoadInfo &GetInfo()
		{
			EnsureRaw();
			return raw->Info;
		}
		[[nodiscard]] const typename StbSubImageContext<T>::SaveParam &GetParam() const
		{
			const_cast<MultiStbContext *>(this)->EnsureRaw();
			return raw->Param;
		}
		[[nodiscard]] typename StbSubImageContext<T>::SaveParam &GetParam()
		{
			EnsureRaw();
			return raw->Param;
		}

		[[nodiscard]] size_t Size() const { return raw ? static_cast<size_t>(raw->FrameCount) : 0; }
		[[nodiscard]] bool Empty() const { return !raw || raw->FrameCount == 0 || !raw->Pixels; }

		[[nodiscard]] StbSubImageContext<T> At(const size_t index)
		{
			if (index >= Size())
				throw CuImg_StdException(u8"MultiStbContext index out of range");
			StbSubImageContext<T> sub{};
			sub.raw = raw;
			sub.Index = index;
			return sub;
		}
		[[nodiscard]] StbSubImageContext<T> At(const size_t index) const
		{
			return const_cast<MultiStbContext *>(this)->At(index);
		}

	private:
		void copyFrom(const MultiStbContext &other)
		{
			if (other.Empty())
			{
				raw.reset();
				return;
			}
			Create(other.Size(), static_cast<size_t>(other.raw->Width), static_cast<size_t>(other.raw->Height));
			raw->Info = other.raw->Info;
			raw->Param = other.raw->Param;
			const size_t frameBytes = static_cast<size_t>(other.raw->Width) * T::ColorSize() *
									 static_cast<size_t>(other.raw->Height);
			std::copy_n(other.raw->Pixels.get(), other.Size() * frameBytes, raw->Pixels.get());
		}
	};
}
#endif // CU_IMG_HAS_STB
