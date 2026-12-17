#pragma once

#ifdef CU_IMG_HAS_OPENCV
#include "Context_OpenCV.hpp"

#include <opencv2/imgproc.hpp>
#include <optional>
#include <type_traits>

namespace CuImg
{
	/** @brief OpenCV @c cvtColor / @c convertTo 选项（Dest=@c Backend::OpenCV）。 */
	struct OpenCvCvtOptions
	{
		int DstCn = 0; /**< [in] 输出通道数；0 表示自动 */
		int Ddepth = -1; /**< [in] 目标深度（ @c CV_* ）；-1 表示与输出一致 */
	};

	namespace Detail
	{
		template <typename SrcT, typename DestT>
		consteval std::optional<int> CuImgToCvColorCode()
		{
			if constexpr (std::is_same_v<SrcT, DestT>)
				return std::nullopt;
			else if constexpr (std::is_same_v<SrcT, CuRGB> && std::is_same_v<DestT, CuBGR>)
				return cv::COLOR_RGB2BGR;
			else if constexpr (std::is_same_v<SrcT, CuBGR> && std::is_same_v<DestT, CuRGB>)
				return cv::COLOR_BGR2RGB;
			else if constexpr (std::is_same_v<SrcT, CuRGB> && std::is_same_v<DestT, CuRGBA>)
				return cv::COLOR_RGB2RGBA;
			else if constexpr (std::is_same_v<SrcT, CuRGBA> && std::is_same_v<DestT, CuRGB>)
				return cv::COLOR_RGBA2RGB;
			else if constexpr (std::is_same_v<SrcT, CuBGR> && std::is_same_v<DestT, CuRGBA>)
				return cv::COLOR_BGR2RGBA;
			else if constexpr (std::is_same_v<SrcT, CuRGBA> && std::is_same_v<DestT, CuBGR>)
				return cv::COLOR_RGBA2BGR;
			else if constexpr (std::is_same_v<SrcT, CuRGB> && std::is_same_v<DestT, CuGray>)
				return cv::COLOR_RGB2GRAY;
			else if constexpr (std::is_same_v<SrcT, CuBGR> && std::is_same_v<DestT, CuGray>)
				return cv::COLOR_BGR2GRAY;
			else if constexpr (std::is_same_v<SrcT, CuRGBA> && std::is_same_v<DestT, CuGray>)
				return cv::COLOR_RGBA2GRAY;
			else if constexpr (std::is_same_v<SrcT, CuGray> && std::is_same_v<DestT, CuRGB>)
				return cv::COLOR_GRAY2RGB;
			else if constexpr (std::is_same_v<SrcT, CuGray> && std::is_same_v<DestT, CuBGR>)
				return cv::COLOR_GRAY2BGR;
			else if constexpr (std::is_same_v<SrcT, CuGray> && std::is_same_v<DestT, CuRGBA>)
				return cv::COLOR_GRAY2RGBA;
			else
				return std::nullopt;
		}

		template <typename SrcT, typename DestT>
		consteval bool OpenCvCvtSupports()
		{
			if (CuImgToCvColorCode<SrcT, DestT>().has_value())
				return true;
			return SrcT::ComponentCount() == DestT::ComponentCount();
		}

		template <typename Src, typename DestT>
			requires ContinuousImageLike<Src> && (OpenCvCvtSupports<typename Src::PixelType, DestT>())
		void ConvertImageByOpenCvCvt(const Src &src, Image<DestT, Backend::OpenCV> &dest, const OpenCvCvtOptions &opt)
		{
			using SrcT = typename Src::PixelType;
			if (src.Width() != dest.Width() || src.Height() != dest.Height())
				dest.GetContext().Create(src.Width(), src.Height());

			const cv::Mat srcMat(static_cast<int>(src.Height()), static_cast<int>(src.Width()),
								 OpenCvContext<SrcT>::GetCvType(), const_cast<std::uint8_t *>(src.DataBytes()), src.Linesize());
			cv::Mat &dstMat = dest.GetContext().Raw();

			constexpr auto code = CuImgToCvColorCode<SrcT, DestT>();
			if constexpr (code.has_value())
			{
				cv::cvtColor(srcMat, dstMat, code.value(), opt.DstCn);
				if (opt.Ddepth >= 0 && dstMat.depth() != opt.Ddepth)
				{
					cv::Mat depthAdjusted;
					dstMat.convertTo(depthAdjusted, opt.Ddepth);
					depthAdjusted.copyTo(dstMat);
				}
			}
			else
			{
				const int depth = opt.Ddepth < 0 ? dstMat.depth() : opt.Ddepth;
				srcMat.convertTo(dstMat, CV_MAKETYPE(depth, dstMat.channels()));
			}
		}
	}
}
#endif
