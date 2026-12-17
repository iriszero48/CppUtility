#pragma once

/**
 * @file Context.hpp
 * @brief 按像素类型与 @c Backend 映射到具体上下文类型（@c *ContextType 特化）。
 *
 * @note @c Image.hpp 以本文件为聚合入口：按 @c CU_IMG_HAS_* 条件包含各后端
 *       @c Context_*.hpp 并注册特化；未启用的后端无对应映射。
 * @note @c Context_None.hpp 始终包含（@c Backend::None）。各 @c Context_*.hpp
 *       亦可在对应 @c CU_IMG_HAS_* 已定义时单独包含；它们自身仍以该宏自守卫。
 */

#include "Backend.hpp"
#include "Context_None.hpp"
#ifdef CU_IMG_HAS_STB
#include "Context_STB.hpp"
#endif
#ifdef CU_IMG_HAS_DIRECTXTEX
#include "Context_DirectXTex.hpp"
#endif
#ifdef CU_IMG_HAS_QT
#include "Context_QT.hpp"
#endif
#ifdef CU_IMG_HAS_WXWIDGETS
#include "Context_wxWidgets.hpp"
#endif
#ifdef CU_IMG_HAS_GRAPHICSMAGICK
#include "Context_GraphicsMagick.hpp"
#endif
#ifdef CU_IMG_HAS_OPENCV
#include "Context_OPENCV.hpp"
#endif
#ifdef CU_IMG_HAS_LIBRAW
#include "Context_LibRaw.hpp"
#endif
#ifdef CU_IMG_HAS_ADOBE_DNG
#include "Context_AdobeDng.hpp"
#endif
#ifdef CU_IMG_HAS_FFMPEG
#include "Context_FFmpeg.hpp"
#endif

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

/** @def CuImg__MakeContextType
 *  @brief 内部：为 @c DiscreteImageContextType / @c ImageContextType / @c MultiImageContextType 注册特化。
 *  @hideinitializer
 */
#define CuImg__MakeContextType(i, c, b, t) \
    template <>                     \
    struct i<c, Backend::b>         \
    {                               \
        using Type = t;             \
    }

/** @def CuImg_MakeDiscreteImageContextType
 *  @brief 注册离散图上下文类型映射：像素 @c c 、后端 @c b → 上下文 @c t 。
 */
#define CuImg_MakeDiscreteImageContextType(c, b, t) CuImg__MakeContextType(DiscreteImageContextType, c, b, t)
/** @def CuImg_MakeImageContextType
 *  @brief 注册连续图上下文类型映射。
 */
#define CuImg_MakeImageContextType(c, b, t) CuImg__MakeContextType(ImageContextType, c, b, t)
/** @def CuImg_MakeMultiImageContextType
 *  @brief 注册多帧图上下文类型映射。
 */
#define CuImg_MakeMultiImageContextType(c, b, t) CuImg__MakeContextType(MultiImageContextType, c, b, t)

    /** @brief @c Backend::None → @c StdContext&lt;T&gt; 。 */
    template <typename T>
    struct ImageContextType<T, Backend::None>
    {
        using Type = StdContext<T>; /**< 映射的连续图上下文类型 */
    };

    /** @cond CuImgContextTypeMacros */
#ifdef CU_IMG_HAS_STB
    CuImg_MakeImageContextType(CuGray, STB, StbContext<CuGray>);
    CuImg_MakeImageContextType(CuGray16, STB, StbContext<CuGray16>);
    CuImg_MakeImageContextType(CuRGB, STB, StbContext<CuRGB>);
    CuImg_MakeImageContextType(CuRGB16, STB, StbContext<CuRGB16>);
    CuImg_MakeImageContextType(CuRGB32f, STB, StbContext<CuRGB32f>);
    CuImg_MakeImageContextType(CuRGBA, STB, StbContext<CuRGBA>);
    CuImg_MakeImageContextType(CuRGBA16, STB, StbContext<CuRGBA16>);
    CuImg_MakeMultiImageContextType(CuGray, STB, MultiStbContext<CuGray>);
    CuImg_MakeMultiImageContextType(CuRGB, STB, MultiStbContext<CuRGB>);
    CuImg_MakeMultiImageContextType(CuRGBA, STB, MultiStbContext<CuRGBA>);
#endif

#ifdef CU_IMG_HAS_DIRECTXTEX
    CuImg_MakeImageContextType(CuRGBA, DirectXTex, DirectXTexImageContext);
    CuImg_MakeMultiImageContextType(CuRGBA, DirectXTex, MultiDirectXTexContext);
#endif

#ifdef CU_IMG_HAS_QT
    CuImg_MakeImageContextType(CuGray, QT, QtImageContext<CuGray>);
    CuImg_MakeImageContextType(CuGray16, QT, QtImageContext<CuGray16>);
    CuImg_MakeImageContextType(CuRGB, QT, QtImageContext<CuRGB>);
    CuImg_MakeImageContextType(CuBGR, QT, QtImageContext<CuBGR>);
    CuImg_MakeImageContextType(CuRGBA, QT, QtImageContext<CuRGBA>);
    CuImg_MakeImageContextType(CuRGBA16, QT, QtImageContext<CuRGBA16>);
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
    CuImg_MakeMultiImageContextType(CuRGBOpacity, GraphicsMagick, MultiGraphicsMagickContext<CuRGBOpacity>);
#endif
#ifdef CU_IMG_GM_USE_DEPTH_16
    CuImg_MakeDiscreteImageContextType(CuRGBOpacity16, GraphicsMagick, GraphicsMagickContext<CuRGBOpacity16>);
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
    CuImg_MakeImageContextType(CuGray, FFmpeg, FFmpegContext<CuGray>);
    CuImg_MakeImageContextType(CuGray16, FFmpeg, FFmpegContext<CuGray16>);
    CuImg_MakeImageContextType(CuRGB, FFmpeg, FFmpegContext<CuRGB>);
    CuImg_MakeImageContextType(CuRGB16, FFmpeg, FFmpegContext<CuRGB16>);
    CuImg_MakeImageContextType(CuRGB32f, FFmpeg, FFmpegContext<CuRGB32f>);
    CuImg_MakeImageContextType(CuRGBA, FFmpeg, FFmpegContext<CuRGBA>);
    CuImg_MakeImageContextType(CuRGBA16, FFmpeg, FFmpegContext<CuRGBA16>);
    CuImg_MakeImageContextType(CuBGR, FFmpeg, FFmpegContext<CuBGR>);
    CuImg_MakeMultiImageContextType(CuGray, FFmpeg, MultiFFmpegContext<CuGray>);
    CuImg_MakeMultiImageContextType(CuGray16, FFmpeg, MultiFFmpegContext<CuGray16>);
    CuImg_MakeMultiImageContextType(CuRGB, FFmpeg, MultiFFmpegContext<CuRGB>);
    CuImg_MakeMultiImageContextType(CuRGB16, FFmpeg, MultiFFmpegContext<CuRGB16>);
    CuImg_MakeMultiImageContextType(CuRGB32f, FFmpeg, MultiFFmpegContext<CuRGB32f>);
    CuImg_MakeMultiImageContextType(CuRGBA, FFmpeg, MultiFFmpegContext<CuRGBA>);
    CuImg_MakeMultiImageContextType(CuRGBA16, FFmpeg, MultiFFmpegContext<CuRGBA16>);
    CuImg_MakeMultiImageContextType(CuBGR, FFmpeg, MultiFFmpegContext<CuBGR>);
#endif
    /** @endcond */

};
