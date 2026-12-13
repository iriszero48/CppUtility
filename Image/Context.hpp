#pragma once

/**
 * @file Context.hpp
 * @brief 按像素类型与 @c Backend 映射到具体上下文类型（@c *ContextType 特化）。
 * @note 通过 @c CU_IMG_HAS_* 条件包含各后端头并注册特化；未启用的后端无对应映射。
 */

#include "Backend.hpp"
#include "Context_None.hpp"
#include "Context_STB.hpp"
#include "Context_DirectXTex.hpp"
#include "Context_QT.hpp"
#include "Context_wxWidgets.hpp"
#include "Context_GraphicsMagick.hpp"
#include "Context_OPENCV.hpp"
#include "Context_LibRaw.hpp"
#include "Context_AdobeDng.hpp"
#include "Context_FFmpeg.hpp"

namespace CuImg
{
    /** @brief 离散图上下文类型映射（默认无特化）。 */
    template <typename, Backend>
    struct DiscreteImageContextType
    {
    };

    /** @brief 连续图上下文类型映射（默认无特化）。 */
    template <typename, Backend>
    struct ImageContextType
    {
    };

    /** @brief 多帧图上下文类型映射（默认无特化）。 */
    template <typename, Backend>
    struct MultiImageContextType
    {
    };

#define CuImg__MakeContextType(i, c, b, t) \
    template <>                     \
    struct i<c, Backend::b>         \
    {                               \
        using Type = t;             \
    }

#define CuImg_MakeDiscreteImageContextType(c, b, t) CuImg__MakeContextType(DiscreteImageContextType, c, b, t)
#define CuImg_MakeImageContextType(c, b, t) CuImg__MakeContextType(ImageContextType, c, b, t)
#define CuImg_MakeMultiImageContextType(c, b, t) CuImg__MakeContextType(MultiImageContextType, c, b, t)

    template <typename T>
    struct ImageContextType<T, Backend::None>
    {
        using Type = StdContext<T>;
    };

    template <typename T>
    struct ImageContextType<T, Backend::Ref>
    {
        using Type = RefContext<T>;
    };

    template <typename T>
    struct ImageContextType<T, Backend::ConstRef>
    {
        using Type = ConstRefContext<T>;
    };

#ifdef CU_IMG_HAS_STB
    CuImg_MakeImageContextType(CuGray, STB, StbContext<CuGray>);
    CuImg_MakeImageContextType(CuGray16, STB, StbContext<CuGray16>);
    CuImg_MakeImageContextType(CuRGB, STB, StbContext<CuRGB>);
    CuImg_MakeImageContextType(CuRGB16, STB, StbContext<CuRGB16>);
    CuImg_MakeImageContextType(CuRGB32f, STB, StbContext<CuRGB32f>);
    CuImg_MakeImageContextType(CuRGBA, STB, StbContext<CuRGBA>);
    CuImg_MakeImageContextType(CuRGBA16, STB, StbContext<CuRGBA16>);
    CuImg_MakeImageContextType(CuGray, STBSub, StbSubImageContext<CuGray>);
    CuImg_MakeImageContextType(CuRGB, STBSub, StbSubImageContext<CuRGB>);
    CuImg_MakeImageContextType(CuRGBA, STBSub, StbSubImageContext<CuRGBA>);
    CuImg_MakeMultiImageContextType(CuGray, STB, MultiStbContext<CuGray>);
    CuImg_MakeMultiImageContextType(CuRGB, STB, MultiStbContext<CuRGB>);
    CuImg_MakeMultiImageContextType(CuRGBA, STB, MultiStbContext<CuRGBA>);
#endif

#ifdef CU_IMG_HAS_DIRECTXTEX
    CuImg_MakeImageContextType(CuRGBA, DirectXTexSub, DirectXTexSubContext);
    CuImg_MakeMultiImageContextType(CuRGBA, DirectXTex, DirectXTexContext);
#endif

#ifdef CU_IMG_HAS_QT
    CuImg_MakeImageContextType(CuGray, QT, QtImageContext<CuGray>);
    CuImg_MakeImageContextType(CuGray16, QT, QtImageContext<CuGray16>);
    CuImg_MakeImageContextType(CuRGB, QT, QtImageContext<CuRGB>);
    CuImg_MakeImageContextType(CuBGR, QT, QtImageContext<CuBGR>);
    CuImg_MakeImageContextType(CuRGBA, QT, QtImageContext<CuRGBA>);
    CuImg_MakeImageContextType(CuRGBA16, QT, QtImageContext<CuRGBA16>);
    CuImg_MakeImageContextType(CuGray, QTSub, QtSubContext<CuGray>);
    CuImg_MakeImageContextType(CuGray16, QTSub, QtSubContext<CuGray16>);
    CuImg_MakeImageContextType(CuRGB, QTSub, QtSubContext<CuRGB>);
    CuImg_MakeImageContextType(CuBGR, QTSub, QtSubContext<CuBGR>);
    CuImg_MakeImageContextType(CuRGBA, QTSub, QtSubContext<CuRGBA>);
    CuImg_MakeImageContextType(CuRGBA16, QTSub, QtSubContext<CuRGBA16>);
    CuImg_MakeMultiImageContextType(CuGray, QT, MultiQtContext<CuGray>);
    CuImg_MakeMultiImageContextType(CuGray16, QT, MultiQtContext<CuGray16>);
    CuImg_MakeMultiImageContextType(CuRGB, QT, MultiQtContext<CuRGB>);
    CuImg_MakeMultiImageContextType(CuBGR, QT, MultiQtContext<CuBGR>);
    CuImg_MakeMultiImageContextType(CuRGBA, QT, MultiQtContext<CuRGBA>);
    CuImg_MakeMultiImageContextType(CuRGBA16, QT, MultiQtContext<CuRGBA16>);
#endif

#ifdef CU_IMG_HAS_OPENCV
    CuImg_MakeImageContextType(CuGray, OpenCV, OpenCvContext<CuGray>);
    CuImg_MakeImageContextType(CuGray16, OpenCV, OpenCvContext<CuGray16>);
    CuImg_MakeImageContextType(CuRGB, OpenCV, OpenCvContext<CuRGB>);
    CuImg_MakeImageContextType(CuRGB16, OpenCV, OpenCvContext<CuRGB16>);
    CuImg_MakeImageContextType(CuRGB32f, OpenCV, OpenCvContext<CuRGB32f>);
    CuImg_MakeImageContextType(CuRGBA, OpenCV, OpenCvContext<CuRGBA>);
    CuImg_MakeImageContextType(CuBGR, OpenCV, OpenCvContext<CuBGR>);
    CuImg_MakeImageContextType(CuGray, OpenCVSub, OpenCvSubContext<CuGray>);
    CuImg_MakeImageContextType(CuGray16, OpenCVSub, OpenCvSubContext<CuGray16>);
    CuImg_MakeImageContextType(CuRGB, OpenCVSub, OpenCvSubContext<CuRGB>);
    CuImg_MakeImageContextType(CuRGBA, OpenCVSub, OpenCvSubContext<CuRGBA>);
    CuImg_MakeImageContextType(CuBGR, OpenCVSub, OpenCvSubContext<CuBGR>);
    CuImg_MakeMultiImageContextType(CuGray, OpenCV, MultiOpenCvContext<CuGray>);
    CuImg_MakeMultiImageContextType(CuGray16, OpenCV, MultiOpenCvContext<CuGray16>);
    CuImg_MakeMultiImageContextType(CuRGB, OpenCV, MultiOpenCvContext<CuRGB>);
    CuImg_MakeMultiImageContextType(CuRGBA, OpenCV, MultiOpenCvContext<CuRGBA>);
    CuImg_MakeMultiImageContextType(CuBGR, OpenCV, MultiOpenCvContext<CuBGR>);
#endif

#ifdef CU_IMG_HAS_WXWIDGETS
    CuImg_MakeDiscreteImageContextType(CuRGBA, wxWidgets, WxImageDiscreteContext);
#endif

#ifdef CU_IMG_HAS_GRAPHICSMAGICK
#ifdef CU_IMG_GM_USE_DEPTH_8
    CuImg_MakeDiscreteImageContextType(CuRGBOpacity, GraphicsMagick, GraphicsMagickContext<CuRGBOpacity>);
    CuImg_MakeDiscreteImageContextType(CuRGBOpacity, GraphicsMagickSub, GraphicsMagickSubContext<CuRGBOpacity>);
    CuImg_MakeMultiImageContextType(CuRGBOpacity, GraphicsMagick, MultiGraphicsMagickContext<CuRGBOpacity>);
#endif
#ifdef CU_IMG_GM_USE_DEPTH_16
    CuImg_MakeDiscreteImageContextType(CuRGBOpacity16, GraphicsMagick, GraphicsMagickContext<CuRGBOpacity16>);
    CuImg_MakeDiscreteImageContextType(CuRGBOpacity16, GraphicsMagickSub, GraphicsMagickSubContext<CuRGBOpacity16>);
    CuImg_MakeMultiImageContextType(CuRGBOpacity16, GraphicsMagick, MultiGraphicsMagickContext<CuRGBOpacity16>);
#endif
#endif

#ifdef CU_IMG_HAS_LIBRAW
    CuImg_MakeImageContextType(CuRGB, LibRaw, LibRawContext<CuRGB>);
    CuImg_MakeImageContextType(CuRGB16, LibRaw, LibRawContext<CuRGB16>);
#endif

#ifdef CU_IMG_HAS_ADOBE_DNG
    CuImg_MakeImageContextType(CuGray, AdobeDng, AdobeDngContext<CuGray>);
    CuImg_MakeImageContextType(CuGray16, AdobeDng, AdobeDngContext<CuGray16>);
    CuImg_MakeImageContextType(CuRGB, AdobeDng, AdobeDngContext<CuRGB>);
    CuImg_MakeImageContextType(CuRGB16, AdobeDng, AdobeDngContext<CuRGB16>);
    CuImg_MakeImageContextType(CuRGB32f, AdobeDng, AdobeDngContext<CuRGB32f>);
    CuImg_MakeImageContextType(CuRGBA, AdobeDng, AdobeDngContext<CuRGBA>);
    CuImg_MakeImageContextType(CuRGBA16, AdobeDng, AdobeDngContext<CuRGBA16>);
#endif

#ifdef CU_IMG_HAS_FFMPEG
    CuImg_MakeImageContextType(CuRGB, FFmpeg, FFmpegContext<CuRGB>);
    CuImg_MakeImageContextType(CuRGBA, FFmpeg, FFmpegContext<CuRGBA>);
    CuImg_MakeImageContextType(CuBGR, FFmpeg, FFmpegContext<CuBGR>);
    CuImg_MakeImageContextType(CuRGB, FFmpegSub, FFmpegSubContext<CuRGB>);
    CuImg_MakeImageContextType(CuRGBA, FFmpegSub, FFmpegSubContext<CuRGBA>);
    CuImg_MakeImageContextType(CuBGR, FFmpegSub, FFmpegSubContext<CuBGR>);
    CuImg_MakeMultiImageContextType(CuRGB, FFmpeg, MultiFFmpegContext<CuRGB>);
    CuImg_MakeMultiImageContextType(CuRGBA, FFmpeg, MultiFFmpegContext<CuRGBA>);
    CuImg_MakeMultiImageContextType(CuBGR, FFmpeg, MultiFFmpegContext<CuBGR>);
#endif

};
