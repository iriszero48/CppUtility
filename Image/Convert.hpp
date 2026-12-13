#pragma once

/**
 * @file Convert.hpp
 * @brief 图像后端间/像素类型间转换。
 * @note 同像素类型优先按行拷贝；跨像素类型走 @c Color::Converter 逐像素转换。
 */

#include "Image.hpp"

namespace CuImg
{
    namespace Detail
    {
        template <Backend DestB, typename T, Backend SrcB>
            requires CreateableImage<Image<T, DestB>>
        void ConvertImageByLine(const Image<T, SrcB> &src, Image<T, DestB> &dest)
        {
            const auto srcW = src.Width();
            const auto srcH = src.Height();
            const auto srcLinesize = src.Linesize();

            if (srcW != dest.Width() || srcH != dest.Height())
            {
                dest.GetContext().Create(srcW, srcH);
            }

            const auto destW = dest.Width();
            const auto destH = dest.Height();
            const auto destLinesize = dest.Linesize();

            const auto usedLinesize = destW * T::ColorSize();

            if (srcLinesize == destLinesize)
            {
                std::copy_n(src.DataBytes(), dest.Size(), dest.DataBytes());
            }
            else
            {
                for (size_t i = 0; i < destH; ++i)
                {
                    std::copy_n(src.template Line<std::uint8_t>(i), usedLinesize, dest.template Line<std::uint8_t>(i));
                }
            }
        }

        template <typename Src, typename Dest>
            requires CreateableImage<Dest>
        void ConvertImageByPixel(const Src &src, Dest &dest)
        {
            if (src.Width() != dest.Width() || src.Height() != dest.Height())
            {
                dest.GetContext().Create(src.Width(), src.Height());
            }

            auto sit = src.begin();
            auto dit = dest.begin();
            auto dEnd = dest.end();
            for (; dit != dEnd; ++sit, ++dit)
            {
                const decltype(Src{}.At(0, 0)) raw = *sit;
                decltype(Dest{}.At(0, 0)) pix{};
                Color::Converter<std::remove_cv_t<decltype(raw)>, decltype(pix)>{}(raw, pix);
                *dit = pix;
            }
        }

    }

    /** @brief 同像素类型连续图：按行/整缓冲拷贝到目标后端（目标须 @c Createable ）。 */
    template <Backend DestB, typename T, Backend SrcB>
        requires CreateableImage<Image<T, DestB>>
    void Convert(const Image<T, SrcB> &src, Image<T, DestB> &dest)
    {
        Detail::ConvertImageByLine(src, dest);
    }

    /** @brief 跨像素类型连续图：逐像素 @c Color::Converter（目标须 @c Createable ）。 */
    template <typename SrcT, Backend SrcB, typename DestT, Backend DestB>
        requires CreateableImage<Image<DestT, DestB>>
    void Convert(const Image<SrcT, SrcB> &src, Image<DestT, DestB> &dest)
    {
        Detail::ConvertImageByPixel(src, dest);
    }

    template <typename SrcT, Backend SrcB, typename DestT, Backend DestB>
        requires CreateableImage<Image<DestT, DestB>>
    void Convert(const DiscreteImage<SrcT, SrcB> &src, Image<DestT, DestB> &dest)
    {
        Detail::ConvertImageByPixel(src, dest);
    }

    template <typename SrcT, Backend SrcB, typename DestT, Backend DestB>
        requires CreateableImage<DiscreteImage<DestT, DestB>>
    void Convert(const Image<SrcT, SrcB> &src, DiscreteImage<DestT, DestB> &dest)
    {
        Detail::ConvertImageByPixel(src, dest);
    }

    template <typename SrcT, Backend SrcB, typename DestT, Backend DestB>
        requires CreateableImage<DiscreteImage<DestT, DestB>>
    void Convert(const DiscreteImage<SrcT, SrcB> &src, DiscreteImage<DestT, DestB> &dest)
    {
        Detail::ConvertImageByPixel(src, dest);
    }

    template <typename DestT, Backend DestB, typename SrcT, Backend SrcB>
        requires CreateableImage<Image<DestT, DestB>>
    Image<DestT, DestB> ConvertToImage(const Image<SrcT, SrcB> &img)
    {
        Image<DestT, DestB> ret{};
        Convert(img, ret);
        return ret;
    }

    template <typename DestT, Backend DestB, typename SrcT, Backend SrcB>
        requires CreateableImage<Image<DestT, DestB>>
    Image<DestT, DestB> ConvertToImage(const DiscreteImage<SrcT, SrcB> &img)
    {
        Image<DestT, DestB> ret{};
        Convert(img, ret);
        return ret;
    }

    template <typename DestT, Backend DestB, typename SrcT, Backend SrcB>
        requires CreateableImage<DiscreteImage<DestT, DestB>>
    DiscreteImage<DestT, DestB> ConvertToDiscreteImage(const Image<SrcT, SrcB> &img)
    {
        DiscreteImage<DestT, DestB> ret{};
        Convert(img, ret);
        return ret;
    }

    template <typename DestT, Backend DestB, typename SrcT, Backend SrcB>
        requires CreateableImage<DiscreteImage<DestT, DestB>>
    DiscreteImage<DestT, DestB> ConvertToDiscreteImage(const DiscreteImage<SrcT, SrcB> &img)
    {
        DiscreteImage<DestT, DestB> ret{};
        Convert(img, ret);
        return ret;
    }

#define CuImg__MakeConvertBackendImpl(c, be, suffix, Discrete)                                                                                                        \
    template <typename T, Backend B>                                                                                                                                  \
    void Convert_##Discrete##Image##c##suffix(const Image<T, B> &src, Discrete##Image<Cu##c, Backend::be> &dest) { Convert(src, dest); }                              \
    template <typename T, Backend B>                                                                                                                                  \
    void Convert_##Discrete##Image##c##suffix(const DiscreteImage<T, B> &src, Discrete##Image<Cu##c, Backend::be> &dest) { Convert(src, dest); }                      \
    template <typename T, Backend B>                                                                                                                                  \
    Discrete##Image<Cu##c, Backend::be> ConvertTo##Discrete##Image##c##suffix(const Image<T, B> &img) { return ConvertTo##Discrete##Image<Cu##c, Backend::be>(img); } \
    template <typename T, Backend B>                                                                                                                                  \
    Discrete##Image<Cu##c, Backend::be> ConvertTo##Discrete##Image##c##suffix(const DiscreteImage<T, B> &img) { return ConvertTo##Discrete##Image<Cu##c, Backend::be>(img); }

#define CuImg_MakeConvertBackend(c, be) CuImg__MakeConvertBackendImpl(c, be, _##be, )
#define CuImg_MakeConvertDiscreteBackend(c, be) CuImg__MakeConvertBackendImpl(c, be, _##be, Discrete)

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
    CuImg_MakeConvertBackend(RGB, FFmpeg);
    CuImg_MakeConvertBackend(RGBA, FFmpeg);
    CuImg_MakeConvertBackend(BGR, FFmpeg);
#endif

    namespace Detail
    {
        template <typename RefImage>
        void ConvertToRefImpl(std::uint8_t *data, size_t width, size_t height, size_t linesize, RefImage &ref)
        {
            ref.GetContext().SetSource(data, width, height, linesize);
        }

        template <typename RefImage>
        void ConvertToRefImpl(const std::uint8_t *data, size_t width, size_t height, size_t linesize, RefImage &ref)
        {
            ref.GetContext().SetSource(data, width, height, linesize);
        }

        template <typename SrcImage, typename RefImage>
        void ConvertToRefImpl(SrcImage &src, RefImage &ref)
        {
            ref.GetContext().SetSource(src.DataBytes(), src.Width(), src.Height(), src.Linesize());
        }
    }

    template <typename T>
    void ConvertToRef(std::uint8_t *data, const size_t width, const size_t height, const size_t linesize, Image<T, Backend::Ref> &ref)
    {
        Detail::ConvertToRefImpl<Image<T, Backend::Ref>>(data, width, height, linesize, ref);
    }

    template <typename T>
    Image<T, Backend::Ref> ConvertToRef(std::uint8_t *data, size_t width, size_t height, size_t linesize)
    {
        Image<T, Backend::Ref> ret;
        ConvertToRef(data, width, height, linesize, ret);
        return ret;
    }

    template <typename T, Backend Src>
    void ConvertToRef(Image<T, Src> &src, Image<T, Backend::Ref> &ref)
    {
        Detail::ConvertToRefImpl(src, ref);
    }

    template <typename T, Backend Src>
    Image<T, Backend::Ref> ConvertToRef(Image<T, Src> &src)
    {
        Image<T, Backend::Ref> ret{};
        ConvertToRef(src, ret);
        return ret;
    }

    template <typename T>
    void ConvertToConstRef(const std::uint8_t *data, const size_t width, const size_t height, const size_t linesize, Image<T, Backend::ConstRef> &ref)
    {
        Detail::ConvertToRefImpl<Image<T, Backend::ConstRef>>(data, width, height, linesize, ref);
    }

    template <typename T>
    Image<T, Backend::ConstRef> ConvertToConstRef(const std::uint8_t *data, size_t width, size_t height, size_t linesize)
    {
        Image<T, Backend::ConstRef> ret;
        ConvertToConstRef(data, width, height, linesize, ret);
        return ret;
    }

    template <typename T, Backend Src>
    void ConvertToConstRef(const Image<T, Src> &src, Image<T, Backend::ConstRef> &ref)
    {
        Detail::ConvertToRefImpl(src, ref);
    }

    template <typename T, Backend Src>
    Image<T, Backend::ConstRef> ConvertToConstRef(const Image<T, Src> &src)
    {
        Image<T, Backend::ConstRef> ret{};
        ConvertToConstRef(src, ret);
        return ret;
    }

#define CuImg__MakeConvertRawToRef(ref, color, constOpt)                                                                                  \
    inline Image<Cu##color, Backend::ref> ConvertTo##ref##_##color(constOpt std::uint8_t *data, size_t width, size_t height, size_t linesize) \
    {                                                                                                                                     \
        return ConvertTo##ref<Cu##color>(data, width, height, linesize);                                                                  \
    }

    CuImg__MakeConvertRawToRef(Ref, Gray, );
    CuImg__MakeConvertRawToRef(Ref, Gray16, );
    CuImg__MakeConvertRawToRef(Ref, RGB, );
    CuImg__MakeConvertRawToRef(Ref, RGB16, );
    CuImg__MakeConvertRawToRef(Ref, RGB32f, );
    CuImg__MakeConvertRawToRef(Ref, RGBA, );
    CuImg__MakeConvertRawToRef(Ref, RGBA16, );
    CuImg__MakeConvertRawToRef(Ref, BGR, );
    CuImg__MakeConvertRawToRef(Ref, RGBOpacity, );
    CuImg__MakeConvertRawToRef(Ref, RGBOpacity16, );

    CuImg__MakeConvertRawToRef(ConstRef, Gray, const);
    CuImg__MakeConvertRawToRef(ConstRef, Gray16, const);
    CuImg__MakeConvertRawToRef(ConstRef, RGB, const);
    CuImg__MakeConvertRawToRef(ConstRef, RGB16, const);
    CuImg__MakeConvertRawToRef(ConstRef, RGB32f, const);
    CuImg__MakeConvertRawToRef(ConstRef, RGBA, const);
    CuImg__MakeConvertRawToRef(ConstRef, RGBA16, const);
    CuImg__MakeConvertRawToRef(ConstRef, BGR, const);
    CuImg__MakeConvertRawToRef(ConstRef, RGBOpacity, const);
    CuImg__MakeConvertRawToRef(ConstRef, RGBOpacity16, const);

};
