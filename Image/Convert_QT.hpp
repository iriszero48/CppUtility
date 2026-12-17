#pragma once

#ifdef CU_IMG_HAS_QT
#include "Context_QT.hpp"

#include <QImage>

namespace CuImg
{
	/** @brief Qt @c QImage::convertToFormat 选项（Dest=@c Backend::QT）。 */
	struct QtConvertOptions
	{
		Qt::ImageConversionFlags ConversionFlags = Qt::AutoColor; /**< [in] 格式转换标志 */
	};

	namespace Detail
	{
		template <typename Src, typename DestT>
			requires ContinuousImageLike<Src>
		void ConvertImageByQt(const Src &src, Image<DestT, Backend::QT> &dest, const QtConvertOptions &opt)
		{
			using SrcT = typename Src::PixelType;
			if (src.Width() != dest.Width() || src.Height() != dest.Height())
				dest.GetContext().Create(src.Width(), src.Height());

			ConvertImageByPixel(src, dest, Color::Converter<SrcT, DestT>{}, true);

			auto &img = dest.GetContext().Raw();
			const auto fmt = QT::ToQtFormat<DestT>::Format();
			if (img.format() != fmt || opt.ConversionFlags != Qt::AutoColor)
				img = img.convertToFormat(fmt, opt.ConversionFlags);
		}
	}
}
#endif
