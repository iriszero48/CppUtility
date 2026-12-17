#pragma once

/**
 * @file File.hpp
 * @brief 图像文件加载/保存入口：按图像类型特化分派到各后端实现。
 *
 * @par 宏约定
 * - 环境宏：@c CU_IMG_HAS_* （与 @ref Image.hpp 相同），控制包含/注册哪些后端
 * - 功能宏：@c CuImg_MakeImageFileDef* （展开便捷 Load/Save API）
 *
 * @note 无特化时 @c LoadFile / @c SaveFile 会 @c static_assert 失败。
 *
 * @par Usage
 * @code
 * ImageRGBA img;
 * CuImg::LoadFile(std::filesystem::path{u8"in.png"}, img);
 * // 或返回值形式（需已启用对应后端）：
 * // auto img2 = CuImg::LoadFile_Image<CuRGBA, Backend::STB>(path);
 * @endcode
 *
 * @par SaveFile 用法
 * @code
 * CuImg::SaveFile(std::filesystem::path{u8"out.png"}, img);
 * @endcode
 */

#include "Image.hpp"
#include "Exception.hpp"

#include "File_Utility.hpp"

#include "../String/String.hpp"

#ifdef CU_IMG_HAS_STB
#include "File_STB.hpp"
#endif

#ifdef CU_IMG_HAS_DIRECTXTEX
#include "File_DirectXTex.hpp"
#endif

#ifdef CU_IMG_HAS_QT
#include "File_QT.hpp"
#endif

#ifdef CU_IMG_HAS_WXWIDGETS
#include "File_wxWidgets.hpp"
#endif

#ifdef CU_IMG_HAS_OPENCV
#include "File_OPENCV.hpp"
#endif

#ifdef CU_IMG_HAS_GRAPHICSMAGICK
#include "File_GraphicsMagick.hpp"
#endif

#ifdef CU_IMG_HAS_LIBRAW
#include "File_LibRaw.hpp"
#endif

#ifdef CU_IMG_HAS_ADOBE_DNG
#include "File_AdobeDng.hpp"
#endif

#ifdef CU_IMG_HAS_FFMPEG
#include "File_FFmpeg.hpp"
#endif

namespace CuImg
{
    namespace Detail
    {
        template <typename Img>
        struct LoadFile
        {
            void operator()(const std::filesystem::path &, Img &)
            {
                static_assert(sizeof(Img) == 0, "CuImg::LoadFile: no specialization for this image type");
            }
        };

        template <typename Img>
        struct SaveFile
        {
            void operator()(const std::filesystem::path &, const Img &)
            {
                static_assert(sizeof(Img) == 0, "CuImg::SaveFile: no specialization for this image type");
            }
        };

#define CuImg__MakeImageLoadFileImpl(Color, Backend, Impl, Image)                                                  \
    template <>                                                                                             \
    struct LoadFile<Image<Color, Backend>>                                                                  \
    {                                                                                                       \
        void operator()(const std::filesystem::path &path, Image<Color, Backend> &img) { Impl(path, img); } \
    }

#define CuImg__MakeImageSaveFileImpl(Color, Backend, Impl, Image)                                                        \
    template <>                                                                                                   \
    struct SaveFile<Image<Color, Backend>>                                                                        \
    {                                                                                                             \
        void operator()(const std::filesystem::path &path, const Image<Color, Backend> &img) { Impl(path, img); } \
    }

#define CuImg__MakeImageLoadFile(Color, Backend, Impl) CuImg__MakeImageLoadFileImpl(Color, Backend, Impl, Image)
#define CuImg__MakeDiscreteImageLoadFile(Color, Backend, Impl) CuImg__MakeImageLoadFileImpl(Color, Backend, Impl, DiscreteImage)
#define CuImg__MakeMultiImageLoadFile(Color, Backend, Impl) CuImg__MakeImageLoadFileImpl(Color, Backend, Impl, MultiImage)

#define CuImg__MakeImageSaveFile(Color, Backend, Impl) CuImg__MakeImageSaveFileImpl(Color, Backend, Impl, Image)
#define CuImg__MakeDiscreteImageSaveFile(Color, Backend, Impl) CuImg__MakeImageSaveFileImpl(Color, Backend, Impl, DiscreteImage)
#define CuImg__MakeMultiImageSaveFile(Color, Backend, Impl) CuImg__MakeImageSaveFileImpl(Color, Backend, Impl, MultiImage)

#ifdef CU_IMG_HAS_STB
        CuImg__MakeImageLoadFile(CuGray, Backend::STB, STB::StbLoadFileImpl<CuGray>);
        CuImg__MakeImageLoadFile(CuGray16, Backend::STB, STB::StbLoadFileImpl<CuGray16>);
        CuImg__MakeImageLoadFile(CuRGB, Backend::STB, STB::StbLoadFileImpl<CuRGB>);
        CuImg__MakeImageLoadFile(CuRGB16, Backend::STB, STB::StbLoadFileImpl<CuRGB16>);
        CuImg__MakeImageLoadFile(CuRGB32f, Backend::STB, STB::StbLoadFileImpl<CuRGB32f>);
        CuImg__MakeImageLoadFile(CuRGBA, Backend::STB, STB::StbLoadFileImpl<CuRGBA>);
        CuImg__MakeImageLoadFile(CuRGBA16, Backend::STB, STB::StbLoadFileImpl<CuRGBA16>);

        CuImg__MakeImageSaveFile(CuGray, Backend::STB, STB::StbSaveFileImpl<CuGray>);
        CuImg__MakeImageSaveFile(CuRGB, Backend::STB, STB::StbSaveFileImpl<CuRGB>);
        CuImg__MakeImageSaveFile(CuRGB32f, Backend::STB, STB::StbSaveFileImpl<CuRGB32f>);
        CuImg__MakeImageSaveFile(CuRGBA, Backend::STB, STB::StbSaveFileImpl<CuRGBA>);

        CuImg__MakeMultiImageLoadFile(CuGray, Backend::STB, STB::StbLoadMultiImage<CuGray>);
        CuImg__MakeMultiImageLoadFile(CuRGB, Backend::STB, STB::StbLoadMultiImage<CuRGB>);
        CuImg__MakeMultiImageLoadFile(CuRGBA, Backend::STB, STB::StbLoadMultiImage<CuRGBA>);
#endif

#ifdef CU_IMG_HAS_DIRECTXTEX
        CuImg__MakeImageLoadFile(CuRGBA, Backend::DirectXTex, DxTex::DirectXTexLoadFile);
        CuImg__MakeImageSaveFile(CuRGBA, Backend::DirectXTex, DxTex::DirectXTexSaveFile);
        CuImg__MakeMultiImageLoadFile(CuRGBA, Backend::DirectXTex, DxTex::DirectXTexLoadFile);
        CuImg__MakeMultiImageSaveFile(CuRGBA, Backend::DirectXTex, DxTex::DirectXTexSaveFile);
#endif

#ifdef CU_IMG_HAS_QT
#define CuImg__MakeQtLoadFile(c, f) CuImg__MakeImageLoadFile(c, Backend::QT, (QT::QtLoadFile<c, f>))
#define CuImg__MakeQtSaveFile(c) CuImg__MakeImageSaveFile(c, Backend::QT, (QT::QtSaveFile<c>))
#define CuImg__MakeQtLoadMulti(c) CuImg__MakeMultiImageLoadFile(c, Backend::QT, (QT::QtLoadMultiImage<c>))
#define CuImg__MakeQtSaveMulti(c) CuImg__MakeMultiImageSaveFile(c, Backend::QT, (QT::QtSaveMultiImage<c>))

        CuImg__MakeQtLoadFile(CuGray, QImage::Format::Format_Grayscale8);
        CuImg__MakeQtLoadFile(CuGray16, QImage::Format::Format_Grayscale16);
        CuImg__MakeQtLoadFile(CuRGB, QImage::Format::Format_RGB888);
        CuImg__MakeQtLoadFile(CuBGR, QImage::Format::Format_BGR888);
        CuImg__MakeQtLoadFile(CuRGBA, QImage::Format::Format_RGBA8888);
        CuImg__MakeQtLoadFile(CuRGBA16, QImage::Format::Format_RGBA64);

        CuImg__MakeQtSaveFile(CuGray);
        CuImg__MakeQtSaveFile(CuGray16);
        CuImg__MakeQtSaveFile(CuRGB);
        CuImg__MakeQtSaveFile(CuBGR);
        CuImg__MakeQtSaveFile(CuRGBA);
        CuImg__MakeQtSaveFile(CuRGBA16);

        CuImg__MakeQtLoadMulti(CuGray);
        CuImg__MakeQtLoadMulti(CuGray16);
        CuImg__MakeQtLoadMulti(CuRGB);
        CuImg__MakeQtLoadMulti(CuBGR);
        CuImg__MakeQtLoadMulti(CuRGBA);
        CuImg__MakeQtLoadMulti(CuRGBA16);
        CuImg__MakeQtSaveMulti(CuGray);
        CuImg__MakeQtSaveMulti(CuGray16);
        CuImg__MakeQtSaveMulti(CuRGB);
        CuImg__MakeQtSaveMulti(CuBGR);
        CuImg__MakeQtSaveMulti(CuRGBA);
        CuImg__MakeQtSaveMulti(CuRGBA16);

#endif

#ifdef CU_IMG_HAS_WXWIDGETS
        CuImg__MakeDiscreteImageLoadFile(CuRGBA, Backend::wxWidgets, WxWidgets::WxImageLoadFileImpl);
        CuImg__MakeDiscreteImageSaveFile(CuRGBA, Backend::wxWidgets, WxWidgets::WxImageSaveFileImpl);
#endif

#ifdef CU_IMG_HAS_OPENCV
        CuImg__MakeImageLoadFile(CuGray, Backend::OpenCV, OCV::OpenCvLoadFile<CuGray>);
        CuImg__MakeImageLoadFile(CuGray16, Backend::OpenCV, OCV::OpenCvLoadFile<CuGray16>);
        CuImg__MakeImageLoadFile(CuRGB, Backend::OpenCV, OCV::OpenCvLoadFile<CuRGB>);
        CuImg__MakeImageLoadFile(CuRGB16, Backend::OpenCV, OCV::OpenCvLoadFile<CuRGB16>);
        CuImg__MakeImageLoadFile(CuRGB32f, Backend::OpenCV, OCV::OpenCvLoadFile<CuRGB32f>);
        CuImg__MakeImageLoadFile(CuRGBA, Backend::OpenCV, OCV::OpenCvLoadFile<CuRGBA>);
        CuImg__MakeImageLoadFile(CuBGR, Backend::OpenCV, OCV::OpenCvLoadFile<CuBGR>);
        CuImg__MakeImageSaveFile(CuGray, Backend::OpenCV, OCV::OpenCvSaveFile<CuGray>);
        CuImg__MakeImageSaveFile(CuGray16, Backend::OpenCV, OCV::OpenCvSaveFile<CuGray16>);
        CuImg__MakeImageSaveFile(CuRGB, Backend::OpenCV, OCV::OpenCvSaveFile<CuRGB>);
        CuImg__MakeImageSaveFile(CuRGB16, Backend::OpenCV, OCV::OpenCvSaveFile<CuRGB16>);
        CuImg__MakeImageSaveFile(CuRGB32f, Backend::OpenCV, OCV::OpenCvSaveFile<CuRGB32f>);
        CuImg__MakeImageSaveFile(CuRGBA, Backend::OpenCV, OCV::OpenCvSaveFile<CuRGBA>);
        CuImg__MakeImageSaveFile(CuBGR, Backend::OpenCV, OCV::OpenCvSaveFile<CuBGR>);

        CuImg__MakeMultiImageLoadFile(CuGray, Backend::OpenCV, OCV::OpenCvLoadMultiImage<CuGray>);
        CuImg__MakeMultiImageLoadFile(CuGray16, Backend::OpenCV, OCV::OpenCvLoadMultiImage<CuGray16>);
        CuImg__MakeMultiImageLoadFile(CuRGB, Backend::OpenCV, OCV::OpenCvLoadMultiImage<CuRGB>);
        CuImg__MakeMultiImageLoadFile(CuRGBA, Backend::OpenCV, OCV::OpenCvLoadMultiImage<CuRGBA>);
        CuImg__MakeMultiImageLoadFile(CuBGR, Backend::OpenCV, OCV::OpenCvLoadMultiImage<CuBGR>);
        CuImg__MakeMultiImageSaveFile(CuGray, Backend::OpenCV, OCV::OpenCvSaveMultiImage<CuGray>);
        CuImg__MakeMultiImageSaveFile(CuGray16, Backend::OpenCV, OCV::OpenCvSaveMultiImage<CuGray16>);
        CuImg__MakeMultiImageSaveFile(CuRGB, Backend::OpenCV, OCV::OpenCvSaveMultiImage<CuRGB>);
        CuImg__MakeMultiImageSaveFile(CuRGBA, Backend::OpenCV, OCV::OpenCvSaveMultiImage<CuRGBA>);
        CuImg__MakeMultiImageSaveFile(CuBGR, Backend::OpenCV, OCV::OpenCvSaveMultiImage<CuBGR>);
#endif

#ifdef CU_IMG_HAS_GRAPHICSMAGICK
#ifdef CU_IMG_GM_USE_DEPTH_8
        CuImg__MakeDiscreteImageLoadFile(CuRGBOpacity, Backend::GraphicsMagick, GraphicsMagick::GraphicsMagickLoadFile<CuRGBOpacity>);
        CuImg__MakeDiscreteImageSaveFile(CuRGBOpacity, Backend::GraphicsMagick, GraphicsMagick::GraphicsMagickSaveFile<CuRGBOpacity>);
        CuImg__MakeMultiImageLoadFile(CuRGBOpacity, Backend::GraphicsMagick, GraphicsMagick::GraphicsMagickLoadMultiImage<CuRGBOpacity>);
        CuImg__MakeMultiImageSaveFile(CuRGBOpacity, Backend::GraphicsMagick, GraphicsMagick::GraphicsMagickSaveMultiImage<CuRGBOpacity>);
#endif
#ifdef CU_IMG_GM_USE_DEPTH_16
        CuImg__MakeDiscreteImageLoadFile(CuRGBOpacity16, Backend::GraphicsMagick, GraphicsMagick::GraphicsMagickLoadFile<CuRGBOpacity16>);
        CuImg__MakeDiscreteImageSaveFile(CuRGBOpacity16, Backend::GraphicsMagick, GraphicsMagick::GraphicsMagickSaveFile<CuRGBOpacity16>);
        CuImg__MakeMultiImageLoadFile(CuRGBOpacity16, Backend::GraphicsMagick, GraphicsMagick::GraphicsMagickLoadMultiImage<CuRGBOpacity16>);
        CuImg__MakeMultiImageSaveFile(CuRGBOpacity16, Backend::GraphicsMagick, GraphicsMagick::GraphicsMagickSaveMultiImage<CuRGBOpacity16>);
#endif
#endif

#ifdef CU_IMG_HAS_LIBRAW
        CuImg__MakeImageLoadFile(CuRGB, Backend::LibRaw, LibRawDetail::LibRawLoadFile<CuRGB>);
        CuImg__MakeImageLoadFile(CuRGB16, Backend::LibRaw, LibRawDetail::LibRawLoadFile<CuRGB16>);
#endif

#ifdef CU_IMG_HAS_ADOBE_DNG
        CuImg__MakeImageLoadFile(CuGray, Backend::AdobeDng, AdobeDngDetail::AdobeDngLoadFile<CuGray>);
        CuImg__MakeImageLoadFile(CuGray16, Backend::AdobeDng, AdobeDngDetail::AdobeDngLoadFile<CuGray16>);
        CuImg__MakeImageLoadFile(CuRGB, Backend::AdobeDng, AdobeDngDetail::AdobeDngLoadFile<CuRGB>);
        CuImg__MakeImageLoadFile(CuRGB16, Backend::AdobeDng, AdobeDngDetail::AdobeDngLoadFile<CuRGB16>);
        CuImg__MakeImageLoadFile(CuRGB32f, Backend::AdobeDng, AdobeDngDetail::AdobeDngLoadFile<CuRGB32f>);
        CuImg__MakeImageLoadFile(CuRGBA, Backend::AdobeDng, AdobeDngDetail::AdobeDngLoadFile<CuRGBA>);
        CuImg__MakeImageLoadFile(CuRGBA16, Backend::AdobeDng, AdobeDngDetail::AdobeDngLoadFile<CuRGBA16>);
        CuImg__MakeImageSaveFile(CuGray, Backend::AdobeDng, AdobeDngDetail::AdobeDngSaveFile<CuGray>);
        CuImg__MakeImageSaveFile(CuGray16, Backend::AdobeDng, AdobeDngDetail::AdobeDngSaveFile<CuGray16>);
        CuImg__MakeImageSaveFile(CuRGB, Backend::AdobeDng, AdobeDngDetail::AdobeDngSaveFile<CuRGB>);
        CuImg__MakeImageSaveFile(CuRGB16, Backend::AdobeDng, AdobeDngDetail::AdobeDngSaveFile<CuRGB16>);
        CuImg__MakeImageSaveFile(CuRGB32f, Backend::AdobeDng, AdobeDngDetail::AdobeDngSaveFile<CuRGB32f>);
        CuImg__MakeImageSaveFile(CuRGBA, Backend::AdobeDng, AdobeDngDetail::AdobeDngSaveFile<CuRGBA>);
        CuImg__MakeImageSaveFile(CuRGBA16, Backend::AdobeDng, AdobeDngDetail::AdobeDngSaveFile<CuRGBA16>);
#endif

#ifdef CU_IMG_HAS_FFMPEG
        CuImg__MakeImageLoadFile(CuGray, Backend::FFmpeg, FFmpegImg::FFmpegLoadFile<CuGray>);
        CuImg__MakeImageLoadFile(CuGray16, Backend::FFmpeg, FFmpegImg::FFmpegLoadFile<CuGray16>);
        CuImg__MakeImageLoadFile(CuRGB, Backend::FFmpeg, FFmpegImg::FFmpegLoadFile<CuRGB>);
        CuImg__MakeImageLoadFile(CuRGB16, Backend::FFmpeg, FFmpegImg::FFmpegLoadFile<CuRGB16>);
        CuImg__MakeImageLoadFile(CuRGB32f, Backend::FFmpeg, FFmpegImg::FFmpegLoadFile<CuRGB32f>);
        CuImg__MakeImageLoadFile(CuRGBA, Backend::FFmpeg, FFmpegImg::FFmpegLoadFile<CuRGBA>);
        CuImg__MakeImageLoadFile(CuRGBA16, Backend::FFmpeg, FFmpegImg::FFmpegLoadFile<CuRGBA16>);
        CuImg__MakeImageLoadFile(CuBGR, Backend::FFmpeg, FFmpegImg::FFmpegLoadFile<CuBGR>);
        CuImg__MakeImageSaveFile(CuGray, Backend::FFmpeg, FFmpegImg::FFmpegSaveFile<CuGray>);
        CuImg__MakeImageSaveFile(CuGray16, Backend::FFmpeg, FFmpegImg::FFmpegSaveFile<CuGray16>);
        CuImg__MakeImageSaveFile(CuRGB, Backend::FFmpeg, FFmpegImg::FFmpegSaveFile<CuRGB>);
        CuImg__MakeImageSaveFile(CuRGB16, Backend::FFmpeg, FFmpegImg::FFmpegSaveFile<CuRGB16>);
        CuImg__MakeImageSaveFile(CuRGB32f, Backend::FFmpeg, FFmpegImg::FFmpegSaveFile<CuRGB32f>);
        CuImg__MakeImageSaveFile(CuRGBA, Backend::FFmpeg, FFmpegImg::FFmpegSaveFile<CuRGBA>);
        CuImg__MakeImageSaveFile(CuRGBA16, Backend::FFmpeg, FFmpegImg::FFmpegSaveFile<CuRGBA16>);
        CuImg__MakeImageSaveFile(CuBGR, Backend::FFmpeg, FFmpegImg::FFmpegSaveFile<CuBGR>);
        CuImg__MakeMultiImageLoadFile(CuGray, Backend::FFmpeg, FFmpegImg::FFmpegLoadMultiImage<CuGray>);
        CuImg__MakeMultiImageLoadFile(CuGray16, Backend::FFmpeg, FFmpegImg::FFmpegLoadMultiImage<CuGray16>);
        CuImg__MakeMultiImageLoadFile(CuRGB, Backend::FFmpeg, FFmpegImg::FFmpegLoadMultiImage<CuRGB>);
        CuImg__MakeMultiImageLoadFile(CuRGB16, Backend::FFmpeg, FFmpegImg::FFmpegLoadMultiImage<CuRGB16>);
        CuImg__MakeMultiImageLoadFile(CuRGB32f, Backend::FFmpeg, FFmpegImg::FFmpegLoadMultiImage<CuRGB32f>);
        CuImg__MakeMultiImageLoadFile(CuRGBA, Backend::FFmpeg, FFmpegImg::FFmpegLoadMultiImage<CuRGBA>);
        CuImg__MakeMultiImageLoadFile(CuRGBA16, Backend::FFmpeg, FFmpegImg::FFmpegLoadMultiImage<CuRGBA16>);
        CuImg__MakeMultiImageLoadFile(CuBGR, Backend::FFmpeg, FFmpegImg::FFmpegLoadMultiImage<CuBGR>);
        CuImg__MakeMultiImageSaveFile(CuGray, Backend::FFmpeg, FFmpegImg::FFmpegSaveMultiImage<CuGray>);
        CuImg__MakeMultiImageSaveFile(CuGray16, Backend::FFmpeg, FFmpegImg::FFmpegSaveMultiImage<CuGray16>);
        CuImg__MakeMultiImageSaveFile(CuRGB, Backend::FFmpeg, FFmpegImg::FFmpegSaveMultiImage<CuRGB>);
        CuImg__MakeMultiImageSaveFile(CuRGB16, Backend::FFmpeg, FFmpegImg::FFmpegSaveMultiImage<CuRGB16>);
        CuImg__MakeMultiImageSaveFile(CuRGB32f, Backend::FFmpeg, FFmpegImg::FFmpegSaveMultiImage<CuRGB32f>);
        CuImg__MakeMultiImageSaveFile(CuRGBA, Backend::FFmpeg, FFmpegImg::FFmpegSaveMultiImage<CuRGBA>);
        CuImg__MakeMultiImageSaveFile(CuRGBA16, Backend::FFmpeg, FFmpegImg::FFmpegSaveMultiImage<CuRGBA16>);
        CuImg__MakeMultiImageSaveFile(CuBGR, Backend::FFmpeg, FFmpegImg::FFmpegSaveMultiImage<CuBGR>);
#endif

    }

    /**
     * @brief 按 @p img 的像素/后端类型特化从磁盘加载图像。
     * @tparam Img @c Image / @c DiscreteImage / @c MultiImage 实例
     * @param[in] path 文件路径
     * @param[out] img 输出的图像对象（由加载实现填充）
     */
    template <typename Img>
    void LoadFile(const std::filesystem::path &path, Img &img)
    {
        Detail::LoadFile<Img>{}(path, img);
    }

    /**
     * @brief 加载并返回 @c Image&lt;T,B&gt; 。
     * @tparam T 像素类型
     * @tparam B 后端
     * @param[in] path 文件路径
     * @return 已加载的连续图
     */
    template <typename T = CuRGBA, Backend B>
    decltype(auto) LoadFile_Image(const std::filesystem::path &path)
    {
        Image<T, B> ret{};
        LoadFile(path, ret);
        return ret;
    }

    /**
     * @brief 加载并返回 @c DiscreteImage&lt;T,B&gt; 。
     * @tparam T 像素类型
     * @tparam B 后端
     * @param[in] path 文件路径
     * @return 已加载的离散图
     */
    template <typename T = CuRGBA, Backend B>
    decltype(auto) LoadFile_DiscreteImage(const std::filesystem::path &path)
    {
        DiscreteImage<T, B> ret{};
        LoadFile(path, ret);
        return ret;
    }

    /**
     * @brief 加载并返回 @c MultiImage&lt;T,B&gt; 。
     * @tparam T 像素类型
     * @tparam B 后端
     * @param[in] path 文件路径
     * @return 已加载的多帧图
     */
    template <typename T = CuRGBA, Backend B>
    decltype(auto) LoadFile_MultiImage(const std::filesystem::path &path)
    {
        MultiImage<T, B> ret{};
        LoadFile(path, ret);
        return ret;
    }

    /**
     * @brief 按 @p img 类型将图像写入文件。
     * @tparam Img 图像门面类型
     * @param[in] path 目标路径
     * @param[in] img 源图像
     */
    template <typename Img>
    void SaveFile(const std::filesystem::path &path, const Img &img)
    {
        Detail::SaveFile<Img>{}(path, img);
    }

#define CuImg__MakeImageFileDefImpl(C, B, I)                                                                                                           \
    inline void LoadFile_##I##C##_##B(const std::filesystem::path &path, I<Cu##C, Backend::B> &img) { LoadFile(path, img); }                     \
    inline I<Cu##C, Backend::B> LoadFile_##I##C##_##B(const std::filesystem::path &path) { return LoadFile_##I<Cu##C, Backend::B>(path); }

/** @def CuImg_MakeImageFileDef
 *  @brief 为 Image&lt;CuC, Backend::B&gt; 生成 LoadFile_ImageC_B 便捷 API。
 */
#define CuImg_MakeImageFileDef(C, B) CuImg__MakeImageFileDefImpl(C, B, Image)
/** @def CuImg_MakeDiscreteImageFileDef
 *  @brief 为离散图生成 LoadFile_DiscreteImageC_B。
 */
#define CuImg_MakeDiscreteImageFileDef(C, B) CuImg__MakeImageFileDefImpl(C, B, DiscreteImage)
/** @def CuImg_MakeMultiImageFileDef
 *  @brief 为多帧图生成 LoadFile_MultiImageC_B。
 */
#define CuImg_MakeMultiImageFileDef(C, B) CuImg__MakeImageFileDefImpl(C, B, MultiImage)

    /** @cond CuImgFileMacros */
#ifdef CU_IMG_HAS_STB
    CuImg_MakeImageFileDef(Gray, STB);
    CuImg_MakeImageFileDef(Gray16, STB);
    CuImg_MakeImageFileDef(RGBA, STB);
    CuImg_MakeImageFileDef(RGBA16, STB);
    CuImg_MakeImageFileDef(RGB, STB);
    CuImg_MakeImageFileDef(RGB16, STB);
    CuImg_MakeImageFileDef(RGB32f, STB);
#endif

#ifdef CU_IMG_HAS_QT
    CuImg_MakeImageFileDef(Gray, QT);
    CuImg_MakeImageFileDef(Gray16, QT);
    CuImg_MakeImageFileDef(RGB, QT);
    CuImg_MakeImageFileDef(BGR, QT);
    CuImg_MakeImageFileDef(RGBA, QT);
    CuImg_MakeImageFileDef(RGBA16, QT);
#endif

#ifdef CU_IMG_HAS_WXWIDGETS
    CuImg_MakeDiscreteImageFileDef(RGBA, wxWidgets);
#endif

#ifdef CU_IMG_HAS_OPENCV
    CuImg_MakeImageFileDef(Gray, OpenCV);
    CuImg_MakeImageFileDef(Gray16, OpenCV);
    CuImg_MakeImageFileDef(RGBA, OpenCV);
    CuImg_MakeImageFileDef(RGB, OpenCV);
    CuImg_MakeImageFileDef(RGB16, OpenCV);
    CuImg_MakeImageFileDef(RGB32f, OpenCV);
    CuImg_MakeImageFileDef(BGR, OpenCV);
#endif

#ifdef CU_IMG_HAS_GRAPHICSMAGICK
#ifdef CU_IMG_GM_USE_DEPTH_8
    CuImg_MakeDiscreteImageFileDef(RGBOpacity, GraphicsMagick);
#endif
#ifdef CU_IMG_GM_USE_DEPTH_16
    CuImg_MakeDiscreteImageFileDef(RGBOpacity16, GraphicsMagick);
#endif
#endif

#ifdef CU_IMG_HAS_FFMPEG
    CuImg_MakeImageFileDef(Gray, FFmpeg);
    CuImg_MakeImageFileDef(Gray16, FFmpeg);
    CuImg_MakeImageFileDef(RGB, FFmpeg);
    CuImg_MakeImageFileDef(RGB16, FFmpeg);
    CuImg_MakeImageFileDef(RGB32f, FFmpeg);
    CuImg_MakeImageFileDef(RGBA, FFmpeg);
    CuImg_MakeImageFileDef(RGBA16, FFmpeg);
    CuImg_MakeImageFileDef(BGR, FFmpeg);
#endif
    /** @endcond */
};
