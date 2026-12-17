#pragma once

/**
 * @file Context_AdobeDng.hpp
 * @brief Adobe DNG SDK 连续图像上下文（@c dng_simple_image 缓冲）。
 * @par 启用宏
 * - @c CU_IMG_HAS_ADOBE_DNG
 * @note 需 Adobe DNG SDK 头与链接；支持 Gray/Gray16/RGB/RGB16/RGB32f/RGBA/RGBA16。
 */

#ifdef CU_IMG_HAS_ADOBE_DNG

#include "IContext.hpp"
#include "Exception.hpp"
#include "../Assert/Assert.hpp"

#include <dng_auto_ptr.h>
#include <dng_exif.h>
#include <dng_image.h>
#include <dng_memory.h>
#include <dng_pixel_buffer.h>
#include <dng_simple_image.h>
#include <dng_tag_types.h>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <optional>
#include <type_traits>

namespace CuImg
{
	namespace Detail::AdobeDngDetail
	{
		template <typename T>
		inline constexpr bool IsSupportedPixel =
			std::is_same_v<T, CuGray> || std::is_same_v<T, CuGray16> ||
			std::is_same_v<T, CuRGB> || std::is_same_v<T, CuRGB16> || std::is_same_v<T, CuRGB32f> ||
			std::is_same_v<T, CuRGBA> || std::is_same_v<T, CuRGBA16>;

		template <typename Chan>
		inline constexpr uint32 PixelTypeForChan()
		{
			if constexpr (std::is_floating_point_v<Chan>)
			{
				static_assert(sizeof(Chan) == 4, "AdobeDng float channel must be 32-bit");
				return ttFloat;
			}
			else if constexpr (sizeof(Chan) == 1)
				return ttByte;
			else
			{
				static_assert(sizeof(Chan) == 2, "AdobeDng only supports 8/16/32f channels");
				return ttShort;
			}
		}
	}

	template <typename T>
	/** @brief Adobe DNG 简单图像缓冲上下文。 */
	struct AdobeDngContext : IImageContext<AdobeDngContext<T>, T>, ICreateable<AdobeDngContext<T>>
	{
		static_assert(Detail::AdobeDngDetail::IsSupportedPixel<T>,
					  "AdobeDngContext supports Gray/Gray16/RGB/RGB16/RGB32f/RGBA/RGBA16");

		using Type = T; /**< 像素类型 */
		using ChanType = typename T::Type; /**< 分量类型 */

		/** @brief DNG 加载元数据。 */
		struct LoadInfo
		{
			std::optional<dng_exif> Exif{}; /**< [out] 原始 EXIF（@c GetOriginalExif 快照） */
		} Info{}; /**< [inout] 加载侧 EXIF 等 */

		/** @brief DNG/TIFF 写入选项。 */
		struct SaveParam
		{
			uint32 Compression = 1;  /**< [in] TIFF 压缩（@c dng_tag_values.h ，默认未压缩） */
			bool Uncompressed = true; /**< [in] 为 true 时强制未压缩图像数据 */
		} Param{}; /**< [inout] 写出参数 */

		/** @brief 拥有 @c dng_simple_image 与同步的 @c dng_pixel_buffer 视图。 */
		struct RawData
		{
			AutoPtr<dng_image> Image{}; /**< [inout] DNG SDK 图像对象 */
			dng_pixel_buffer Buffer{}; /**< [inout] 与 @c Image 同步的像素缓冲描述符 */

			/** @brief 从 @c dng_simple_image 刷新 @c Buffer 。 */
			void SyncBuffer()
			{
				Buffer = {};
				if (auto *simple = dynamic_cast<dng_simple_image *>(Image.Get()))
					simple->GetPixelBuffer(Buffer);
			}

			/** @brief 释放图像并重置缓冲描述符。 */
			void Reset()
			{
				Image.Reset();
				Buffer = {};
			}

			/**
			 * @brief 接管另一 @c RawData 的图像所有权。
			 * @param[in,out] other 源块（调用后为空）
			 */
			void TakeFrom(RawData &other)
			{
				Image.Reset(other.Image.Release());
				SyncBuffer();
				other.Buffer = {};
			}

			/**
			 * @brief 创建空白 @c dng_simple_image 。
			 * @param[in] width 宽度
			 * @param[in] height 高度
			 */
			void Create(const size_t width, const size_t height)
			{
				CuAssert(width < static_cast<size_t>(std::numeric_limits<int32>::max()) &&
						 height < static_cast<size_t>(std::numeric_limits<int32>::max()));
				const dng_rect bounds(0, 0, static_cast<int32>(height), static_cast<int32>(width));
				Image.Reset(new dng_simple_image(bounds, static_cast<uint32>(T::ComponentCount()),
												 Detail::AdobeDngDetail::PixelTypeForChan<ChanType>(),
												 gDefaultDNGMemoryAllocator));
				SyncBuffer();
			}

			/** @brief 像素区起始字节指针。 @return 见 @brief 。 */
			[[nodiscard]] const std::uint8_t *DataBytes() const
			{
				return Buffer.fData ? reinterpret_cast<const std::uint8_t *>(Buffer.fData) : nullptr;
			}
			/** @brief 像素区起始字节指针。 @return 见 @brief 。 */
			[[nodiscard]] std::uint8_t *DataBytes()
			{
				return Buffer.fData ? reinterpret_cast<std::uint8_t *>(Buffer.fData) : nullptr;
			}
			/** @brief 图像宽度（像素）。 @return 见 @brief 。 */
			[[nodiscard]] size_t Width() const { return Image.Get() ? static_cast<size_t>(Image->Width()) : 0; }
			/** @brief 图像高度（像素）。 @return 见 @brief 。 */
			[[nodiscard]] size_t Height() const { return Image.Get() ? static_cast<size_t>(Image->Height()) : 0; }
			/** @brief 单行字节跨度。 @return 见 @brief 。 */
			[[nodiscard]] size_t Linesize() const
			{
				// fRowStep is in channel samples; IContext expects byte stride.
				return Buffer.fData ? static_cast<size_t>(Buffer.fRowStep) * Buffer.fPixelSize : 0;
			}
			/** @brief 像素区总字节数。 @return 见 @brief 。 */
			[[nodiscard]] size_t Size() const { return Linesize() * Height(); }
			/** @brief 像素总数。 @return 见 @brief 。 */
			[[nodiscard]] size_t Count() const { return Width() * Height(); }
			/** @brief 是否无有效图像数据。 @return 见 @brief 。 */
			[[nodiscard]] bool Empty() const { return !Image.Get() || Width() == 0 || Height() == 0 || !Buffer.fData; }
		} AdobeDngData{}; /**< [inout] 底层 DNG 像素存储 */

		AdobeDngContext() = default;
		/** @brief 深拷贝 DNG 图像。 @param[in] other 源上下文 */
		AdobeDngContext(const AdobeDngContext &other) { copyFrom(other); }
		/** @brief 深拷贝赋值。 @param[in] other 源上下文 @return *this */
		AdobeDngContext &operator=(const AdobeDngContext &other)
		{
			if (this != &other)
				copyFrom(other);
			return *this;
		}

		/** @brief 移动构造。 @param[in] other 源上下文 */
		AdobeDngContext(AdobeDngContext &&other) noexcept
			: Info(other.Info), Param(other.Param)
		{
			AdobeDngData.TakeFrom(other.AdobeDngData);
		}

		/** @brief 移动赋值。 @param[in] other 源上下文 @return *this */
		AdobeDngContext &operator=(AdobeDngContext &&other) noexcept
		{
			if (this != &other)
			{
				Info = other.Info;
				Param = other.Param;
				AdobeDngData.TakeFrom(other.AdobeDngData);
			}
			return *this;
		}

		/** @brief 从 @c dng_simple_image 刷新 @c dng_pixel_buffer 视图。 */
		void SyncBuffer() { AdobeDngData.SyncBuffer(); }
		/**
		 * @brief 分配空白 DNG 简单图像。
		 * @param[in] width 宽度
		 * @param[in] height 高度
		 */
		void Create(const size_t width, const size_t height) { AdobeDngData.Create(width, height); }

		/** @brief 像素区起始字节指针。 @return 见 @brief 。 */
		[[nodiscard]] const std::uint8_t *DataBytes() const { return AdobeDngData.DataBytes(); }
		/** @brief 像素区起始字节指针。 @return 见 @brief 。 */
		[[nodiscard]] std::uint8_t *DataBytes() { return AdobeDngData.DataBytes(); }
		/** @brief 图像宽度（像素）。 @return 见 @brief 。 */
		[[nodiscard]] size_t Width() const { return AdobeDngData.Width(); }
		/** @brief 图像高度（像素）。 @return 见 @brief 。 */
		[[nodiscard]] size_t Height() const { return AdobeDngData.Height(); }
		/** @brief 单行字节跨度。 @return 见 @brief 。 */
		[[nodiscard]] size_t Linesize() const { return AdobeDngData.Linesize(); }
		/** @brief 像素区总字节数。 @return 见 @brief 。 */
		[[nodiscard]] size_t Size() const { return AdobeDngData.Size(); }
		/** @brief 像素总数。 @return 见 @brief 。 */
		[[nodiscard]] size_t Count() const { return AdobeDngData.Count(); }
		/** @brief 是否无有效图像数据。 @return 见 @brief 。 */
		[[nodiscard]] bool Empty() const { return AdobeDngData.Empty(); }

		/** @brief 后端原生对象。 @return 见 @brief 。 */
		[[nodiscard]] const RawData &Raw() const { return AdobeDngData; }
		/** @brief 后端原生对象。 @return 见 @brief 。 */
		[[nodiscard]] RawData &Raw() { return AdobeDngData; }

		/** @brief 只读 SDK 像素缓冲描述符。 @return DNG 像素缓冲 */
		[[nodiscard]] const dng_pixel_buffer &PixelBuffer() const { return AdobeDngData.Buffer; }
		/** @brief 可写像素缓冲描述符。 @return DNG 像素缓冲 */
		[[nodiscard]] dng_pixel_buffer &PixelBuffer() { return AdobeDngData.Buffer; }

		/** @brief 加载侧信息。 @return 见 @brief 。 */
		[[nodiscard]] const LoadInfo &GetInfo() const { return Info; }
		/** @brief 加载侧信息。 @return 见 @brief 。 */
		[[nodiscard]] LoadInfo &GetInfo() { return Info; }
		/** @brief 保存参数。 @return 见 @brief 。 */
		[[nodiscard]] const SaveParam &GetParam() const { return Param; }
		/** @brief 保存参数。 @return 见 @brief 。 */
		[[nodiscard]] SaveParam &GetParam() { return Param; }

	private:
		void copyFrom(const AdobeDngContext &other)
		{
			Info = other.Info;
			Param = other.Param;
			if (other.Empty())
			{
				AdobeDngData.Reset();
				return;
			}
			AdobeDngData.Create(other.Width(), other.Height());
			Info = other.Info;
			Param = other.Param;
			std::copy_n(other.DataBytes(), other.Size(), DataBytes());
		}
	};
}
#endif
