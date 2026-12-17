#pragma once

#ifdef CU_IMG_HAS_WXWIDGETS
namespace CuImg
{
	/** @brief wxWidgets 转换选项（Dest=@c Backend::wxWidgets；Native≈并行 Pixel）。 */
	struct WxConvertOptions
	{
		bool PreserveAlpha = true; /**< [in] 预留；当前转换始终逐像素保留 Alpha 语义 */
	};

	namespace Detail
	{
		template <typename SrcT, Backend SrcB, typename DestT>
		void ConvertImageByWx(const Image<SrcT, SrcB> &src, DiscreteImage<DestT, Backend::wxWidgets> &dest, const WxConvertOptions &opt)
		{
			(void)opt;
			ConvertImageByPixel(src, dest, Color::Converter<SrcT, DestT>{}, true);
		}

		template <typename SrcT, Backend SrcB, typename DestT>
		void ConvertImageByWx(const DiscreteImage<SrcT, SrcB> &src, DiscreteImage<DestT, Backend::wxWidgets> &dest, const WxConvertOptions &opt)
		{
			(void)opt;
			ConvertImageByPixel(src, dest, Color::Converter<SrcT, DestT>{}, true);
		}
	}
}
#endif
