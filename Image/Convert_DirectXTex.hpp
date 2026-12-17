#pragma once

#ifdef CU_IMG_HAS_DIRECTXTEX
#include "Context_DirectXTex.hpp"
#include "Exception.hpp"

namespace CuImg
{
	/**
	 * @brief DirectXTex 转换选项（Dest=@c Backend::DirectXTex 单图）。
	 * @note 当前实现经 Pixel→RGBA 上传 @c ScratchImage ；@c Filter / @c Threshold 预留对齐 @c DirectX::Convert 。
	 */
	struct DirectXTexConvertOptions
	{
		DirectX::TEX_FILTER_FLAGS Filter = DirectX::TEX_FILTER_DEFAULT; /**< [in] 预留：格式转换滤波 */
		float Threshold = DirectX::TEX_THRESHOLD_DEFAULT; /**< [in] 预留：阈值 */
	};

	namespace Detail
	{
		template <typename Src>
			requires ContinuousImageLike<Src>
		void ConvertImageByDirectXTex(const Src &src, Image<CuRGBA, Backend::DirectXTex> &dest,
									  const DirectXTexConvertOptions &opt)
		{
			using SrcT = typename Src::PixelType;
			dest.GetContext().Create(src.Width(), src.Height());
			ImageRGBA tmp{};
			tmp.GetContext().Create(src.Width(), src.Height());
			if constexpr (std::is_same_v<SrcT, CuRGBA>)
				ConvertImageByLine(src, tmp);
			else
				ConvertImageByPixel(src, tmp, Color::Converter<SrcT, CuRGBA>{}, true);

			const auto rowBytes = src.Width() * CuRGBA::ColorSize();
			for (size_t y = 0; y < src.Height(); ++y)
				std::memcpy(dest.DataBytes() + y * dest.Linesize(), tmp.template Line<std::uint8_t>(y), rowBytes);
			(void)opt;
		}
	}
}
#endif
