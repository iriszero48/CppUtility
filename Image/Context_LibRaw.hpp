#pragma once

/**
 * @file Context_LibRaw.hpp
 * @brief LibRaw 处理后位图上下文（拥有 @c libraw_processed_image_t ）。
 * @par 启用宏
 * - @c CU_IMG_HAS_LIBRAW
 * @note 释放用 @c LibRaw::dcraw_clear_mem 。
 * @note 处理后 BITMAP：@c CuRGB（8bit）/ @c CuRGB16（16bit）。
 */

#ifdef CU_IMG_HAS_LIBRAW
#include "IContext.hpp"
#include "Exception.hpp"
#include "Color.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <type_traits>
#include <utility>

#include "../Assert/Assert.hpp"

// LibRaw 在非 Windows 上无条件 typedef INT64/UINT64；与 basetsd 等冲突时先改名再 include。
// WIN32: NOMINMAX / WIN32_LEAN_AND_MEAN 由 CMake 注入。
#ifdef _WIN32
#include <winsock2.h>
#endif

#if !defined(_WIN32)
#define INT64 CU_LIBRAW_INT64
#define UINT64 CU_LIBRAW_UINT64
#endif

#include <libraw/libraw.h>

#if !defined(_WIN32)
#undef INT64
#undef UINT64
#endif

namespace CuImg
{
	/** @brief 拥有 LibRaw 处理后图像缓冲的连续上下文。 */
	template <typename T>
	struct LibRawContext : IImageContext<LibRawContext<T>, T>, ICreateable<LibRawContext<T>>
	{
		static_assert(std::is_same_v<T, CuRGB> || std::is_same_v<T, CuRGB16>,
					  "LibRawContext supports CuRGB / CuRGB16");

		using ChanType = typename T::Type;

		struct LoadInfo
		{
			ushort Colors = 0;
			ushort Bits = 0;
			LibRaw_image_formats Type = LIBRAW_IMAGE_BITMAP;

			/// @c imgdata 侧可安全拷贝的元数据快照（指针字段已置空）。
			libraw_image_sizes_t Sizes{};
			libraw_imgother_t Other{};
			libraw_iparams_t IData{};
			libraw_lensinfo_t Lens{};
			libraw_shootinginfo_t ShootingInfo{};
		} Info{};

		struct SaveParam
		{
		} Param{};

		libraw_processed_image_t *Processed = nullptr;

		LibRawContext() = default;

		LibRawContext(const LibRawContext &ctx) { copy(ctx); }
		LibRawContext(LibRawContext &&ctx) noexcept { move(std::move(ctx)); }

		LibRawContext &operator=(const LibRawContext &ctx)
		{
			copy(ctx);
			return *this;
		}

		LibRawContext &operator=(LibRawContext &&ctx) noexcept
		{
			move(std::move(ctx));
			return *this;
		}

		~LibRawContext() { reset(); }

		void Create(const size_t width, const size_t height)
		{
			CuAssert(width < std::numeric_limits<ushort>::max() && height < std::numeric_limits<ushort>::max());
			CuAssert(T::ComponentCount() <= std::numeric_limits<ushort>::max());

			reset();
			const auto colors = static_cast<ushort>(T::ComponentCount());
			const auto dataSize = width * height * colors * sizeof(ChanType);
			Processed = static_cast<libraw_processed_image_t *>(
				std::malloc(sizeof(libraw_processed_image_t) + dataSize - 1));
			if (!Processed)
				throw CuImg_StdException(u8"LibRawContext::Create: malloc failed");

			Processed->type = LIBRAW_IMAGE_BITMAP;
			Processed->height = static_cast<ushort>(height);
			Processed->width = static_cast<ushort>(width);
			Processed->colors = colors;
			Processed->bits = static_cast<ushort>(sizeof(ChanType) * 8);
			Processed->data_size = static_cast<unsigned int>(dataSize);
			std::memset(Processed->data, 0, dataSize);

			Info.Colors = Processed->colors;
			Info.Bits = Processed->bits;
			Info.Type = Processed->type;
		}

		// Take ownership of a LibRaw-allocated processed image.
		void Adopt(libraw_processed_image_t *processed)
		{
			reset();
			if (!processed)
				return;

			if (processed->bits != sizeof(ChanType) * 8)
				throw CuImg_StdException(u8"LibRawContext::Adopt: bit depth mismatch");
			if (processed->colors != T::ComponentCount())
				throw CuImg_StdException(u8"LibRawContext::Adopt: channel count mismatch");

			Processed = processed;
			Info.Colors = Processed->colors;
			Info.Bits = Processed->bits;
			Info.Type = Processed->type;
		}

		[[nodiscard]] const std::uint8_t *DataBytes() const
		{
			return Processed ? reinterpret_cast<const std::uint8_t *>(Processed->data) : nullptr;
		}
		[[nodiscard]] std::uint8_t *DataBytes()
		{
			return Processed ? reinterpret_cast<std::uint8_t *>(Processed->data) : nullptr;
		}
		[[nodiscard]] size_t Width() const { return Processed ? Processed->width : 0; }
		[[nodiscard]] size_t Height() const { return Processed ? Processed->height : 0; }
		[[nodiscard]] size_t Size() const { return Linesize() * Height(); }
		[[nodiscard]] size_t Count() const { return Width() * Height(); }
		[[nodiscard]] size_t Linesize() const { return Width() * T::ColorSize(); }
		[[nodiscard]] bool Empty() const { return Processed == nullptr; }

		[[nodiscard]] const libraw_processed_image_t *Raw() const { return Processed; }
		[[nodiscard]] libraw_processed_image_t *Raw() { return Processed; }

		[[nodiscard]] const LoadInfo &GetInfo() const { return Info; }
		[[nodiscard]] LoadInfo &GetInfo() { return Info; }
		[[nodiscard]] const SaveParam &GetParam() const { return Param; }
		[[nodiscard]] SaveParam &GetParam() { return Param; }

	private:
		void reset()
		{
			Info = {};
			Param = {};
			if (Processed)
			{
				LibRaw::dcraw_clear_mem(Processed);
				Processed = nullptr;
			}
		}

		void copy(const LibRawContext &ctx)
		{
			Info = ctx.Info;
			Param = ctx.Param;
			if (!ctx.Processed)
			{
				reset();
				return;
			}
			Create(ctx.Width(), ctx.Height());
			Info = ctx.Info;
			Param = ctx.Param;
			std::copy_n(ctx.DataBytes(), Size(), DataBytes()); // Size() 为字节数
		}

		void move(LibRawContext &&ctx) noexcept
		{
			reset();
			Info = ctx.Info;
			Param = ctx.Param;
			Processed = ctx.Processed;
			ctx.Processed = nullptr;
			ctx.Info = {};
			ctx.Param = {};
		}
	};
}
#endif
