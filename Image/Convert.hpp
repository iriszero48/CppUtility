#pragma once

/**
 * @file Convert.hpp
 * @brief 图像后端间/像素类型间转换。
 * @note 同像素：按行拷贝；跨像素：有 Native 引擎的 Dest 默认走引擎，传 @c ConvertOptions 强制 Pixel（@c Color::Converter + @c CuParallel::Map）。
 *
 * @par Usage
 * @code
 * ImageRGB src;
 * CuImg::LoadFile(path, src);
 * ImageRGBA dst;
 * CuImg::Convert(src, dst);
 *
 * ImageRGB_STB stbImg;
 * CuImg::LoadFile(path, stbImg);
 * ImageRGB noneImg;
 * CuImg::Convert(stbImg, noneImg);
 * @endcode
 */

#include "Image.hpp"
#include "../Parallel/Parallel.hpp"

namespace CuImg
{
	/**
	 * @brief Pixel 路径选项：并行开关 + @c Color::Converter 。
	 * @tparam SrcT 源像素类型
	 * @tparam DestT 目标像素类型
	 */
	template <typename SrcT, typename DestT>
	struct ConvertOptions
	{
		/** @brief 是否用 @c CuParallel::Map 并行逐像素转换。 */
		bool UseMultiThread = true;
		/** @brief 自定义像素转换器；缺省为 @c Color::Converter&lt;SrcT, DestT&gt; 。 */
		Color::Converter<SrcT, DestT> Converter{};
	};

	namespace Detail
	{
		template <typename Src, typename Dest>
		void EnsureDestMatchesSrcSize(const Src &src, Dest &dest)
		{
			if (src.Width() != dest.Width() || src.Height() != dest.Height())
			{
				if constexpr (requires { dest.Create(src.Width(), src.Height()); })
					dest.Create(src.Width(), src.Height());
				else
					dest.GetContext().Create(src.Width(), src.Height());
			}
		}

		template <typename Src, typename Dest>
			requires ContinuousImageLike<Src> && CreateableImage<Dest> &&
					 std::is_same_v<typename Src::PixelType, typename Dest::PixelType>
		void ConvertImageByLine(const Src &src, Dest &dest)
		{
			using T = typename Src::PixelType;
			const auto srcLinesize = src.Linesize();

			EnsureDestMatchesSrcSize(src, dest);

			const auto destW = dest.Width();
			const auto destH = dest.Height();
			const auto destLinesize = dest.Linesize();
			const auto usedLinesize = destW * T::ColorSize();

			if (srcLinesize == destLinesize)
				std::copy_n(src.DataBytes(), dest.Size(), dest.DataBytes());
			else
			{
				for (size_t i = 0; i < destH; ++i)
					std::copy_n(src.template Line<std::uint8_t>(i), usedLinesize, dest.template Line<std::uint8_t>(i));
			}
		}

		template <typename Src, typename Dest, typename Conv>
			requires CreateableImage<Dest>
		void ConvertImageByPixel(const Src &src, Dest &dest, const Conv &conv, const bool useMultiThread)
		{
			EnsureDestMatchesSrcSize(src, dest);

			using SrcPix = std::remove_cvref_t<decltype(src.At(0, 0))>;
			using DestPix = std::remove_cvref_t<decltype(dest.At(0, 0))>;

			if constexpr (requires {
							  src.DataBytes();
							  dest.DataBytes();
							  SrcPix::ColorSize();
							  DestPix::ColorSize();
						  })
			{
				const auto w = src.Width();
				const auto h = src.Height();
				const auto srcStride = w * SrcPix::ColorSize();
				const auto destStride = w * DestPix::ColorSize();
				if (useMultiThread && src.Linesize() == srcStride && dest.Linesize() == destStride)
				{
					const auto *s = reinterpret_cast<const SrcPix *>(src.DataBytes());
					auto *d = reinterpret_cast<DestPix *>(dest.DataBytes());
					CuParallel::Map(s, s + w * h, d, [&](const SrcPix &raw) {
						DestPix pix{};
						conv(raw, pix);
						return pix;
					});
					return;
				}
			}

			if constexpr (requires {
							  src.begin();
							  dest.begin();
							  dest.end();
						  })
			{
				auto sit = src.begin();
				auto dit = dest.begin();
				auto dEnd = dest.end();
				for (; dit != dEnd; ++sit, ++dit)
				{
					const SrcPix raw = *sit;
					DestPix pix{};
					conv(raw, pix);
					*dit = pix;
				}
			}
			else
			{
				const auto w = src.Width();
				const auto h = src.Height();
				for (size_t y = 0; y < h; ++y)
				{
					for (size_t x = 0; x < w; ++x)
					{
						DestPix pix{};
						conv(src.At(y, x), pix);
						dest.Set(y, x, pix);
					}
				}
			}
		}

		template <typename Src, typename Dest>
			requires CreateableImage<Dest>
		void ConvertImageByPixel(const Src &src, Dest &dest)
		{
			using SrcPix = std::remove_cvref_t<decltype(src.At(0, 0))>;
			using DestPix = std::remove_cvref_t<decltype(dest.At(0, 0))>;
			ConvertImageByPixel(src, dest, Color::Converter<SrcPix, DestPix>{}, true);
		}
	}
}

#ifdef CU_IMG_HAS_FFMPEG
#include "Convert_FFmpeg.hpp"
#endif
#ifdef CU_IMG_HAS_OPENCV
#include "Convert_OpenCV.hpp"
#endif
#ifdef CU_IMG_HAS_QT
#include "Convert_QT.hpp"
#endif
#ifdef CU_IMG_HAS_WXWIDGETS
#include "Convert_wxWidgets.hpp"
#endif
#ifdef CU_IMG_HAS_GRAPHICSMAGICK
#include "Convert_GraphicsMagick.hpp"
#endif
#ifdef CU_IMG_HAS_DIRECTXTEX
#include "Convert_DirectXTex.hpp"
#endif

namespace CuImg
{
	namespace Detail
	{
		template <typename SrcT, Backend SrcB, typename DestT, Backend DestB>
		consteval bool DestHasNativeConvert()
		{
			return BackendTraits<DestB>::ConvertEngine != NativeConvertEngine::None;
		}

		template <typename Src, typename DestT>
			requires ContinuousImageLike<Src> && CreateableImage<Image<DestT, Backend::FFmpeg>>
		void ConvertImageNativeDefault(const Src &src, Image<DestT, Backend::FFmpeg> &dest)
		{
#ifdef CU_IMG_HAS_FFMPEG
			ConvertImageBySws(src, dest, SwsOptions{});
#else
			ConvertImageByPixel(src, dest);
#endif
		}

		template <typename Src, typename DestT>
			requires ContinuousImageLike<Src> && CreateableImage<Image<DestT, Backend::OpenCV>>
		void ConvertImageNativeDefault(const Src &src, Image<DestT, Backend::OpenCV> &dest)
		{
			using SrcT = typename Src::PixelType;
#ifdef CU_IMG_HAS_OPENCV
			if constexpr (OpenCvCvtSupports<SrcT, DestT>())
				ConvertImageByOpenCvCvt(src, dest, OpenCvCvtOptions{});
			else
				ConvertImageByPixel(src, dest);
#else
			ConvertImageByPixel(src, dest);
#endif
		}

		template <typename Src, typename DestT>
			requires ContinuousImageLike<Src> && CreateableImage<Image<DestT, Backend::QT>>
		void ConvertImageNativeDefault(const Src &src, Image<DestT, Backend::QT> &dest)
		{
#ifdef CU_IMG_HAS_QT
			ConvertImageByQt(src, dest, QtConvertOptions{});
#else
			ConvertImageByPixel(src, dest);
#endif
		}

		template <typename Src, typename DestT>
			requires ContinuousImageLike<Src> && CreateableImage<Image<DestT, Backend::DirectXTex>>
		void ConvertImageNativeDefault(const Src &src, Image<DestT, Backend::DirectXTex> &dest)
		{
#ifdef CU_IMG_HAS_DIRECTXTEX
			if constexpr (std::is_same_v<DestT, CuRGBA>)
				ConvertImageByDirectXTex(src, dest, DirectXTexConvertOptions{});
			else
				ConvertImageByPixel(src, dest);
#else
			ConvertImageByPixel(src, dest);
#endif
		}

		template <typename Src, typename DestT>
			requires CreateableImage<DiscreteImage<DestT, Backend::GraphicsMagick>>
		void ConvertImageNativeDefault(const Src &src, DiscreteImage<DestT, Backend::GraphicsMagick> &dest)
		{
#ifdef CU_IMG_HAS_GRAPHICSMAGICK
			ConvertImageByGraphicsMagick(src, dest, GraphicsMagickConvertOptions{});
#else
			ConvertImageByPixel(src, dest);
#endif
		}

		template <typename Src, typename DestT>
			requires CreateableImage<DiscreteImage<DestT, Backend::wxWidgets>>
		void ConvertImageNativeDefault(const Src &src, DiscreteImage<DestT, Backend::wxWidgets> &dest)
		{
#ifdef CU_IMG_HAS_WXWIDGETS
			ConvertImageByWx(src, dest, WxConvertOptions{});
#else
			ConvertImageByPixel(src, dest);
#endif
		}

		template <typename Src, typename DestT, Backend DestB>
			requires ContinuousImageLike<Src> && CreateableImage<Image<DestT, DestB>>
		void ConvertImageCross(const Src &src, Image<DestT, DestB> &dest)
		{
			if constexpr (BackendTraits<DestB>::ConvertEngine != NativeConvertEngine::None)
				ConvertImageNativeDefault(src, dest);
			else
				ConvertImageByPixel(src, dest);
		}

		template <typename Src, typename DestT, Backend DestB>
			requires CreateableImage<DiscreteImage<DestT, DestB>>
		void ConvertImageCross(const Src &src, DiscreteImage<DestT, DestB> &dest)
		{
			if constexpr (BackendTraits<DestB>::ConvertEngine != NativeConvertEngine::None)
				ConvertImageNativeDefault(src, dest);
			else
				ConvertImageByPixel(src, dest);
		}
	}

	/**
	 * @brief 同像素类型连续图：按行/整缓冲拷贝到目标后端。
	 */
	template <typename Src, typename DestT, Backend DestB>
		requires ContinuousImageLike<Src> && CreateableImage<Image<DestT, DestB>> &&
				 std::is_same_v<typename Src::PixelType, DestT>
	void Convert(const Src &src, Image<DestT, DestB> &dest)
	{
		Detail::ConvertImageByLine(src, dest);
	}

	/**
	 * @brief 跨像素连续图：Dest 有 Native 引擎则走引擎，否则 Pixel。
	 */
	template <typename Src, typename DestT, Backend DestB>
		requires ContinuousImageLike<Src> && CreateableImage<Image<DestT, DestB>> &&
				 (!std::is_same_v<typename Src::PixelType, DestT>)
	void Convert(const Src &src, Image<DestT, DestB> &dest)
	{
		Detail::ConvertImageCross(src, dest);
	}

	/** @brief 强制 Pixel 路径（同像素仍 ByLine）。 */
	template <typename Src, typename DestT, Backend DestB>
		requires ContinuousImageLike<Src> && CreateableImage<Image<DestT, DestB>>
	void Convert(const Src &src, Image<DestT, DestB> &dest, const ConvertOptions<typename Src::PixelType, DestT> &opts)
	{
		if constexpr (std::is_same_v<typename Src::PixelType, DestT>)
			Detail::ConvertImageByLine(src, dest);
		else
			Detail::ConvertImageByPixel(src, dest, opts.Converter, opts.UseMultiThread);
	}

#ifdef CU_IMG_HAS_FFMPEG
	/** @brief 指定 @c SwsOptions 的 FFmpeg 转换（同像素仍按行拷贝）。 */
	template <typename Src, typename DestT>
		requires ContinuousImageLike<Src> && CreateableImage<Image<DestT, Backend::FFmpeg>>
	void Convert(const Src &src, Image<DestT, Backend::FFmpeg> &dest, const SwsOptions &opt)
	{
		if constexpr (std::is_same_v<typename Src::PixelType, DestT>)
			Detail::ConvertImageByLine(src, dest);
		else
			Detail::ConvertImageBySws(src, dest, opt);
	}
#endif

#ifdef CU_IMG_HAS_OPENCV
	/** @brief 指定 @c OpenCvCvtOptions 的 OpenCV 转换（同像素仍按行拷贝）。 */
	template <typename Src, typename DestT>
		requires ContinuousImageLike<Src> && CreateableImage<Image<DestT, Backend::OpenCV>> &&
				 (std::is_same_v<typename Src::PixelType, DestT> ||
				  Detail::OpenCvCvtSupports<typename Src::PixelType, DestT>())
	void Convert(const Src &src, Image<DestT, Backend::OpenCV> &dest, const OpenCvCvtOptions &opt)
	{
		if constexpr (std::is_same_v<typename Src::PixelType, DestT>)
			Detail::ConvertImageByLine(src, dest);
		else
			Detail::ConvertImageByOpenCvCvt(src, dest, opt);
	}
#endif

#ifdef CU_IMG_HAS_QT
	/** @brief 指定 @c QtConvertOptions 的 Qt 转换（同像素仍按行拷贝）。 */
	template <typename Src, typename DestT>
		requires ContinuousImageLike<Src> && CreateableImage<Image<DestT, Backend::QT>>
	void Convert(const Src &src, Image<DestT, Backend::QT> &dest, const QtConvertOptions &opt)
	{
		if constexpr (std::is_same_v<typename Src::PixelType, DestT>)
			Detail::ConvertImageByLine(src, dest);
		else
			Detail::ConvertImageByQt(src, dest, opt);
	}
#endif

#ifdef CU_IMG_HAS_WXWIDGETS
	/** @brief 连续图 → wxWidgets 离散图（@c WxConvertOptions）。 */
	template <typename SrcT, Backend SrcB, typename DestT>
		requires CreateableImage<DiscreteImage<DestT, Backend::wxWidgets>>
	void Convert(const Image<SrcT, SrcB> &src, DiscreteImage<DestT, Backend::wxWidgets> &dest, const WxConvertOptions &opt)
	{
		Detail::ConvertImageByWx(src, dest, opt);
	}

	/** @brief 离散图 → wxWidgets 离散图（@c WxConvertOptions）。 */
	template <typename SrcT, Backend SrcB, typename DestT>
		requires CreateableImage<DiscreteImage<DestT, Backend::wxWidgets>>
	void Convert(const DiscreteImage<SrcT, SrcB> &src, DiscreteImage<DestT, Backend::wxWidgets> &dest, const WxConvertOptions &opt)
	{
		Detail::ConvertImageByWx(src, dest, opt);
	}
#endif

#ifdef CU_IMG_HAS_GRAPHICSMAGICK
	/** @brief 连续图 → GraphicsMagick 离散图（@c GraphicsMagickConvertOptions）。 */
	template <typename SrcT, Backend SrcB, typename DestT>
		requires CreateableImage<DiscreteImage<DestT, Backend::GraphicsMagick>>
	void Convert(const Image<SrcT, SrcB> &src, DiscreteImage<DestT, Backend::GraphicsMagick> &dest, const GraphicsMagickConvertOptions &opt)
	{
		Detail::ConvertImageByGraphicsMagick(src, dest, opt);
	}

	/** @brief 离散图 → GraphicsMagick 离散图（@c GraphicsMagickConvertOptions）。 */
	template <typename SrcT, Backend SrcB, typename DestT>
		requires CreateableImage<DiscreteImage<DestT, Backend::GraphicsMagick>>
	void Convert(const DiscreteImage<SrcT, SrcB> &src, DiscreteImage<DestT, Backend::GraphicsMagick> &dest,
				 const GraphicsMagickConvertOptions &opt)
	{
		Detail::ConvertImageByGraphicsMagick(src, dest, opt);
	}
#endif

#ifdef CU_IMG_HAS_DIRECTXTEX
	/** @brief 连续图 → DirectXTex 连续 @c CuRGBA 图（@c DirectXTexConvertOptions）。
	 *  @note 无选项的 Convert(src, Image DirectXTex) 走通用路径：同像素 ByLine，跨像素 ConvertImageCross→NativeDefault。
	 */
	template <typename SrcT, Backend SrcB>
		requires CreateableImage<Image<CuRGBA, Backend::DirectXTex>>
	void Convert(const Image<SrcT, SrcB> &src, Image<CuRGBA, Backend::DirectXTex> &dest, const DirectXTexConvertOptions &opt)
	{
		Detail::ConvertImageByDirectXTex(src, dest, opt);
	}

	/** @brief 连续图 → DirectXTex 连续 @c CuRGBA 图，强制 Pixel 路径（@c ConvertOptions）。 */
	template <typename SrcT, Backend SrcB>
		requires CreateableImage<Image<CuRGBA, Backend::DirectXTex>>
	void Convert(const Image<SrcT, SrcB> &src, Image<CuRGBA, Backend::DirectXTex> &dest, const ConvertOptions<SrcT, CuRGBA> &opts)
	{
		dest.GetContext().Create(src.Width(), src.Height());
		ImageRGBA tmp{};
		Detail::ConvertImageByPixel(src, tmp, opts.Converter, opts.UseMultiThread);
		const auto rowBytes = src.Width() * CuRGBA::ColorSize();
		for (size_t y = 0; y < src.Height(); ++y)
			std::memcpy(dest.DataBytes() + y * dest.Linesize(), tmp.template Line<std::uint8_t>(y), rowBytes);
	}
#endif

	/**
	 * @brief 离散图源 → 连续图目标（逐像素；Dest 有平面 Native 时因离散源改 Pixel）。
	 */
	template <typename SrcT, Backend SrcB, typename DestT, Backend DestB>
		requires CreateableImage<Image<DestT, DestB>>
	void Convert(const DiscreteImage<SrcT, SrcB> &src, Image<DestT, DestB> &dest)
	{
		Detail::ConvertImageByPixel(src, dest);
	}

	/** @brief 离散图源 → 连续图目标，强制 Pixel 路径（@c ConvertOptions）。 */
	template <typename SrcT, Backend SrcB, typename DestT, Backend DestB>
		requires CreateableImage<Image<DestT, DestB>>
	void Convert(const DiscreteImage<SrcT, SrcB> &src, Image<DestT, DestB> &dest, const ConvertOptions<SrcT, DestT> &opts)
	{
		Detail::ConvertImageByPixel(src, dest, opts.Converter, opts.UseMultiThread);
	}

	/**
	 * @brief 连续图源 → 离散图目标（Dest 有 Native 引擎则走引擎，否则 Pixel）。
	 */
	template <typename SrcT, Backend SrcB, typename DestT, Backend DestB>
		requires CreateableImage<DiscreteImage<DestT, DestB>>
	void Convert(const Image<SrcT, SrcB> &src, DiscreteImage<DestT, DestB> &dest)
	{
		Detail::ConvertImageCross(src, dest);
	}

	/** @brief 连续图源 → 离散图目标，强制 Pixel 路径（@c ConvertOptions）。 */
	template <typename SrcT, Backend SrcB, typename DestT, Backend DestB>
		requires CreateableImage<DiscreteImage<DestT, DestB>>
	void Convert(const Image<SrcT, SrcB> &src, DiscreteImage<DestT, DestB> &dest, const ConvertOptions<SrcT, DestT> &opts)
	{
		Detail::ConvertImageByPixel(src, dest, opts.Converter, opts.UseMultiThread);
	}

	/**
	 * @brief 离散图 → 离散图（Dest 有 Native 引擎则走引擎，否则 Pixel）。
	 */
	template <typename SrcT, Backend SrcB, typename DestT, Backend DestB>
		requires CreateableImage<DiscreteImage<DestT, DestB>>
	void Convert(const DiscreteImage<SrcT, SrcB> &src, DiscreteImage<DestT, DestB> &dest)
	{
		Detail::ConvertImageCross(src, dest);
	}

	/** @brief 离散图 → 离散图，强制 Pixel 路径（@c ConvertOptions）。 */
	template <typename SrcT, Backend SrcB, typename DestT, Backend DestB>
		requires CreateableImage<DiscreteImage<DestT, DestB>>
	void Convert(const DiscreteImage<SrcT, SrcB> &src, DiscreteImage<DestT, DestB> &dest, const ConvertOptions<SrcT, DestT> &opts)
	{
		Detail::ConvertImageByPixel(src, dest, opts.Converter, opts.UseMultiThread);
	}

    /**
     * @brief 转换并返回 @c Image&lt;DestT,DestB&gt; 。
     * @param[in] img 源图
     * @return 新图像
     */
    template <typename DestT, Backend DestB, typename SrcT, Backend SrcB>
        requires CreateableImage<Image<DestT, DestB>>
    Image<DestT, DestB> ConvertToImage(const Image<SrcT, SrcB> &img)
    {
        Image<DestT, DestB> ret{};
        Convert(img, ret);
        return ret;
    }

    /**
     * @brief 离散图源 → 新连续图。
     * @tparam DestT 目标像素类型
     * @tparam DestB 目标后端
     * @tparam SrcT 源像素类型
     * @tparam SrcB 源后端
     * @param[in] img 源离散图
     * @return 转换后的连续图
     */
    template <typename DestT, Backend DestB, typename SrcT, Backend SrcB>
        requires CreateableImage<Image<DestT, DestB>>
    Image<DestT, DestB> ConvertToImage(const DiscreteImage<SrcT, SrcB> &img)
    {
        Image<DestT, DestB> ret{};
        Convert(img, ret);
        return ret;
    }

    /**
     * @brief 连续图源 → 新离散图。
     * @tparam DestT 目标像素类型
     * @tparam DestB 目标后端
     * @tparam SrcT 源像素类型
     * @tparam SrcB 源后端
     * @param[in] img 源连续图
     * @return 转换后的离散图
     */
    template <typename DestT, Backend DestB, typename SrcT, Backend SrcB>
        requires CreateableImage<DiscreteImage<DestT, DestB>>
    DiscreteImage<DestT, DestB> ConvertToDiscreteImage(const Image<SrcT, SrcB> &img)
    {
        DiscreteImage<DestT, DestB> ret{};
        Convert(img, ret);
        return ret;
    }

    /**
     * @brief 离散图源 → 新离散图。
     * @tparam DestT 目标像素类型
     * @tparam DestB 目标后端
     * @tparam SrcT 源像素类型
     * @tparam SrcB 源后端
     * @param[in] img 源离散图
     * @return 转换后的离散图
     */
    template <typename DestT, Backend DestB, typename SrcT, Backend SrcB>
        requires CreateableImage<DiscreteImage<DestT, DestB>>
    DiscreteImage<DestT, DestB> ConvertToDiscreteImage(const DiscreteImage<SrcT, SrcB> &img)
    {
        DiscreteImage<DestT, DestB> ret{};
        Convert(img, ret);
        return ret;
    }

/** @def CuImg__MakeConvertBackendImpl
 *  @brief 内部：生成固定目标后端 @c be 的 @c Convert_* / @c ConvertTo* 便捷函数。
 *  @hideinitializer
 */
#define CuImg__MakeConvertBackendImpl(c, be, suffix, Discrete)                                                                                                        \
    template <typename T, Backend B>                                                                                                                                  \
    void Convert_##Discrete##Image##c##suffix(const Image<T, B> &src, Discrete##Image<Cu##c, Backend::be> &dest) { Convert(src, dest); }                              \
    template <typename T, Backend B>                                                                                                                                  \
    void Convert_##Discrete##Image##c##suffix(const DiscreteImage<T, B> &src, Discrete##Image<Cu##c, Backend::be> &dest) { Convert(src, dest); }                      \
    template <typename T, Backend B>                                                                                                                                  \
    Discrete##Image<Cu##c, Backend::be> ConvertTo##Discrete##Image##c##suffix(const Image<T, B> &img) { return ConvertTo##Discrete##Image<Cu##c, Backend::be>(img); } \
    template <typename T, Backend B>                                                                                                                                  \
    Discrete##Image<Cu##c, Backend::be> ConvertTo##Discrete##Image##c##suffix(const DiscreteImage<T, B> &img) { return ConvertTo##Discrete##Image<Cu##c, Backend::be>(img); }

/** @def CuImg_MakeConvertBackend
 *  @brief 注册转换到 Image&lt;CuC, Backend::be&gt; 的便捷 API。
 */
#define CuImg_MakeConvertBackend(c, be) CuImg__MakeConvertBackendImpl(c, be, _##be, )
/** @def CuImg_MakeConvertDiscreteBackend
 *  @brief 注册转换到 DiscreteImage&lt;CuC, Backend::be&gt; 的便捷 API。
 */
#define CuImg_MakeConvertDiscreteBackend(c, be) CuImg__MakeConvertBackendImpl(c, be, _##be, Discrete)

    /** @cond CuImgConvertMacros */
    // Backend::None（默认 sRGB 缓冲）
    CuImg__MakeConvertBackendImpl(Gray, None, , );
    CuImg__MakeConvertBackendImpl(Gray16, None, , );
    CuImg__MakeConvertBackendImpl(RGB, None, , );
    CuImg__MakeConvertBackendImpl(RGB16, None, , );
    CuImg__MakeConvertBackendImpl(RGB32f, None, , );
    CuImg__MakeConvertBackendImpl(RGBA, None, , );
    CuImg__MakeConvertBackendImpl(RGBA16, None, , );
    CuImg__MakeConvertBackendImpl(BGR, None, , );
    CuImg__MakeConvertBackendImpl(RGBOpacity, None, , );
    CuImg__MakeConvertBackendImpl(RGBOpacity16, None, , );

#ifdef CU_IMG_HAS_LIBRAW
    CuImg_MakeConvertBackend(RGB, LibRaw);
    CuImg_MakeConvertBackend(RGB16, LibRaw);
#endif

#ifdef CU_IMG_HAS_ADOBE_DNG
    CuImg_MakeConvertBackend(Gray, AdobeDng);
    CuImg_MakeConvertBackend(Gray16, AdobeDng);
    CuImg_MakeConvertBackend(RGB, AdobeDng);
    CuImg_MakeConvertBackend(RGB16, AdobeDng);
    CuImg_MakeConvertBackend(RGB32f, AdobeDng);
    CuImg_MakeConvertBackend(RGBA, AdobeDng);
    CuImg_MakeConvertBackend(RGBA16, AdobeDng);
#endif

#ifdef CU_IMG_HAS_QT
    CuImg_MakeConvertBackend(Gray, QT);
    CuImg_MakeConvertBackend(Gray16, QT);
    CuImg_MakeConvertBackend(RGB, QT);
    CuImg_MakeConvertBackend(BGR, QT);
    CuImg_MakeConvertBackend(RGBA, QT);
    CuImg_MakeConvertBackend(RGBA16, QT);
#endif

#ifdef CU_IMG_HAS_WXWIDGETS
    CuImg_MakeConvertDiscreteBackend(RGBA, wxWidgets);
#endif

#ifdef CU_IMG_HAS_STB
    CuImg_MakeConvertBackend(Gray, STB);
    CuImg_MakeConvertBackend(Gray16, STB);
    CuImg_MakeConvertBackend(RGB, STB);
    CuImg_MakeConvertBackend(RGB16, STB);
    CuImg_MakeConvertBackend(RGB32f, STB);
    CuImg_MakeConvertBackend(RGBA, STB);
    CuImg_MakeConvertBackend(RGBA16, STB);
#endif

#ifdef CU_IMG_HAS_OPENCV
    CuImg_MakeConvertBackend(Gray, OpenCV);
    CuImg_MakeConvertBackend(Gray16, OpenCV);
    CuImg_MakeConvertBackend(RGB, OpenCV);
    CuImg_MakeConvertBackend(RGB16, OpenCV);
    CuImg_MakeConvertBackend(RGB32f, OpenCV);
    CuImg_MakeConvertBackend(RGBA, OpenCV);
    CuImg_MakeConvertBackend(BGR, OpenCV);
#endif

#if defined(CU_IMG_HAS_GRAPHICSMAGICK) && defined(CU_IMG_GM_USE_DEPTH_8)
    CuImg_MakeConvertDiscreteBackend(RGBOpacity, GraphicsMagick);
#endif
#if defined(CU_IMG_HAS_GRAPHICSMAGICK) && defined(CU_IMG_GM_USE_DEPTH_16)
    CuImg_MakeConvertDiscreteBackend(RGBOpacity16, GraphicsMagick);
#endif

#ifdef CU_IMG_HAS_FFMPEG
    CuImg_MakeConvertBackend(Gray, FFmpeg);
    CuImg_MakeConvertBackend(Gray16, FFmpeg);
    CuImg_MakeConvertBackend(RGB, FFmpeg);
    CuImg_MakeConvertBackend(RGB16, FFmpeg);
    CuImg_MakeConvertBackend(RGB32f, FFmpeg);
    CuImg_MakeConvertBackend(RGBA, FFmpeg);
    CuImg_MakeConvertBackend(RGBA16, FFmpeg);
    CuImg_MakeConvertBackend(BGR, FFmpeg);
#endif
    /** @endcond */

    /**
     * @brief 从连续图建立可写 @c ImageView。
     * @tparam T 像素类型
     * @tparam Src 源后端
     * @param[in] img 源连续图
     * @return 非拥有可写视图
     */
    template <typename T, Backend Src>
    [[nodiscard]] ImageView<T> ToImageView(Image<T, Src> &img)
    {
        return ImageView<T>(img);
    }

    /**
     * @brief 从外部可写缓冲建立 @c ImageView。
     * @tparam T 像素类型
     * @param[in] data 像素字节指针
     * @param[in] width 宽度
     * @param[in] height 高度
     * @param[in] linesize 行跨度
     * @return 非拥有可写视图
     */
    template <typename T>
    [[nodiscard]] ImageView<T> ToImageView(std::uint8_t *data, const size_t width, const size_t height, const size_t linesize)
    {
        return ImageView<T>(data, width, height, linesize);
    }

    /**
     * @brief 从连续图建立只读 @c ConstImageView。
     * @tparam T 像素类型
     * @tparam Src 源后端
     * @param[in] img 源连续图
     * @return 非拥有只读视图
     */
    template <typename T, Backend Src>
    [[nodiscard]] ConstImageView<T> ToConstImageView(const Image<T, Src> &img)
    {
        return ConstImageView<T>(img);
    }

    /**
     * @brief 从外部只读缓冲建立 @c ConstImageView。
     * @tparam T 像素类型
     * @param[in] data 只读像素指针
     * @param[in] width 宽度
     * @param[in] height 高度
     * @param[in] linesize 行跨度
     * @return 非拥有只读视图
     */
    template <typename T>
    [[nodiscard]] ConstImageView<T> ToConstImageView(const std::uint8_t *data, const size_t width, const size_t height, const size_t linesize)
    {
        return ConstImageView<T>(data, width, height, linesize);
    }

};
