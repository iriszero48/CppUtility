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

		using ChanType = typename T::Type; /**< 像素分量类型 */

		/** @brief 处理后位图与 LibRaw 元数据快照。 */
		struct LoadInfo
		{
			ushort Colors = 0;                       /**< [out] 通道数 */
			ushort Bits = 0;                         /**< [out] 每通道位数 */
			LibRaw_image_formats Type = LIBRAW_IMAGE_BITMAP; /**< [out] 图像格式枚举 */

			libraw_image_sizes_t Sizes{};            /**< [out] 尺寸信息（指针字段已清空） */
			libraw_imgother_t Other{};               /**< [out] 其它拍摄信息 */
			libraw_iparams_t IData{};                /**< [out] 相机/IP 参数 */
			libraw_lensinfo_t Lens{};                /**< [out] 镜头信息 */
			libraw_shootinginfo_t ShootingInfo{};    /**< [out] 拍摄参数 */
		} Info{}; /**< [inout] 加载/解码元数据 */

		/** @brief LibRaw 上下文不支持写回 RAW；占位结构。 */
		struct SaveParam
		{
		} Param{}; /**< [inout] 保存占位 */

		libraw_processed_image_t *Processed = nullptr; /**< [inout] LibRaw 分配的处理后位图；析构时 @c dcraw_clear_mem */

		/** @brief 默认构造空上下文。 */
		LibRawContext() = default;

		/** @brief 深拷贝处理后图像。 @param[in] ctx 源上下文 */
		LibRawContext(const LibRawContext &ctx) { copy(ctx); }
		/** @brief 移动构造。 @param[in] ctx 源上下文 */
		LibRawContext(LibRawContext &&ctx) noexcept { move(std::move(ctx)); }

		/** @brief 深拷贝赋值。 @param[in] ctx 源上下文 @return *this */
		LibRawContext &operator=(const LibRawContext &ctx)
		{
			copy(ctx);
			return *this;
		}

		/** @brief 移动赋值。 @param[in] ctx 源上下文 @return *this */
		LibRawContext &operator=(LibRawContext &&ctx) noexcept
		{
			move(std::move(ctx));
			return *this;
		}

		/** @brief 释放处理后位图。 */
		~LibRawContext() { reset(); }

		/**
		 * @brief 分配 LibRaw 处理后位图缓冲。
		 * @param[in] width 宽度
		 * @param[in] height 高度
		 */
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

		/**
		 * @brief 接管 LibRaw 分配的处理后图像（释放旧缓冲）。
		 * @param[in] processed @c libraw_processed_image_t 指针；可为空表示清空
		 */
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

		/** @brief 像素区起始字节指针。 @return 见 @brief 。 */
		[[nodiscard]] const std::uint8_t *DataBytes() const
		{
			return Processed ? reinterpret_cast<const std::uint8_t *>(Processed->data) : nullptr;
		}
		/** @brief 像素区起始字节指针。 @return 见 @brief 。 */
		[[nodiscard]] std::uint8_t *DataBytes()
		{
			return Processed ? reinterpret_cast<std::uint8_t *>(Processed->data) : nullptr;
		}
		/** @brief 图像宽度（像素）。 @return 见 @brief 。 */
		[[nodiscard]] size_t Width() const { return Processed ? Processed->width : 0; }
		/** @brief 图像高度（像素）。 @return 见 @brief 。 */
		[[nodiscard]] size_t Height() const { return Processed ? Processed->height : 0; }
		/** @brief 像素区总字节数。 @return 见 @brief 。 */
		[[nodiscard]] size_t Size() const { return Linesize() * Height(); }
		/** @brief 像素总数。 @return 见 @brief 。 */
		[[nodiscard]] size_t Count() const { return Width() * Height(); }
		/** @brief 单行字节跨度。 @return 见 @brief 。 */
		[[nodiscard]] size_t Linesize() const { return Width() * T::ColorSize(); }
		/** @brief 是否无有效图像数据。 @return 见 @brief 。 */
		[[nodiscard]] bool Empty() const { return Processed == nullptr; }

		/** @brief 后端原生对象。 @return 见 @brief 。 */
		[[nodiscard]] const libraw_processed_image_t *Raw() const { return Processed; }
		/** @brief 后端原生对象。 @return 见 @brief 。 */
		[[nodiscard]] libraw_processed_image_t *Raw() { return Processed; }

		/** @brief 加载侧信息。 @return 见 @brief 。 */
		[[nodiscard]] const LoadInfo &GetInfo() const { return Info; }
		/** @brief 加载侧信息。 @return 见 @brief 。 */
		[[nodiscard]] LoadInfo &GetInfo() { return Info; }
		/** @brief 保存参数。 @return 见 @brief 。 */
		[[nodiscard]] const SaveParam &GetParam() const { return Param; }
		/** @brief 保存参数。 @return 见 @brief 。 */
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
