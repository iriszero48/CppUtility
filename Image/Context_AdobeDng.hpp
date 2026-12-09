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

		using Type = T;
		using ChanType = typename T::Type;

		struct LoadInfo
		{
			/// 文件侧原始 EXIF（@c dng_negative::GetOriginalExif，同步前快照）。
			std::optional<dng_exif> Exif{};
		} Info{};

		struct SaveParam
		{
			/// TIFF compression (dng_tag_values.h), default ccUncompressed.
			uint32 Compression = 1;
			/// Force uncompressed image data when writing DNG.
			bool Uncompressed = true;
		} Param{};

		struct RawData
		{
			AutoPtr<dng_image> Image{};
			dng_pixel_buffer Buffer{};

			void SyncBuffer()
			{
				Buffer = {};
				if (auto *simple = dynamic_cast<dng_simple_image *>(Image.Get()))
					simple->GetPixelBuffer(Buffer);
			}

			void Reset()
			{
				Image.Reset();
				Buffer = {};
			}

			void TakeFrom(RawData &other)
			{
				Image.Reset(other.Image.Release());
				SyncBuffer();
				other.Buffer = {};
			}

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

			[[nodiscard]] const std::uint8_t *DataBytes() const
			{
				return Buffer.fData ? reinterpret_cast<const std::uint8_t *>(Buffer.fData) : nullptr;
			}
			[[nodiscard]] std::uint8_t *DataBytes()
			{
				return Buffer.fData ? reinterpret_cast<std::uint8_t *>(Buffer.fData) : nullptr;
			}
			[[nodiscard]] size_t Width() const { return Image.Get() ? static_cast<size_t>(Image->Width()) : 0; }
			[[nodiscard]] size_t Height() const { return Image.Get() ? static_cast<size_t>(Image->Height()) : 0; }
			[[nodiscard]] size_t Linesize() const
			{
				// fRowStep is in channel samples; IContext expects byte stride.
				return Buffer.fData ? static_cast<size_t>(Buffer.fRowStep) * Buffer.fPixelSize : 0;
			}
			[[nodiscard]] size_t Size() const { return Linesize() * Height(); }
			[[nodiscard]] size_t Count() const { return Width() * Height(); }
			[[nodiscard]] bool Empty() const { return !Image.Get() || Width() == 0 || Height() == 0 || !Buffer.fData; }
		} AdobeDngData{};

		AdobeDngContext() = default;
		AdobeDngContext(const AdobeDngContext &other) { copyFrom(other); }
		AdobeDngContext &operator=(const AdobeDngContext &other)
		{
			if (this != &other)
				copyFrom(other);
			return *this;
		}

		AdobeDngContext(AdobeDngContext &&other) noexcept
			: Info(other.Info), Param(other.Param)
		{
			AdobeDngData.TakeFrom(other.AdobeDngData);
		}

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

		void SyncBuffer() { AdobeDngData.SyncBuffer(); }
		void Create(const size_t width, const size_t height) { AdobeDngData.Create(width, height); }

		[[nodiscard]] const std::uint8_t *DataBytes() const { return AdobeDngData.DataBytes(); }
		[[nodiscard]] std::uint8_t *DataBytes() { return AdobeDngData.DataBytes(); }
		[[nodiscard]] size_t Width() const { return AdobeDngData.Width(); }
		[[nodiscard]] size_t Height() const { return AdobeDngData.Height(); }
		[[nodiscard]] size_t Linesize() const { return AdobeDngData.Linesize(); }
		[[nodiscard]] size_t Size() const { return AdobeDngData.Size(); }
		[[nodiscard]] size_t Count() const { return AdobeDngData.Count(); }
		[[nodiscard]] bool Empty() const { return AdobeDngData.Empty(); }

		[[nodiscard]] const RawData &Raw() const { return AdobeDngData; }
		[[nodiscard]] RawData &Raw() { return AdobeDngData; }

		[[nodiscard]] const dng_pixel_buffer &PixelBuffer() const { return AdobeDngData.Buffer; }
		[[nodiscard]] dng_pixel_buffer &PixelBuffer() { return AdobeDngData.Buffer; }

		[[nodiscard]] const LoadInfo &GetInfo() const { return Info; }
		[[nodiscard]] LoadInfo &GetInfo() { return Info; }
		[[nodiscard]] const SaveParam &GetParam() const { return Param; }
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
