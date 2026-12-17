#pragma once

#ifdef CU_IMG_HAS_GRAPHICSMAGICK
#include "Context_GraphicsMagick.hpp"

namespace CuImg
{
	/** @brief GraphicsMagick 转换选项（Dest=@c Backend::GraphicsMagick）。 */
	struct GraphicsMagickConvertOptions
	{
		Magick::ColorspaceType Colorspace = Magick::RGBColorspace; /**< [in] 目标色彩空间 */
		Magick::ImageType ImageType = Magick::TrueColorMatteType; /**< [in] 目标图像类型 */
	};

	namespace Detail
	{
		template <typename SrcT, Backend SrcB, typename DestT>
		void ConvertImageByGraphicsMagick(const Image<SrcT, SrcB> &src, DiscreteImage<DestT, Backend::GraphicsMagick> &dest,
										  const GraphicsMagickConvertOptions &opt)
		{
			ConvertImageByPixel(src, dest, Color::Converter<SrcT, DestT>{}, true);
			auto &im = dest.GetContext().Raw();
			if (im.colorSpace() != opt.Colorspace)
				im.colorSpace(opt.Colorspace);
			im.type(opt.ImageType);
		}

		template <typename SrcT, Backend SrcB, typename DestT>
		void ConvertImageByGraphicsMagick(const DiscreteImage<SrcT, SrcB> &src, DiscreteImage<DestT, Backend::GraphicsMagick> &dest,
										  const GraphicsMagickConvertOptions &opt)
		{
			ConvertImageByPixel(src, dest, Color::Converter<SrcT, DestT>{}, true);
			auto &im = dest.GetContext().Raw();
			if (im.colorSpace() != opt.Colorspace)
				im.colorSpace(opt.Colorspace);
			im.type(opt.ImageType);
		}
	}
}
#endif
