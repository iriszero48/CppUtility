#pragma once

#ifdef CU_IMG_HAS_FFMPEG
#include "../Video/Video.hpp"
#include "Exception.hpp"

#include <cstdint>

extern "C"
{
#include <libswscale/swscale.h>
}

namespace CuImg
{
	/** @brief FFmpeg @c sws_scale 转换选项（Dest=@c Backend::FFmpeg）。 */
	struct SwsOptions
	{
		int Flags = SWS_BILINEAR; /**< [in] @c sws_scale 算法/标志（如 @c SWS_BILINEAR ） */
		int SrcRange = 0; /**< [in] 源色彩范围（ @c JPEG / @c MPEG ），0 表示默认 */
		int DstRange = 0; /**< [in] 目标色彩范围，0 表示默认 */
		int Brightness = 0; /**< [in] 亮度（16.16 定点）；0 表示不调整 */
		int Contrast = 1 << 16; /**< [in] 对比度（16.16 定点）；@c 1<<16 表示不变 */
		int Saturation = 1 << 16; /**< [in] 饱和度（16.16 定点）；@c 1<<16 表示不变 */
		const int *SrcCoeffs = nullptr; /**< [in] 源色彩空间系数；空表示默认 */
		const int *DstCoeffs = nullptr; /**< [in] 目标色彩空间系数；空表示默认 */
	};

	namespace Detail
	{
		template <typename Src, typename DestT>
			requires ContinuousImageLike<Src>
		void ConvertImageBySws(const Src &src, Image<DestT, Backend::FFmpeg> &dest, const SwsOptions &opt)
		{
			using SrcT = typename Src::PixelType;
			if (src.Width() != dest.Width() || src.Height() != dest.Height())
				dest.GetContext().Create(src.Width(), src.Height());

			const auto srcFmt = CuVid::Detail::CuImgTypeToFFmpegType<SrcT>{}();
			const auto dstFmt = CuVid::Detail::CuImgTypeToFFmpegType<DestT>{}();
			const int w = static_cast<int>(src.Width());
			const int h = static_cast<int>(src.Height());

			SwsContext *sws = CuVid::AV::SwsGetCachedContext(nullptr, w, h, srcFmt, w, h, dstFmt, opt.Flags, nullptr, nullptr, nullptr);
			if (opt.SrcCoeffs || opt.DstCoeffs || opt.SrcRange || opt.DstRange || opt.Brightness || opt.Contrast != (1 << 16) ||
				opt.Saturation != (1 << 16))
			{
				const int *inv = opt.SrcCoeffs ? opt.SrcCoeffs : sws_getCoefficients(SWS_CS_DEFAULT);
				const int *fwd = opt.DstCoeffs ? opt.DstCoeffs : sws_getCoefficients(SWS_CS_DEFAULT);
				sws_setColorspaceDetails(sws, inv, opt.SrcRange, fwd, opt.DstRange, opt.Brightness, opt.Contrast, opt.Saturation);
			}

			const uint8_t *srcSlice[4] = {src.DataBytes(), nullptr, nullptr, nullptr};
			int srcStride[4] = {static_cast<int>(src.Linesize()), 0, 0, 0};
			uint8_t *dstSlice[4] = {dest.DataBytes(), nullptr, nullptr, nullptr};
			int dstStride[4] = {static_cast<int>(dest.Linesize()), 0, 0, 0};

			const int scaled = sws_scale(sws, srcSlice, srcStride, 0, h, dstSlice, dstStride);
			sws_freeContext(sws);
			if (scaled <= 0)
				throw CuImg_StdException(u8"ConvertImageBySws: sws_scale failed");
		}
	}
}
#endif
