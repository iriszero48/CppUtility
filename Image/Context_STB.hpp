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
 * @note @c MultiStbContext::At 返回 @c ImageView / @c ConstImageView ；支持 @c Create(n,w,h) 与深拷贝。
 * @note 像素：Gray/Gray16/RGB/RGB16/RGB32f/RGBA/RGBA16；多帧子图仅 Gray/RGB/RGBA。
 */

#ifdef CU_IMG_HAS_STB
#include "Color.hpp"
#include "IContext.hpp"
#include "ImageView.hpp"
#include "Exception.hpp"

#include <stb_image.h>
#include <stb_image_resize2.h>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

namespace CuImg
{
	/** @brief STB 像素释放：区分 @c stbi_image_free 、@c delete[] 与外部视图。 */
	struct StbPixelDeleter
	{
		/** @brief 缓冲分配来源。 */
		enum class Alloc : std::uint8_t
		{
			Stbi, /**< stb_image 分配，用 @c stbi_image_free 释放 */
			New,  /**< @c new[] 分配，用 @c delete[] 释放 */
			View  /**< 外部视图，不释放 */
		} alloc = Alloc::Stbi; /**< [inout] 当前缓冲的释放方式 */

		/**
		 * @brief 按 @c alloc 释放像素指针。
		 * @param[in] p 待释放指针；空指针无操作
		 */
		template <typename U>
		void operator()(U *p) const noexcept
		{
			if (!p)
				return;
			if (alloc == Alloc::Stbi)
				stbi_image_free(p);
			else if (alloc == Alloc::New)
				delete[] p;
			// View: no-op
		}
	};

	/** @brief STB @c stbir 缩放选项。 */
	struct StbResizeOptions
	{
		stbir_edge Edge = STBIR_EDGE_CLAMP; /**< [in] 采样越界时的边缘处理 */
		stbir_filter Filter = STBIR_FILTER_DEFAULT; /**< [in] 重采样滤波器 */
	};

	namespace Detail::STB
	{
		template <typename T>
		struct ToStbirLayout
		{
		};
		template <>
		struct ToStbirLayout<CuGray>
		{
			static constexpr stbir_pixel_layout Value() { return STBIR_1CHANNEL; }
		};
		template <>
		struct ToStbirLayout<CuRGB>
		{
			static constexpr stbir_pixel_layout Value() { return STBIR_RGB; }
		};
		template <>
		struct ToStbirLayout<CuBGR>
		{
			static constexpr stbir_pixel_layout Value() { return STBIR_BGR; }
		};
		template <>
		struct ToStbirLayout<CuRGBA>
		{
			static constexpr stbir_pixel_layout Value() { return STBIR_RGBA; }
		};
		template <>
		struct ToStbirLayout<CuGray16>
		{
			static constexpr stbir_pixel_layout Value() { return STBIR_1CHANNEL; }
		};
		template <>
		struct ToStbirLayout<CuRGB16>
		{
			static constexpr stbir_pixel_layout Value() { return STBIR_RGB; }
		};
		template <>
		struct ToStbirLayout<CuRGBA16>
		{
			static constexpr stbir_pixel_layout Value() { return STBIR_RGBA; }
		};
		template <>
		struct ToStbirLayout<CuRGB32f>
		{
			static constexpr stbir_pixel_layout Value() { return STBIR_RGB; }
		};

		template <typename T>
		constexpr stbir_datatype StbirType()
		{
			if constexpr (std::is_same_v<typename T::Type, float>)
				return STBIR_TYPE_FLOAT;
			else if constexpr (sizeof(typename T::Type) == 2)
				return STBIR_TYPE_UINT16;
			else
				return STBIR_TYPE_UINT8;
		}

		template <typename T>
		void StbirResizeBytes(const std::uint8_t *src, const size_t sw, const size_t sh, const size_t sstride,
							  std::uint8_t *dst, const size_t dw, const size_t dh, const size_t dstride,
							  const StbResizeOptions &opt)
		{
			const void *ok = stbir_resize(src, static_cast<int>(sw), static_cast<int>(sh), static_cast<int>(sstride), dst,
										  static_cast<int>(dw), static_cast<int>(dh), static_cast<int>(dstride),
										  ToStbirLayout<T>::Value(), StbirType<T>(), opt.Edge, opt.Filter);
			if (!ok)
				throw CuImg_StdException(u8"StbContext::Resize: stbir_resize failed");
		}
	}

	/**
	 * @brief STB 拥有像素缓冲的连续图像上下文。
	 * @tparam T 像素类型
	 * @note @c Create 以 @c new[] 分配；拷贝为 Create + 像素深拷贝（结果始终为 New 分配）。
	 */
	template <typename T>
	struct StbContext : IImageContext<StbContext<T>, T>,
						ICreateable<StbContext<T>>,
						ICreateReferenceable<StbContext<T>>,
						IResizeable<StbContext<T>>
	{
		using ChanType = typename T::Type; /**< 像素分量类型 */
		using PixelPtr = std::unique_ptr<ChanType[], StbPixelDeleter>; /**< 带自定义 deleter 的像素指针 */

		/** @brief 加载侧信息。 */
		struct LoadInfo
		{
			int ChannelsInFile = 0; /**< [out] 文件中原始通道数（加载后由库写入） */
		} Info{}; /**< [inout] STB 加载元数据 */

		/** @brief STB 保存参数。 */
		struct SaveParam
		{
			int JpgQuality = 100; /**< [in] JPEG 质量 1–100 */
		} Param{}; /**< [inout] STB 保存选项 */

		PixelPtr ImageData{}; /**< [inout] 拥有型或外部视图像素缓冲 */
		size_t ImageWidth = 0; /**< [inout] 图像宽度（像素） */
		size_t ImageHeight = 0; /**< [inout] 图像高度（像素） */
		size_t ImageLinesize = 0; /**< [inout] 行跨度；0 表示 @c Width()*ColorSize() */

		/** @brief 默认构造空上下文。 */
		StbContext() = default;
		/** @brief 深拷贝构造（@c Create + 像素复制）。 @param[in] other 源上下文 */
		StbContext(const StbContext &other) { copyFrom(other); }
		/** @brief 深拷贝赋值。 @param[in] other 源上下文 @return *this */
		StbContext &operator=(const StbContext &other)
		{
			if (this != &other)
				copyFrom(other);
			return *this;
		}
		/** @brief 移动构造。 */
		StbContext(StbContext &&) noexcept = default;
		/** @brief 移动赋值。 @return *this */
		StbContext &operator=(StbContext &&) noexcept = default;
		~StbContext() = default;

		/**
		 * @brief 空白建图（@c new[] 零初始化）；字节数 = linesize × height。
		 * @param[in] width 宽度
		 * @param[in] height 高度
		 */
		void Create(const size_t width, const size_t height)
		{
			ImageWidth = width;
			ImageHeight = height;
			ImageLinesize = 0;
			Info = {};
			const size_t bytes = Linesize() * height;
			ImageData = PixelPtr(new ChanType[bytes / sizeof(ChanType)]{}, StbPixelDeleter{StbPixelDeleter::Alloc::New});
		}

		/**
		 * @brief 绑定外部缓冲为视图（不释放）。
		 * @param[in] data 像素区
		 * @param[in] width 宽度
		 * @param[in] height 高度
		 * @param[in] linesize 行字节跨度
		 */
		void Create(std::uint8_t *data, const size_t width, const size_t height, const size_t linesize)
		{
			ImageWidth = width;
			ImageHeight = height;
			ImageLinesize = linesize;
			Info = {};
			ImageData = PixelPtr(reinterpret_cast<ChanType *>(data), StbPixelDeleter{StbPixelDeleter::Alloc::View});
		}

		/**
		 * @brief 接管 @c stbi_load* 返回的缓冲。
		 * @param[in] pixels @c stbi 分配的像素指针
		 * @param[in] width 宽度
		 * @param[in] height 高度
		 */
		void AdoptStbi(ChanType *pixels, const size_t width, const size_t height)
		{
			ImageWidth = width;
			ImageHeight = height;
			ImageLinesize = 0;
			ImageData = PixelPtr(pixels, StbPixelDeleter{StbPixelDeleter::Alloc::Stbi});
		}

		/** @brief 以 @c *this 为源缩放到 @p w×@p h ，返回新上下文（默认 @c stbir 选项；不修改 @c *this ）。 @param[in] w 目标宽度 @param[in] h 目标高度 @return 新 @c StbContext */
		[[nodiscard]] StbContext Resize(const size_t w, const size_t h) const
		{
			return Resize(w, h, StbResizeOptions{});
		}
		/**
		 * @brief 以 @c *this 为源缩放，返回新上下文（不修改 @c *this ）。
		 * @param[in] w 目标宽度
		 * @param[in] h 目标高度
		 * @param[in] opt @c stbir 选项
		 * @return 新 @c StbContext
		 */
		[[nodiscard]] StbContext Resize(const size_t w, const size_t h, const StbResizeOptions &opt) const
		{
			StbContext out{};
			Resize(out, w, h, opt);
			return out;
		}
		/** @brief 原地缩放 @c *this （源即自身，默认选项）。 @param[in] w 目标宽度 @param[in] h 目标高度 */
		void ResizeInplace(const size_t w, const size_t h) { ResizeInplace(w, h, StbResizeOptions{}); }
		/** @brief 原地缩放 @c *this （源即自身）。 @param[in] w 目标宽度 @param[in] h 目标高度 @param[in] opt 缩放选项 */
		void ResizeInplace(const size_t w, const size_t h, const StbResizeOptions &opt)
		{
			StbContext tmp{};
			Resize(tmp, w, h, opt);
			*this = std::move(tmp);
		}
		/** @brief 以 @c *this 为源缩放写入 @p dest （默认选项；不修改 @c *this ）。 @tparam DestCtx 可写目标上下文 */
		template <typename DestCtx>
		void Resize(DestCtx &dest, const size_t w, const size_t h) const
		{
			Resize(dest, w, h, StbResizeOptions{});
		}
		/**
		 * @brief 以 @c *this 为源缩放写入 @p dest （不修改 @c *this ）。
		 * @tparam DestCtx 可写连续缓冲目标（须 @c Createable ）
		 * @param[out] dest 输出上下文
		 * @param[in] w 目标宽度
		 * @param[in] h 目标高度
		 * @param[in] opt 缩放选项
		 */
		template <typename DestCtx>
		void Resize(DestCtx &dest, const size_t w, const size_t h, const StbResizeOptions &opt) const
		{
			if (w == 0 || h == 0)
				throw CuImg_StdException(u8"StbContext::Resize: zero size");
			if constexpr (std::is_same_v<DestCtx, StbContext>)
			{
				dest.Create(w, h);
				Detail::STB::StbirResizeBytes<T>(DataBytes(), Width(), Height(), Linesize(), dest.DataBytes(), w, h,
												 dest.Linesize(), opt);
			}
			else
			{
				static_assert(Createable<DestCtx> && ContinuousBufferContext<DestCtx>,
							  "StbContext::Resize dest must be Createable continuous context");
				if (dest.Width() != w || dest.Height() != h)
					dest.Create(w, h);
				Detail::STB::StbirResizeBytes<T>(DataBytes(), Width(), Height(), Linesize(), dest.DataBytes(), w, h,
												 dest.Linesize(), opt);
			}
		}
		/**
		 * @brief 以 @p src 为源缩放写入 @c *this 。
		 * @tparam SrcCtx 连续缓冲源上下文
		 * @param[in] src 源图像
		 * @param[in] w 目标宽度
		 * @param[in] h 目标高度
		 * @param[in] opt 缩放选项
		 */
		template <typename SrcCtx>
			requires ContinuousBufferContext<SrcCtx>
		void ResizeInplace(const SrcCtx &src, const size_t w, const size_t h, const StbResizeOptions &opt = {})
		{
			if (w == 0 || h == 0)
				throw CuImg_StdException(u8"StbContext::Resize: zero size");
			Create(w, h);
			Detail::STB::StbirResizeBytes<T>(src.DataBytes(), src.Width(), src.Height(), src.Linesize(), DataBytes(), w, h,
											 Linesize(), opt);
		}

		/** @brief 像素区起始字节指针。 @return 见 @brief 。 */
		[[nodiscard]] const std::uint8_t *DataBytes() const { return reinterpret_cast<const std::uint8_t *>(ImageData.get()); }
		/** @brief 像素区起始字节指针。 @return 见 @brief 。 */
		[[nodiscard]] std::uint8_t *DataBytes() { return reinterpret_cast<std::uint8_t *>(ImageData.get()); }
		/** @brief 图像宽度（像素）。 @return 见 @brief 。 */
		[[nodiscard]] size_t Width() const { return ImageWidth; }
		/** @brief 图像高度（像素）。 @return 见 @brief 。 */
		[[nodiscard]] size_t Height() const { return ImageHeight; }
		/** @brief 像素区总字节数。 @return 见 @brief 。 */
		[[nodiscard]] size_t Size() const { return Linesize() * ImageHeight; }
		/** @brief 像素总数。 @return 见 @brief 。 */
		[[nodiscard]] size_t Count() const { return Width() * Height(); }
		/** @brief 单行字节跨度。 @return 见 @brief 。 */
		[[nodiscard]] size_t Linesize() const
		{
			return ImageLinesize != 0 ? ImageLinesize : Width() * T::ColorSize();
		}
		/** @brief 是否无有效图像数据。 @return 见 @brief 。 */
		[[nodiscard]] bool Empty() const { return ImageData == nullptr; }

		/** @brief 后端原生对象。 @return 见 @brief 。 */
		[[nodiscard]] const ChanType *Raw() const { return ImageData.get(); }
		/** @brief 后端原生对象。 @return 见 @brief 。 */
		[[nodiscard]] ChanType *Raw() { return ImageData.get(); }

		/** @brief 加载侧信息。 @return 见 @brief 。 */
		[[nodiscard]] const LoadInfo &GetInfo() const { return Info; }
		/** @brief 加载侧信息。 @return 见 @brief 。 */
		[[nodiscard]] LoadInfo &GetInfo() { return Info; }
		/** @brief 保存参数。 @return 见 @brief 。 */
		[[nodiscard]] const SaveParam &GetParam() const { return Param; }
		/** @brief 保存参数。 @return 见 @brief 。 */
		[[nodiscard]] SaveParam &GetParam() { return Param; }

	private:
		void copyFrom(const StbContext &other)
		{
			if (other.Empty())
			{
				ImageData.reset();
				ImageWidth = ImageHeight = 0;
				ImageLinesize = 0;
				Info = other.Info;
				Param = other.Param;
				return;
			}
			Create(other.Width(), other.Height());
			Info = other.Info;
			Param = other.Param;
			if (other.Linesize() == Linesize())
				std::copy_n(other.DataBytes(), other.Size(), DataBytes());
			else
			{
				for (size_t y = 0; y < other.Height(); ++y)
					std::copy_n(other.DataBytes() + y * other.Linesize(), Width() * T::ColorSize(),
								DataBytes() + y * Linesize());
			}
		}
	};

	template <typename T>
	/**
	 * @brief STB 多帧容器；@c Size() 为帧数。
	 * @tparam T 仅支持 CuGray / CuRGB / CuRGBA
	 * @note @c At(i) 返回 @c ImageView&lt;T&gt; / @c ConstImageView&lt;T&gt;。
	 * @note @c Create(n,w,h) 以 @c new[] 分配连续多帧缓冲；拷贝为深拷贝。
	 */
	struct MultiStbContext : IMultiImageContext<MultiStbContext<T>, ImageView<T>>,
							 IMultiCreateable<MultiStbContext<T>>
	{
		static_assert(std::is_same_v<T, CuGray> || std::is_same_v<T, CuRGB> || std::is_same_v<T, CuRGBA>,
					  "MultiStbContext supports Gray/RGB/RGBA");

		/** @brief 多帧加载信息（含 GIF 帧延时）。 */
		struct LoadInfo
		{
			int ChannelsInFile = 0; /**< [out] 文件中原始通道数（加载后由库写入） */
			std::vector<int> Delays{}; /**< [out] 各帧延时（毫秒，来自 stbi GIF） */
		};

		/** @brief 多帧保存参数占位。 */
		struct SaveParam
		{
		};

		/** @brief 多帧 GIF 等共享的连续像素块与元数据。 */
		struct RawData
		{
			std::unique_ptr<stbi_uc[], StbPixelDeleter> Pixels{}; /**< [inout] 多帧连续字节缓冲 */
			int Width = 0; /**< [inout] 单帧宽度 */
			int Height = 0; /**< [inout] 单帧高度 */
			int FrameCount = 0; /**< [inout] 帧数 */
			LoadInfo Info{}; /**< [inout] 加载信息 */
			SaveParam Param{}; /**< [inout] 保存参数 */

			/** @brief 默认构造空数据块。 */
			RawData() = default;
			RawData(const RawData &) = delete;
			RawData &operator=(const RawData &) = delete;
			RawData(RawData &&) noexcept = default;
			RawData &operator=(RawData &&) noexcept = default;
			~RawData() = default;

			/** @brief 清空像素缓冲与元数据。 */
			void Reset()
			{
				Pixels.reset();
				Width = Height = FrameCount = 0;
				Info = {};
			}

			/** @brief 接管 @c stbi_load* 返回的多帧连续缓冲。 @param[in] pixels 像素区 @param[in] width 单帧宽 @param[in] height 单帧高 @param[in] frames 帧数 */
			void AdoptStbi(stbi_uc *pixels, const int width, const int height, const int frames)
			{
				Pixels = std::unique_ptr<stbi_uc[], StbPixelDeleter>(pixels, StbPixelDeleter{StbPixelDeleter::Alloc::Stbi});
				Width = width;
				Height = height;
				FrameCount = frames;
			}

			/** @brief 分配 @p n 帧 @c new[] 零初始化连续缓冲。 @param[in] n 帧数 @param[in] width 单帧宽 @param[in] height 单帧高 */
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

		/** @brief 默认构造空容器。 */
		MultiStbContext() = default;
		/** @brief 深拷贝多帧缓冲。 @param[in] other 源容器 */
		MultiStbContext(const MultiStbContext &other) { copyFrom(other); }
		/** @brief 深拷贝赋值。 @param[in] other 源容器 @return *this */
		MultiStbContext &operator=(const MultiStbContext &other)
		{
			if (this != &other)
				copyFrom(other);
			return *this;
		}
		/** @brief 移动构造。 */
		MultiStbContext(MultiStbContext &&) noexcept = default;
		/** @brief 移动赋值。 @return *this */
		MultiStbContext &operator=(MultiStbContext &&) noexcept = default;

		/**
		 * @brief 分配 @p n 帧 STB 连续缓冲。
		 * @param[in] n 帧数
		 * @param[in] width 单帧宽度
		 * @param[in] height 单帧高度
		 */
		void Create(const size_t n, const size_t width, const size_t height)
		{
			raw_.Create(n, width, height);
		}

		/** @brief 可写多帧 @c RawData 。 @return 见 @brief 。 */
		[[nodiscard]] RawData &Raw() { return raw_; }
		/** @brief 只读多帧 @c RawData 。 @return 见 @brief 。 */
		[[nodiscard]] const RawData &Raw() const { return raw_; }

		/** @brief GIF 各帧延时（毫秒）。 @return 延时列表引用 */
		[[nodiscard]] const std::vector<int> &GetDelays() const { return raw_.Info.Delays; }

		/** @brief 加载侧信息。 @return 见 @brief 。 */
		[[nodiscard]] const LoadInfo &GetInfo() const { return raw_.Info; }
		/** @brief 加载侧信息。 @return 见 @brief 。 */
		[[nodiscard]] LoadInfo &GetInfo() { return raw_.Info; }
		/** @brief 保存参数。 @return 见 @brief 。 */
		[[nodiscard]] const SaveParam &GetParam() const { return raw_.Param; }
		/** @brief 保存参数。 @return 见 @brief 。 */
		[[nodiscard]] SaveParam &GetParam() { return raw_.Param; }

		/** @brief 帧数。 @return 见 @brief 。 */
		[[nodiscard]] size_t Size() const { return static_cast<size_t>(raw_.FrameCount); }
		/** @brief 是否无有效图像数据。 @return 见 @brief 。 */
		[[nodiscard]] bool Empty() const { return raw_.FrameCount == 0 || !raw_.Pixels; }

		/**
		 * @brief 取得第 @p index 帧子图视图。
		 * @param[in] index 帧索引
		 * @return @c ImageView
		 */
		[[nodiscard]] ImageView<T> At(const size_t index)
		{
			if (index >= Size())
				throw CuImg_StdException(u8"MultiStbContext index out of range");
			if (!raw_.Pixels)
				return {};
			const size_t frameBytes = static_cast<size_t>(raw_.Width) * T::ColorSize() * static_cast<size_t>(raw_.Height);
			auto *ptr = reinterpret_cast<std::uint8_t *>(raw_.Pixels.get() + index * frameBytes);
			return ImageView<T>(ptr, static_cast<size_t>(raw_.Width), static_cast<size_t>(raw_.Height),
								static_cast<size_t>(raw_.Width) * T::ColorSize());
		}
		/** @brief 只读取得帧视图。 @param[in] index 帧索引 @return @c ConstImageView */
		[[nodiscard]] ConstImageView<T> At(const size_t index) const
		{
			if (index >= Size())
				throw CuImg_StdException(u8"MultiStbContext index out of range");
			if (!raw_.Pixels)
				return {};
			const size_t frameBytes = static_cast<size_t>(raw_.Width) * T::ColorSize() * static_cast<size_t>(raw_.Height);
			const auto *ptr = reinterpret_cast<const std::uint8_t *>(raw_.Pixels.get() + index * frameBytes);
			return ConstImageView<T>(ptr, static_cast<size_t>(raw_.Width), static_cast<size_t>(raw_.Height),
									static_cast<size_t>(raw_.Width) * T::ColorSize());
		}

	private:
		RawData raw_{};

		void copyFrom(const MultiStbContext &other)
		{
			if (other.Empty())
			{
				raw_.Reset();
				raw_.Param = {};
				return;
			}
			Create(other.Size(), static_cast<size_t>(other.raw_.Width), static_cast<size_t>(other.raw_.Height));
			raw_.Info = other.raw_.Info;
			raw_.Param = other.raw_.Param;
			const size_t frameBytes = static_cast<size_t>(other.raw_.Width) * T::ColorSize() *
									 static_cast<size_t>(other.raw_.Height);
			std::copy_n(other.raw_.Pixels.get(), other.Size() * frameBytes, raw_.Pixels.get());
		}
	};
}
#endif // CU_IMG_HAS_STB
