#pragma once

/**
 * @file Image.hpp
 * @brief CuImg 图像门面：@c DiscreteImage / @c Image / @c MultiImage 及后端类型别名。
 *
 * @par 可选后端宏（由 CMake / @c target_compile_definitions 注入，无 @c CU_IMG_DISABLE_*）
 * - @c CU_IMG_HAS_STB
 * - @c CU_IMG_HAS_DIRECTXTEX （另可能有 @c CU_IMG_DIRECTXTEX_USE_WIC）
 * - @c CU_IMG_HAS_OPENCV
 * - @c CU_IMG_HAS_QT
 * - @c CU_IMG_HAS_WXWIDGETS
 * - @c CU_IMG_HAS_GRAPHICSMAGICK （另可能有 @c CU_IMG_GM_USE_DEPTH_8 / @c CU_IMG_GM_USE_DEPTH_16）
 * - @c CU_IMG_HAS_LIBRAW
 * - @c CU_IMG_HAS_ADOBE_DNG
 * - @c CU_IMG_HAS_FFMPEG
 *
 * @warning 启用 @c CU_IMG_HAS_STB 时，须在恰好一个翻译单元定义
 *          @c STB_IMAGE_IMPLEMENTATION 与 @c STB_IMAGE_WRITE_IMPLEMENTATION 后再包含对应 stb 头。
 */

#include <algorithm>
#include <cassert>
#include <climits>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <sstream>

#include "Color.hpp"
#include "Context.hpp"
#include "Exception.hpp"

namespace CuImg
{
    /**
     * @brief 离散像素图像门面（上下文未必提供连续 @c Data()）。
     * @tparam T 像素类型
     * @tparam ImageBackend 后端枚举
     */
    template <typename T = CuRGBA, Backend ImageBackend = Backend::None>
    class DiscreteImage
    {
    public:
        using ContextType = typename DiscreteImageContextType<T, ImageBackend>::Type;
        using PixelType = T;

    protected:
        ContextType ctx{};

    public:
        DiscreteImage() = default;

        [[nodiscard]] size_t Width() const { return ctx.Width(); }
        [[nodiscard]] size_t Height() const { return ctx.Height(); }
        [[nodiscard]] size_t Count() const { return ctx.Count(); }
        [[nodiscard]] bool Empty() const { return ctx.Empty(); }

        [[nodiscard]] const ContextType &GetContext() const { return ctx; }
        [[nodiscard]] ContextType &GetContext() { return ctx; }

        [[nodiscard]] decltype(auto) Raw() const { return ctx.Raw(); }
        [[nodiscard]] decltype(auto) Raw() { return ctx.Raw(); }

        [[nodiscard]] decltype(auto) GetInfo() const { return ctx.GetInfo(); }
        [[nodiscard]] decltype(auto) GetInfo() { return ctx.GetInfo(); }
        [[nodiscard]] decltype(auto) GetParam() const { return ctx.GetParam(); }
        [[nodiscard]] decltype(auto) GetParam() { return ctx.GetParam(); }

        [[nodiscard]] decltype(auto) begin() { return ctx.begin(); }
        [[nodiscard]] decltype(auto) begin() const { return ctx.begin(); }
        [[nodiscard]] decltype(auto) end() { return ctx.end(); }
        [[nodiscard]] decltype(auto) end() const { return ctx.end(); }

        [[nodiscard]] decltype(auto) At(const size_t row, const size_t col) const
        {
            return ctx.At(row, col);
        }

        decltype(auto) Set(const size_t row, const size_t col, const T &pix)
        {
            ctx.Set(row, col, pix);
            return *this;
        }
    };

    /**
     * @brief 连续缓冲图像门面，转发上下文的 Data/At/Set/Info/Param。
     * @tparam T 像素类型
     * @tparam ImageBackend 后端枚举
     * @note 无门面级 @c Create ；尺寸由加载或 @c GetContext().Create 等后端能力决定。
     */
    template <typename T = Color::RGBA<uint8_t>, Backend ImageBackend = Backend::None>
    class Image
    {
    public:
        using ContextType = typename ImageContextType<T, ImageBackend>::Type;
        using PixelType = T;

    protected:
        ContextType ctx{};

    public:
        Image() = default;

        [[nodiscard]] std::uint8_t *DataBytes() { return ctx.DataBytes(); }
        [[nodiscard]] const std::uint8_t *DataBytes() const { return ctx.DataBytes(); }

        /** @brief 像素缓冲；默认 @c T* ，可 @c Data&lt;uint8_t&gt;() 等。 */
        template <typename U = T>
        [[nodiscard]] U *Data() { return ctx.template Data<U>(); }
        template <typename U = T>
        [[nodiscard]] const U *Data() const { return ctx.template Data<U>(); }

        /** @brief 第 @p i 行；默认 @c T* 。 */
        template <typename U = T>
        [[nodiscard]] U *Line(const size_t i) { return ctx.template Line<U>(i); }
        template <typename U = T>
        [[nodiscard]] const U *Line(const size_t i) const { return ctx.template Line<U>(i); }
        [[nodiscard]] size_t Width() const { return ctx.Width(); }
        [[nodiscard]] size_t Height() const { return ctx.Height(); }
        [[nodiscard]] size_t Size() const { return ctx.Size(); }
        [[nodiscard]] size_t Count() const { return ctx.Count(); }
        [[nodiscard]] size_t Linesize() const { return ctx.Linesize(); }
        [[nodiscard]] bool Empty() const { return ctx.Empty(); }

        [[nodiscard]] const ContextType &GetContext() const { return ctx; }
        [[nodiscard]] ContextType &GetContext() { return ctx; }

        [[nodiscard]] decltype(auto) Raw() const { return ctx.Raw(); }
        [[nodiscard]] decltype(auto) Raw() { return ctx.Raw(); }

        [[nodiscard]] decltype(auto) GetInfo() const { return ctx.GetInfo(); }
        [[nodiscard]] decltype(auto) GetInfo() { return ctx.GetInfo(); }
        [[nodiscard]] decltype(auto) GetParam() const { return ctx.GetParam(); }
        [[nodiscard]] decltype(auto) GetParam() { return ctx.GetParam(); }

        [[nodiscard]] decltype(auto) begin() { return ctx.begin(); }
        [[nodiscard]] decltype(auto) begin() const { return ctx.begin(); }
        [[nodiscard]] decltype(auto) end() { return ctx.end(); }
        [[nodiscard]] decltype(auto) end() const { return ctx.end(); }

        [[nodiscard]] decltype(auto) At(const size_t row, const size_t col) const
        {
            return ctx.At(row, col);
        }

        decltype(auto) Set(const size_t row, const size_t col, const T &pix)
        {
            ctx.Set(row, col, pix);
            return *this;
        }
    };

    /**
     * @brief 多帧图像门面；@c Size() 为帧数，@c At(i) 为子图。
     * @tparam T 像素类型
     * @tparam ImageBackend 后端枚举
     * @note 子图共享生命周期由各后端上下文内部的 @c shared_ptr 等机制负责。
     */
    template <typename T = CuRGBA, Backend ImageBackend = Backend::None>
    class MultiImage
    {
    public:
        using ContextType = typename MultiImageContextType<T, ImageBackend>::Type;
        using PixelType = T;
        using SubImageType = typename ContextType::SubImageType;

    protected:
        ContextType ctx{};

    public:
        MultiImage() = default;

        [[nodiscard]] ContextType &GetContext() { return ctx; }
        [[nodiscard]] const ContextType &GetContext() const { return ctx; }

        [[nodiscard]] size_t Size() const { return ctx.Size(); }
        [[nodiscard]] bool Empty() const { return ctx.Empty(); }

        [[nodiscard]] decltype(auto) Raw() const { return ctx.Raw(); }
        [[nodiscard]] decltype(auto) Raw() { return ctx.Raw(); }

        [[nodiscard]] decltype(auto) GetInfo() const { return ctx.GetInfo(); }
        [[nodiscard]] decltype(auto) GetInfo() { return ctx.GetInfo(); }
        [[nodiscard]] decltype(auto) GetParam() const { return ctx.GetParam(); }
        [[nodiscard]] decltype(auto) GetParam() { return ctx.GetParam(); }

        [[nodiscard]] decltype(auto) At(const size_t index) { return ctx.At(index); }
        [[nodiscard]] decltype(auto) At(const size_t index) const { return ctx.At(index); }

        [[nodiscard]] decltype(auto) begin() { return ctx.begin(); }
        [[nodiscard]] decltype(auto) end() { return ctx.end(); }
    };

#pragma region TypedefImage
    // Backend::None：自有 sRGB 缓冲（无第三方依赖）
    using ImageGray = Image<CuGray, Backend::None>;
    using ImageGray16 = Image<CuGray16, Backend::None>;
    using ImageRGB = Image<CuRGB, Backend::None>;
    using ImageRGB16 = Image<CuRGB16, Backend::None>;
    using ImageRGB32f = Image<CuRGB32f, Backend::None>;
    using ImageRGBA = Image<CuRGBA, Backend::None>;
    using ImageRGBA16 = Image<CuRGBA16, Backend::None>;
    using ImageBGR = Image<CuBGR, Backend::None>;
    using ImageRGBOpacity = Image<CuRGBOpacity, Backend::None>;
    using ImageRGBOpacity16 = Image<CuRGBOpacity16, Backend::None>;

#define CuImg_MakeImage(C, B) using Image##C##_##B = Image<Cu##C, Backend::B>
#define CuImg_MakeDiscreteImage(C, B) using DiscreteImage##C##_##B = DiscreteImage<Cu##C, Backend::B>
#define CuImg_MakeMultiImage(C, B) using MultiImage##C##_##B = MultiImage<Cu##C, Backend::B>

    CuImg_MakeImage(Gray, Ref);
    CuImg_MakeImage(Gray16, Ref);
    CuImg_MakeImage(RGB, Ref);
    CuImg_MakeImage(RGB16, Ref);
    CuImg_MakeImage(RGB32f, Ref);
    CuImg_MakeImage(RGBA, Ref);
    CuImg_MakeImage(RGBA16, Ref);
    CuImg_MakeImage(BGR, Ref);
    CuImg_MakeImage(RGBOpacity, Ref);
    CuImg_MakeImage(RGBOpacity16, Ref);
    CuImg_MakeImage(Gray, ConstRef);
    CuImg_MakeImage(Gray16, ConstRef);
    CuImg_MakeImage(RGB, ConstRef);
    CuImg_MakeImage(RGB16, ConstRef);
    CuImg_MakeImage(RGB32f, ConstRef);
    CuImg_MakeImage(RGBA, ConstRef);
    CuImg_MakeImage(RGBA16, ConstRef);
    CuImg_MakeImage(BGR, ConstRef);
    CuImg_MakeImage(RGBOpacity, ConstRef);
    CuImg_MakeImage(RGBOpacity16, ConstRef);

#ifdef CU_IMG_HAS_STB
    CuImg_MakeImage(Gray, STB);
    CuImg_MakeImage(Gray16, STB);
    CuImg_MakeImage(RGBA, STB);
    CuImg_MakeImage(RGBA16, STB);
    CuImg_MakeImage(RGB, STB);
    CuImg_MakeImage(RGB16, STB);
    CuImg_MakeImage(RGB32f, STB);
    CuImg_MakeImage(Gray, STBSub);
    CuImg_MakeImage(RGB, STBSub);
    CuImg_MakeImage(RGBA, STBSub);
    CuImg_MakeMultiImage(Gray, STB);
    CuImg_MakeMultiImage(RGB, STB);
    CuImg_MakeMultiImage(RGBA, STB);
#endif

#ifdef CU_IMG_HAS_DIRECTXTEX
    CuImg_MakeImage(RGBA, DirectXTexSub);
    CuImg_MakeMultiImage(RGBA, DirectXTex);
#endif

#ifdef CU_IMG_HAS_QT
    CuImg_MakeImage(Gray, QT);
    CuImg_MakeImage(Gray16, QT);
    CuImg_MakeImage(RGB, QT);
    CuImg_MakeImage(BGR, QT);
    CuImg_MakeImage(RGBA, QT);
    CuImg_MakeImage(RGBA16, QT);
    CuImg_MakeImage(Gray, QTSub);
    CuImg_MakeImage(Gray16, QTSub);
    CuImg_MakeImage(RGB, QTSub);
    CuImg_MakeImage(BGR, QTSub);
    CuImg_MakeImage(RGBA, QTSub);
    CuImg_MakeImage(RGBA16, QTSub);
    CuImg_MakeMultiImage(Gray, QT);
    CuImg_MakeMultiImage(Gray16, QT);
    CuImg_MakeMultiImage(RGB, QT);
    CuImg_MakeMultiImage(BGR, QT);
    CuImg_MakeMultiImage(RGBA, QT);
    CuImg_MakeMultiImage(RGBA16, QT);
#endif

#ifdef CU_IMG_HAS_OPENCV
    CuImg_MakeImage(Gray, OpenCV);
    CuImg_MakeImage(Gray16, OpenCV);
    CuImg_MakeImage(RGBA, OpenCV);
    CuImg_MakeImage(RGB, OpenCV);
    CuImg_MakeImage(RGB16, OpenCV);
    CuImg_MakeImage(RGB32f, OpenCV);
    CuImg_MakeImage(BGR, OpenCV);
    CuImg_MakeImage(Gray, OpenCVSub);
    CuImg_MakeImage(Gray16, OpenCVSub);
    CuImg_MakeImage(RGBA, OpenCVSub);
    CuImg_MakeImage(RGB, OpenCVSub);
    CuImg_MakeImage(BGR, OpenCVSub);
    CuImg_MakeMultiImage(Gray, OpenCV);
    CuImg_MakeMultiImage(Gray16, OpenCV);
    CuImg_MakeMultiImage(RGBA, OpenCV);
    CuImg_MakeMultiImage(RGB, OpenCV);
    CuImg_MakeMultiImage(BGR, OpenCV);
#endif

#ifdef CU_IMG_HAS_WXWIDGETS
    CuImg_MakeDiscreteImage(RGBA, wxWidgets);
#endif

#ifdef CU_IMG_HAS_GRAPHICSMAGICK
#ifdef CU_IMG_GM_USE_DEPTH_8
    CuImg_MakeDiscreteImage(RGBOpacity, GraphicsMagick);
    CuImg_MakeDiscreteImage(RGBOpacity, GraphicsMagickSub);
    CuImg_MakeMultiImage(RGBOpacity, GraphicsMagick);
#endif
#ifdef CU_IMG_GM_USE_DEPTH_16
    CuImg_MakeDiscreteImage(RGBOpacity16, GraphicsMagick);
    CuImg_MakeDiscreteImage(RGBOpacity16, GraphicsMagickSub);
    CuImg_MakeMultiImage(RGBOpacity16, GraphicsMagick);
#endif
#endif

#ifdef CU_IMG_HAS_LIBRAW
    CuImg_MakeImage(RGB, LibRaw);
    CuImg_MakeImage(RGB16, LibRaw);
#endif

#ifdef CU_IMG_HAS_ADOBE_DNG
    CuImg_MakeImage(Gray, AdobeDng);
    CuImg_MakeImage(Gray16, AdobeDng);
    CuImg_MakeImage(RGB, AdobeDng);
    CuImg_MakeImage(RGB16, AdobeDng);
    CuImg_MakeImage(RGB32f, AdobeDng);
    CuImg_MakeImage(RGBA, AdobeDng);
    CuImg_MakeImage(RGBA16, AdobeDng);
#endif

#ifdef CU_IMG_HAS_FFMPEG
    CuImg_MakeImage(RGB, FFmpeg);
    CuImg_MakeImage(RGBA, FFmpeg);
    CuImg_MakeImage(BGR, FFmpeg);
    CuImg_MakeImage(RGB, FFmpegSub);
    CuImg_MakeImage(RGBA, FFmpegSub);
    CuImg_MakeImage(BGR, FFmpegSub);
    CuImg_MakeMultiImage(RGB, FFmpeg);
    CuImg_MakeMultiImage(RGBA, FFmpeg);
    CuImg_MakeMultiImage(BGR, FFmpeg);
#endif

#pragma endregion TypedefImage
};
