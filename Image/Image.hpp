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
#include "BackendTraits.hpp"
#include "Exception.hpp"
#include "ImageView.hpp"

#include <type_traits>
#include <utility>

namespace CuImg
{
    namespace Detail
    {
        template <typename>
        inline constexpr bool AlwaysFalseV = false;

        template <typename SrcCtx, typename DestCtx, typename... Opt>
        void FacadeResize(const SrcCtx &src, DestCtx &dest, const size_t w, const size_t h, Opt &&...opt)
        {
            if constexpr (Resizeable<SrcCtx>)
                src.Resize(dest, w, h, std::forward<Opt>(opt)...);
            else if constexpr (requires { dest.ResizeInplace(src, w, h, std::forward<Opt>(opt)...); })
                dest.ResizeInplace(src, w, h, std::forward<Opt>(opt)...);
            else
                static_assert(AlwaysFalseV<SrcCtx>, "Resize not supported for this backend pair");
        }

        template <typename SrcCtx, typename DestCtx, typename... Opt>
        void FacadeCrop(const SrcCtx &src, DestCtx &dest, const size_t x, const size_t y, const size_t w, const size_t h,
                        Opt &&...opt)
        {
            if constexpr (Croppable<SrcCtx>)
                src.Crop(dest, x, y, w, h, std::forward<Opt>(opt)...);
            else if constexpr (requires { dest.CropInplace(src, x, y, w, h, std::forward<Opt>(opt)...); })
                dest.CropInplace(src, x, y, w, h, std::forward<Opt>(opt)...);
            else
                static_assert(AlwaysFalseV<SrcCtx>, "Crop not supported for this backend pair");
        }

        template <typename SrcCtx, typename DestCtx, typename... Opt>
        void FacadeFlip(const SrcCtx &src, DestCtx &dest, const FlipAxis axis, Opt &&...opt)
        {
            if constexpr (Flippable<SrcCtx>)
                src.Flip(dest, axis, std::forward<Opt>(opt)...);
            else if constexpr (requires { dest.FlipInplace(src, axis, std::forward<Opt>(opt)...); })
                dest.FlipInplace(src, axis, std::forward<Opt>(opt)...);
            else
                static_assert(AlwaysFalseV<SrcCtx>, "Flip not supported for this backend pair");
        }

        template <typename SrcCtx, typename DestCtx, typename... Opt>
        void FacadeRotate90(const SrcCtx &src, DestCtx &dest, const Rotate90Dir dir, Opt &&...opt)
        {
            if constexpr (Rotate90able<SrcCtx>)
                src.Rotate90(dest, dir, std::forward<Opt>(opt)...);
            else if constexpr (requires { dest.Rotate90Inplace(src, dir, std::forward<Opt>(opt)...); })
                dest.Rotate90Inplace(src, dir, std::forward<Opt>(opt)...);
            else
                static_assert(AlwaysFalseV<SrcCtx>, "Rotate90 not supported for this backend pair");
        }

        template <typename SrcCtx, typename DestCtx, typename... Opt>
        void FacadeGaussianBlur(const SrcCtx &src, DestCtx &dest, Opt &&...opt)
        {
            if constexpr (GaussianBlurrable<SrcCtx>)
                src.GaussianBlur(dest, std::forward<Opt>(opt)...);
            else if constexpr (requires { dest.GaussianBlurInplace(src, std::forward<Opt>(opt)...); })
                dest.GaussianBlurInplace(src, std::forward<Opt>(opt)...);
            else
                static_assert(AlwaysFalseV<SrcCtx>, "GaussianBlur not supported for this backend pair");
        }
    }
    /**
     * @brief 离散像素图像门面（上下文未必提供连续 @c Data()）。
     * @tparam T 像素类型
     * @tparam ImageBackend 后端枚举
     */
    template <typename T = CuRGBA, Backend ImageBackend = Backend::None>
    class DiscreteImage
    {
    public:
        using ContextType = typename DiscreteImageContextType<T, ImageBackend>::Type; /**< 后端上下文类型 */
        using PixelType = T; /**< 像素类型 */

    protected:
        ContextType ctx{}; /**< 底层离散图上下文 */

    public:
        DiscreteImage() = default;

        /**
         * @brief 按 concept 建图（转发上下文 @c Create(w,h) ）。
         * @param[in] width 宽度
         * @param[in] height 高度
         */
        void Create(const size_t width, const size_t height)
            requires Createable<ContextType>
        {
            ctx.Create(width, height);
        }

        /** @brief 宽度（像素）。 @return 见 @brief 。 */
        [[nodiscard]] size_t Width() const { return ctx.Width(); }
        /** @brief 高度（像素）。 @return 见 @brief 。 */
        [[nodiscard]] size_t Height() const { return ctx.Height(); }
        /** @brief 像素个数。 @return 见 @brief 。 */
        [[nodiscard]] size_t Count() const { return ctx.Count(); }
        /** @brief 是否为空。 @return 见 @brief 。 */
        [[nodiscard]] bool Empty() const { return ctx.Empty(); }

        /** @brief 只读上下文（后端 API、@c Create 等）。 @return 见 @brief 。 */
        [[nodiscard]] const ContextType &GetContext() const { return ctx; }
        /** @brief 可写上下文。 @return 见 @brief 。 */
        [[nodiscard]] ContextType &GetContext() { return ctx; }

        /** @brief 后端原生对象（只读）。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) Raw() const { return ctx.Raw(); }
        /** @brief 后端原生对象（可写）。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) Raw() { return ctx.Raw(); }

        /** @brief 加载侧信息。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) GetInfo() const { return ctx.GetInfo(); }
        /** @brief 加载侧信息。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) GetInfo() { return ctx.GetInfo(); }
        /** @brief 保存参数。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) GetParam() const { return ctx.GetParam(); }
        /** @brief 保存参数。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) GetParam() { return ctx.GetParam(); }

        /** @brief 逐像素遍历起始（转发上下文）。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) begin() { return ctx.begin(); }
        /** @brief 只读逐像素遍历起始。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) begin() const { return ctx.begin(); }
        /** @brief 逐像素遍历结束。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) end() { return ctx.end(); }
        /** @brief 只读逐像素遍历结束。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) end() const { return ctx.end(); }

        /**
         * @brief 读取像素。
         * @param[in] row 行
         * @param[in] col 列
         * @return 像素值或代理（由后端上下文决定）
         */
        [[nodiscard]] decltype(auto) At(const size_t row, const size_t col) const
        {
            return ctx.At(row, col);
        }

        /**
         * @brief 写入像素。
         * @param[in] row 行
         * @param[in] col 列
         * @param[in] pix 像素值
         * @return 本对象引用
         */
        decltype(auto) Set(const size_t row, const size_t col, const T &pix)
        {
            ctx.Set(row, col, pix);
            return *this;
        }

        /** @brief 离散像素非拥有视图（上下文须提供 @c View() ）。 */
        [[nodiscard]] decltype(auto) View()
            requires requires(ContextType &c) { c.View(); }
        {
            return ctx.View();
        }
        /** @brief 只读离散像素非拥有视图（如 @c ConstGraphicsMagickImageView / @c ConstWxImageView ）。 */
        [[nodiscard]] decltype(auto) View() const
            requires requires(const ContextType &c) { c.View(); }
        {
            return ctx.View();
        }
        /** @brief 只读离散像素非拥有视图（同 @c View() const ）。 */
        [[nodiscard]] decltype(auto) ConstView() const
            requires requires(const ContextType &c) { c.View(); }
        {
            return ctx.View();
        }

        /**
         * @brief 以本图为源缩放到 @p w×@p h ，返回新图（不修改本图）。
         * @param[in] w 目标宽度
         * @param[in] h 目标高度
         * @return 缩放后的新离散图
         */
        [[nodiscard]] DiscreteImage Resize(const size_t w, const size_t h) const
            requires Resizeable<ContextType>
        {
            DiscreteImage out{};
            out.GetContext() = ctx.Resize(w, h);
            return out;
        }
        /**
         * @brief 以本图为源缩放并带后端选项，返回新图（不修改本图）。
         * @tparam Opt 后端 Resize 选项类型
         * @param[in] w 目标宽度
         * @param[in] h 目标高度
         * @param[in] opt 后端选项
         * @return 缩放后的新离散图
         */
        template <typename Opt>
        [[nodiscard]] DiscreteImage Resize(const size_t w, const size_t h, const Opt &opt) const
            requires Resizeable<ContextType>
        {
            DiscreteImage out{};
            out.GetContext() = ctx.Resize(w, h, opt);
            return out;
        }
        /**
         * @brief 原地缩放本图。
         * @param[in] w 目标宽度
         * @param[in] h 目标高度
         */
        void ResizeInplace(const size_t w, const size_t h)
            requires Resizeable<ContextType>
        {
            ctx.ResizeInplace(w, h);
        }
        /**
         * @brief 原地缩放本图（带选项）。
         * @tparam Opt 后端 Resize 选项类型
         * @param[in] w 目标宽度
         * @param[in] h 目标高度
         * @param[in] opt 后端选项
         */
        template <typename Opt>
        void ResizeInplace(const size_t w, const size_t h, const Opt &opt)
            requires Resizeable<ContextType>
        {
            ctx.ResizeInplace(w, h, opt);
        }
        /**
         * @brief 以本图为源，将缩放结果写入 @p dest （不修改本图）。
         * @tparam DestB 目标后端
         * @tparam Opt 可选后端选项
         * @param[out] dest 可写目标图
         * @param[in] w 目标宽度
         * @param[in] h 目标高度
         * @param[in] opt 后端选项（可选）
         */
        template <Backend DestB, typename... Opt>
        void Resize(DiscreteImage<T, DestB> &dest, const size_t w, const size_t h, Opt &&...opt) const
            requires CreateableImage<DiscreteImage<T, DestB>> &&
                     ((Resizeable<ContextType> &&
                       requires(const ContextType &s, typename DiscreteImage<T, DestB>::ContextType &d) {
                           s.Resize(d, w, h, std::forward<Opt>(opt)...);
                       }) ||
                      requires(typename DiscreteImage<T, DestB>::ContextType &d, const ContextType &s) {
                          d.ResizeInplace(s, w, h, std::forward<Opt>(opt)...);
                      })
        {
            Detail::FacadeResize(ctx, dest.GetContext(), w, h, std::forward<Opt>(opt)...);
        }

        /**
         * @brief 以本图为源裁剪 ROI，返回新图（不修改本图）。
         * @param[in] x 左上角列
         * @param[in] y 左上角行
         * @param[in] w 宽度
         * @param[in] h 高度
         * @return 裁剪后的新离散图
         */
        [[nodiscard]] DiscreteImage Crop(const size_t x, const size_t y, const size_t w, const size_t h) const
            requires Croppable<ContextType>
        {
            DiscreteImage out{};
            out.GetContext() = ctx.Crop(x, y, w, h);
            return out;
        }
        /**
         * @brief 以本图为源裁剪 ROI（带选项），返回新图。
         * @tparam Opt 后端 Crop 选项类型
         * @param[in] x 左上角列
         * @param[in] y 左上角行
         * @param[in] w 宽度
         * @param[in] h 高度
         * @param[in] opt 后端选项
         * @return 裁剪后的新离散图
         */
        template <typename Opt>
        [[nodiscard]] DiscreteImage Crop(const size_t x, const size_t y, const size_t w, const size_t h, const Opt &opt) const
            requires Croppable<ContextType>
        {
            DiscreteImage out{};
            out.GetContext() = ctx.Crop(x, y, w, h, opt);
            return out;
        }
        /**
         * @brief 原地裁剪本图。
         * @param[in] x 左上角列
         * @param[in] y 左上角行
         * @param[in] w 宽度
         * @param[in] h 高度
         */
        void CropInplace(const size_t x, const size_t y, const size_t w, const size_t h)
            requires Croppable<ContextType>
        {
            ctx.CropInplace(x, y, w, h);
        }
        /**
         * @brief 以本图为源，将裁剪结果写入 @p dest （不修改本图）。
         * @tparam DestB 目标后端
         * @tparam Opt 可选后端选项
         * @param[out] dest 可写目标图
         * @param[in] x 左上角列
         * @param[in] y 左上角行
         * @param[in] w 宽度
         * @param[in] h 高度
         * @param[in] opt 后端选项（可选）
         */
        template <Backend DestB, typename... Opt>
        void Crop(DiscreteImage<T, DestB> &dest, const size_t x, const size_t y, const size_t w, const size_t h,
                  Opt &&...opt) const
            requires CreateableImage<DiscreteImage<T, DestB>> &&
                     ((Croppable<ContextType> &&
                       requires(const ContextType &s, typename DiscreteImage<T, DestB>::ContextType &d) {
                           s.Crop(d, x, y, w, h, std::forward<Opt>(opt)...);
                       }) ||
                      requires(typename DiscreteImage<T, DestB>::ContextType &d, const ContextType &s) {
                          d.CropInplace(s, x, y, w, h, std::forward<Opt>(opt)...);
                      })
        {
            Detail::FacadeCrop(ctx, dest.GetContext(), x, y, w, h, std::forward<Opt>(opt)...);
        }

        /**
         * @brief 以本图为源翻转，返回新图（不修改本图）。
         * @param[in] axis 翻转轴向
         * @return 翻转后的新离散图
         */
        [[nodiscard]] DiscreteImage Flip(const FlipAxis axis) const
            requires Flippable<ContextType>
        {
            DiscreteImage out{};
            out.GetContext() = ctx.Flip(axis);
            return out;
        }
        /**
         * @brief 原地翻转本图。
         * @param[in] axis 翻转轴向
         */
        void FlipInplace(const FlipAxis axis)
            requires Flippable<ContextType>
        {
            ctx.FlipInplace(axis);
        }
        /**
         * @brief 以本图为源，将翻转结果写入 @p dest （不修改本图）。
         * @tparam DestB 目标后端
         * @tparam Opt 可选后端选项
         * @param[out] dest 可写目标图
         * @param[in] axis 翻转轴向
         * @param[in] opt 后端选项（可选）
         */
        template <Backend DestB, typename... Opt>
        void Flip(DiscreteImage<T, DestB> &dest, const FlipAxis axis, Opt &&...opt) const
            requires CreateableImage<DiscreteImage<T, DestB>> &&
                     ((Flippable<ContextType> &&
                       requires(const ContextType &s, typename DiscreteImage<T, DestB>::ContextType &d) {
                           s.Flip(d, axis, std::forward<Opt>(opt)...);
                       }) ||
                      requires(typename DiscreteImage<T, DestB>::ContextType &d, const ContextType &s) {
                          d.FlipInplace(s, axis, std::forward<Opt>(opt)...);
                      })
        {
            Detail::FacadeFlip(ctx, dest.GetContext(), axis, std::forward<Opt>(opt)...);
        }

        /**
         * @brief 以本图为源旋转 90° 倍数，返回新图（不修改本图）。
         * @param[in] dir 旋转方向
         * @return 旋转后的新离散图
         */
        [[nodiscard]] DiscreteImage Rotate90(const Rotate90Dir dir) const
            requires Rotate90able<ContextType>
        {
            DiscreteImage out{};
            out.GetContext() = ctx.Rotate90(dir);
            return out;
        }
        /**
         * @brief 原地旋转本图（90° 倍数）。
         * @param[in] dir 旋转方向
         */
        void Rotate90Inplace(const Rotate90Dir dir)
            requires Rotate90able<ContextType>
        {
            ctx.Rotate90Inplace(dir);
        }
        /**
         * @brief 以本图为源，将旋转结果写入 @p dest （不修改本图）。
         * @tparam DestB 目标后端
         * @tparam Opt 可选后端选项
         * @param[out] dest 可写目标图
         * @param[in] dir 旋转方向
         * @param[in] opt 后端选项（可选）
         */
        template <Backend DestB, typename... Opt>
        void Rotate90(DiscreteImage<T, DestB> &dest, const Rotate90Dir dir, Opt &&...opt) const
            requires CreateableImage<DiscreteImage<T, DestB>> &&
                     ((Rotate90able<ContextType> &&
                       requires(const ContextType &s, typename DiscreteImage<T, DestB>::ContextType &d) {
                           s.Rotate90(d, dir, std::forward<Opt>(opt)...);
                       }) ||
                      requires(typename DiscreteImage<T, DestB>::ContextType &d, const ContextType &s) {
                          d.Rotate90Inplace(s, dir, std::forward<Opt>(opt)...);
                      })
        {
            Detail::FacadeRotate90(ctx, dest.GetContext(), dir, std::forward<Opt>(opt)...);
        }

        /**
         * @brief 以本图为源做高斯模糊，返回新图（不修改本图）。
         * @return 模糊后的新离散图
         */
        [[nodiscard]] DiscreteImage GaussianBlur() const
            requires GaussianBlurrable<ContextType>
        {
            DiscreteImage out{};
            out.GetContext() = ctx.GaussianBlur();
            return out;
        }
        /**
         * @brief 以本图为源做高斯模糊（带选项），返回新图。
         * @tparam Opt 后端模糊选项类型
         * @param[in] opt 后端选项
         * @return 模糊后的新离散图
         */
        template <typename Opt>
        [[nodiscard]] DiscreteImage GaussianBlur(const Opt &opt) const
            requires GaussianBlurrable<ContextType>
        {
            DiscreteImage out{};
            out.GetContext() = ctx.GaussianBlur(opt);
            return out;
        }
        /**
         * @brief 原地对本图做高斯模糊。
         */
        void GaussianBlurInplace()
            requires GaussianBlurrable<ContextType>
        {
            ctx.GaussianBlurInplace();
        }
        /**
         * @brief 原地对本图做高斯模糊（带选项）。
         * @tparam Opt 后端模糊选项类型
         * @param[in] opt 后端选项
         */
        template <typename Opt>
        void GaussianBlurInplace(const Opt &opt)
            requires GaussianBlurrable<ContextType>
        {
            ctx.GaussianBlurInplace(opt);
        }
        /**
         * @brief 以本图为源，将模糊结果写入 @p dest （不修改本图）。
         * @tparam DestB 目标后端
         * @tparam Opt 可选后端选项
         * @param[out] dest 可写目标图
         * @param[in] opt 后端选项（可选）
         */
        template <Backend DestB, typename... Opt>
        void GaussianBlur(DiscreteImage<T, DestB> &dest, Opt &&...opt) const
            requires CreateableImage<DiscreteImage<T, DestB>> &&
                     ((GaussianBlurrable<ContextType> &&
                       requires(const ContextType &s, typename DiscreteImage<T, DestB>::ContextType &d) {
                           s.GaussianBlur(d, std::forward<Opt>(opt)...);
                       }) ||
                      requires(typename DiscreteImage<T, DestB>::ContextType &d, const ContextType &s) {
                          d.GaussianBlurInplace(s, std::forward<Opt>(opt)...);
                      })
        {
            Detail::FacadeGaussianBlur(ctx, dest.GetContext(), std::forward<Opt>(opt)...);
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
        using ContextType = typename ImageContextType<T, ImageBackend>::Type; /**< 后端上下文类型 */
        using PixelType = T; /**< 像素类型 */

    protected:
        ContextType ctx{}; /**< 底层连续图上下文 */

    public:
        Image() = default;

        /**
         * @brief 按 concept 建图（转发上下文 @c Create(w,h) ）。
         * @param[in] width 宽度
         * @param[in] height 高度
         */
        void Create(const size_t width, const size_t height)
            requires Createable<ContextType>
        {
            ctx.Create(width, height);
        }

        /**
         * @brief 绑定外部缓冲（转发 @c ICreateReferenceable ）。
         * @param[in] data 像素区
         * @param[in] width 宽度
         * @param[in] height 高度
         * @param[in] linesize 行跨度
         */
        void Create(std::uint8_t *data, const size_t width, const size_t height, const size_t linesize)
            requires CreateReferenceable<ContextType>
        {
            ctx.Create(data, width, height, linesize);
        }

        /** @brief 非拥有连续视图。 @return @c ImageView */
        [[nodiscard]] ImageView<T> View() { return ImageView<T>(*this); }
        /** @brief 只读连续视图。 @return @c ConstImageView */
        [[nodiscard]] ConstImageView<T> View() const { return ConstImageView<T>(*this); }
        /** @brief 只读连续视图。 @return @c ConstImageView */
        [[nodiscard]] ConstImageView<T> ConstView() const { return ConstImageView<T>(*this); }

        /** @brief 可写像素区字节指针。 @return 见 @brief 。 */
        [[nodiscard]] std::uint8_t *DataBytes() { return ctx.DataBytes(); }
        /** @brief 只读像素区字节指针。 @return 见 @brief 。 */
        [[nodiscard]] const std::uint8_t *DataBytes() const { return ctx.DataBytes(); }

        /** @brief 像素缓冲；默认 @c T* ，可 @c Data&lt;uint8_t&gt;() 等。 @return 见 @brief 。 */
        template <typename U = T>
        [[nodiscard]] U *Data() { return ctx.template Data<U>(); }
        /** @brief 只读像素缓冲。 @return 见 @brief 。 */
        template <typename U = T>
        [[nodiscard]] const U *Data() const { return ctx.template Data<U>(); }

        /** @brief 第 @p i 行；默认 @c T* 。 @param[in] i 行索引 @return 行首指针 */
        template <typename U = T>
        [[nodiscard]] U *Line(const size_t i) { return ctx.template Line<U>(i); }
        /** @brief 只读第 @p i 行。 @param[in] i 行索引 @return 行首指针 */
        template <typename U = T>
        [[nodiscard]] const U *Line(const size_t i) const { return ctx.template Line<U>(i); }
        /** @brief 宽度（像素）。 @return 见 @brief 。 */
        [[nodiscard]] size_t Width() const { return ctx.Width(); }
        /** @brief 高度（像素）。 @return 见 @brief 。 */
        [[nodiscard]] size_t Height() const { return ctx.Height(); }
        /** @brief 像素区总字节数。 @return 见 @brief 。 */
        [[nodiscard]] size_t Size() const { return ctx.Size(); }
        /** @brief 像素个数。 @return 见 @brief 。 */
        [[nodiscard]] size_t Count() const { return ctx.Count(); }
        /** @brief 行字节跨度。 @return 见 @brief 。 */
        [[nodiscard]] size_t Linesize() const { return ctx.Linesize(); }
        /** @brief 是否无有效数据。 @return 见 @brief 。 */
        [[nodiscard]] bool Empty() const { return ctx.Empty(); }

        /** @brief 只读上下文。 @return 见 @brief 。 */
        [[nodiscard]] const ContextType &GetContext() const { return ctx; }
        /** @brief 可写上下文。 @return 见 @brief 。 */
        [[nodiscard]] ContextType &GetContext() { return ctx; }

        /** @brief 后端原生对象。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) Raw() const { return ctx.Raw(); }
        /** @brief 后端原生对象。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) Raw() { return ctx.Raw(); }

        /** @brief 加载侧信息。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) GetInfo() const { return ctx.GetInfo(); }
        /** @brief 加载侧信息。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) GetInfo() { return ctx.GetInfo(); }
        /** @brief 保存参数。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) GetParam() const { return ctx.GetParam(); }
        /** @brief 保存参数。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) GetParam() { return ctx.GetParam(); }

        /** @brief 连续缓冲遍历起始。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) begin() { return ctx.begin(); }
        /** @brief 只读连续缓冲遍历起始。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) begin() const { return ctx.begin(); }
        /** @brief 连续缓冲遍历结束。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) end() { return ctx.end(); }
        /** @brief 只读连续缓冲遍历结束。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) end() const { return ctx.end(); }

        /**
         * @brief 按行列读取像素。
         * @param[in] row 行
         * @param[in] col 列
         * @return 解码后的像素或引用（由上下文决定）
         */
        [[nodiscard]] decltype(auto) At(const size_t row, const size_t col) const
        {
            return ctx.At(row, col);
        }

        /**
         * @brief 按行列写入像素。
         * @param[in] row 行
         * @param[in] col 列
         * @param[in] pix 像素
         * @return 本对象引用
         */
        decltype(auto) Set(const size_t row, const size_t col, const T &pix)
        {
            ctx.Set(row, col, pix);
            return *this;
        }

        /**
         * @brief 以本图为源缩放到 @p w×@p h ，返回新图（不修改本图）。
         * @param[in] w 目标宽度
         * @param[in] h 目标高度
         * @return 缩放后的新图
         */
        [[nodiscard]] Image Resize(const size_t w, const size_t h) const
            requires Resizeable<ContextType>
        {
            Image out{};
            out.GetContext() = ctx.Resize(w, h);
            return out;
        }
        /**
         * @brief 以本图为源缩放（带选项），返回新图（不修改本图）。
         * @tparam Opt 后端 Resize 选项类型
         * @param[in] w 目标宽度
         * @param[in] h 目标高度
         * @param[in] opt 后端选项
         * @return 缩放后的新图
         */
        template <typename Opt>
        [[nodiscard]] Image Resize(const size_t w, const size_t h, const Opt &opt) const
            requires Resizeable<ContextType>
        {
            Image out{};
            out.GetContext() = ctx.Resize(w, h, opt);
            return out;
        }
        /**
         * @brief 原地缩放本图。
         * @param[in] w 目标宽度
         * @param[in] h 目标高度
         */
        void ResizeInplace(const size_t w, const size_t h)
            requires Resizeable<ContextType>
        {
            ctx.ResizeInplace(w, h);
        }
        /**
         * @brief 原地缩放本图（带选项）。
         * @tparam Opt 后端 Resize 选项类型
         * @param[in] w 目标宽度
         * @param[in] h 目标高度
         * @param[in] opt 后端选项
         */
        template <typename Opt>
        void ResizeInplace(const size_t w, const size_t h, const Opt &opt)
            requires Resizeable<ContextType>
        {
            ctx.ResizeInplace(w, h, opt);
        }
        /**
         * @brief 以 @p src 为源缩放并写入本图（修改本图）。
         * @tparam SrcB 源后端
         * @tparam Opt 可选后端选项
         * @param[in] src 源图（连续缓冲）
         * @param[in] w 目标宽度
         * @param[in] h 目标高度
         * @param[in] opt 后端选项（可选）
         */
        template <Backend SrcB, typename... Opt>
        void ResizeInplace(const Image<T, SrcB> &src, const size_t w, const size_t h, Opt &&...opt)
            requires requires(ContextType &d, const typename Image<T, SrcB>::ContextType &s) {
                d.ResizeInplace(s, w, h, std::forward<Opt>(opt)...);
            }
        {
            ctx.ResizeInplace(src.GetContext(), w, h, std::forward<Opt>(opt)...);
        }
        /**
         * @brief 以本图为源写入 @p dest （不修改本图）；异 Backend 且源不可缩放时走 dest 侧 @c ResizeInplace(src) 。
         * @tparam DestB 目标后端
         * @tparam Opt 可选后端选项
         * @param[out] dest 可写目标图
         * @param[in] w 目标宽度
         * @param[in] h 目标高度
         * @param[in] opt 后端选项（可选）
         */
        template <Backend DestB, typename... Opt>
        void Resize(Image<T, DestB> &dest, const size_t w, const size_t h, Opt &&...opt) const
            requires CreateableImage<Image<T, DestB>> &&
                     ((Resizeable<ContextType> &&
                       requires(const ContextType &s, typename Image<T, DestB>::ContextType &d) {
                           s.Resize(d, w, h, std::forward<Opt>(opt)...);
                       }) ||
                      requires(typename Image<T, DestB>::ContextType &d, const ContextType &s) {
                          d.ResizeInplace(s, w, h, std::forward<Opt>(opt)...);
                      })
        {
            Detail::FacadeResize(ctx, dest.GetContext(), w, h, std::forward<Opt>(opt)...);
        }

        /**
         * @brief 以本图为源裁剪 ROI，返回新图（不修改本图）。
         * @param[in] x 左上角列
         * @param[in] y 左上角行
         * @param[in] w 宽度
         * @param[in] h 高度
         * @return 裁剪后的新图
         */
        [[nodiscard]] Image Crop(const size_t x, const size_t y, const size_t w, const size_t h) const
            requires Croppable<ContextType>
        {
            Image out{};
            out.GetContext() = ctx.Crop(x, y, w, h);
            return out;
        }
        /**
         * @brief 以本图为源裁剪 ROI（带选项），返回新图。
         * @tparam Opt 后端 Crop 选项类型
         * @param[in] x 左上角列
         * @param[in] y 左上角行
         * @param[in] w 宽度
         * @param[in] h 高度
         * @param[in] opt 后端选项
         * @return 裁剪后的新图
         */
        template <typename Opt>
        [[nodiscard]] Image Crop(const size_t x, const size_t y, const size_t w, const size_t h, const Opt &opt) const
            requires Croppable<ContextType>
        {
            Image out{};
            out.GetContext() = ctx.Crop(x, y, w, h, opt);
            return out;
        }
        /**
         * @brief 原地裁剪本图。
         * @param[in] x 左上角列
         * @param[in] y 左上角行
         * @param[in] w 宽度
         * @param[in] h 高度
         */
        void CropInplace(const size_t x, const size_t y, const size_t w, const size_t h)
            requires Croppable<ContextType>
        {
            ctx.CropInplace(x, y, w, h);
        }
        /**
         * @brief 以 @p src 为源裁剪并写入本图（修改本图）。
         * @tparam SrcB 源后端
         * @tparam Opt 可选后端选项
         * @param[in] src 源图
         * @param[in] x 左上角列
         * @param[in] y 左上角行
         * @param[in] w 宽度
         * @param[in] h 高度
         * @param[in] opt 后端选项（可选）
         */
        template <Backend SrcB, typename... Opt>
        void CropInplace(const Image<T, SrcB> &src, const size_t x, const size_t y, const size_t w, const size_t h,
                         Opt &&...opt)
            requires requires(ContextType &d, const typename Image<T, SrcB>::ContextType &s) {
                d.CropInplace(s, x, y, w, h, std::forward<Opt>(opt)...);
            }
        {
            ctx.CropInplace(src.GetContext(), x, y, w, h, std::forward<Opt>(opt)...);
        }
        /**
         * @brief 以本图为源，将裁剪结果写入 @p dest （不修改本图）。
         * @tparam DestB 目标后端
         * @tparam Opt 可选后端选项
         * @param[out] dest 可写目标图
         * @param[in] x 左上角列
         * @param[in] y 左上角行
         * @param[in] w 宽度
         * @param[in] h 高度
         * @param[in] opt 后端选项（可选）
         */
        template <Backend DestB, typename... Opt>
        void Crop(Image<T, DestB> &dest, const size_t x, const size_t y, const size_t w, const size_t h, Opt &&...opt) const
            requires CreateableImage<Image<T, DestB>> &&
                     ((Croppable<ContextType> &&
                       requires(const ContextType &s, typename Image<T, DestB>::ContextType &d) {
                           s.Crop(d, x, y, w, h, std::forward<Opt>(opt)...);
                       }) ||
                      requires(typename Image<T, DestB>::ContextType &d, const ContextType &s) {
                          d.CropInplace(s, x, y, w, h, std::forward<Opt>(opt)...);
                      })
        {
            Detail::FacadeCrop(ctx, dest.GetContext(), x, y, w, h, std::forward<Opt>(opt)...);
        }

        /**
         * @brief 以本图为源翻转，返回新图（不修改本图）。
         * @param[in] axis 翻转轴向
         * @return 翻转后的新图
         */
        [[nodiscard]] Image Flip(const FlipAxis axis) const
            requires Flippable<ContextType>
        {
            Image out{};
            out.GetContext() = ctx.Flip(axis);
            return out;
        }
        /**
         * @brief 以本图为源翻转（带选项），返回新图。
         * @tparam Opt 后端 Flip 选项类型
         * @param[in] axis 翻转轴向
         * @param[in] opt 后端选项
         * @return 翻转后的新图
         */
        template <typename Opt>
        [[nodiscard]] Image Flip(const FlipAxis axis, const Opt &opt) const
            requires Flippable<ContextType>
        {
            Image out{};
            out.GetContext() = ctx.Flip(axis, opt);
            return out;
        }
        /**
         * @brief 原地翻转本图。
         * @param[in] axis 翻转轴向
         */
        void FlipInplace(const FlipAxis axis)
            requires Flippable<ContextType>
        {
            ctx.FlipInplace(axis);
        }
        /**
         * @brief 以 @p src 为源翻转并写入本图（修改本图）。
         * @tparam SrcB 源后端
         * @tparam Opt 可选后端选项
         * @param[in] src 源图
         * @param[in] axis 翻转轴向
         * @param[in] opt 后端选项（可选）
         */
        template <Backend SrcB, typename... Opt>
        void FlipInplace(const Image<T, SrcB> &src, const FlipAxis axis, Opt &&...opt)
            requires requires(ContextType &d, const typename Image<T, SrcB>::ContextType &s) {
                d.FlipInplace(s, axis, std::forward<Opt>(opt)...);
            }
        {
            ctx.FlipInplace(src.GetContext(), axis, std::forward<Opt>(opt)...);
        }
        /**
         * @brief 以本图为源，将翻转结果写入 @p dest （不修改本图）。
         * @tparam DestB 目标后端
         * @tparam Opt 可选后端选项
         * @param[out] dest 可写目标图
         * @param[in] axis 翻转轴向
         * @param[in] opt 后端选项（可选）
         */
        template <Backend DestB, typename... Opt>
        void Flip(Image<T, DestB> &dest, const FlipAxis axis, Opt &&...opt) const
            requires CreateableImage<Image<T, DestB>> &&
                     ((Flippable<ContextType> &&
                       requires(const ContextType &s, typename Image<T, DestB>::ContextType &d) {
                           s.Flip(d, axis, std::forward<Opt>(opt)...);
                       }) ||
                      requires(typename Image<T, DestB>::ContextType &d, const ContextType &s) {
                          d.FlipInplace(s, axis, std::forward<Opt>(opt)...);
                      })
        {
            Detail::FacadeFlip(ctx, dest.GetContext(), axis, std::forward<Opt>(opt)...);
        }

        /**
         * @brief 以本图为源旋转 90° 倍数，返回新图（不修改本图）。
         * @param[in] dir 旋转方向
         * @return 旋转后的新图
         */
        [[nodiscard]] Image Rotate90(const Rotate90Dir dir) const
            requires Rotate90able<ContextType>
        {
            Image out{};
            out.GetContext() = ctx.Rotate90(dir);
            return out;
        }
        /**
         * @brief 以本图为源旋转（带选项），返回新图。
         * @tparam Opt 后端 Rotate90 选项类型
         * @param[in] dir 旋转方向
         * @param[in] opt 后端选项
         * @return 旋转后的新图
         */
        template <typename Opt>
        [[nodiscard]] Image Rotate90(const Rotate90Dir dir, const Opt &opt) const
            requires Rotate90able<ContextType>
        {
            Image out{};
            out.GetContext() = ctx.Rotate90(dir, opt);
            return out;
        }
        /**
         * @brief 原地旋转本图（90° 倍数）。
         * @param[in] dir 旋转方向
         */
        void Rotate90Inplace(const Rotate90Dir dir)
            requires Rotate90able<ContextType>
        {
            ctx.Rotate90Inplace(dir);
        }
        /**
         * @brief 以 @p src 为源旋转并写入本图（修改本图）。
         * @tparam SrcB 源后端
         * @tparam Opt 可选后端选项
         * @param[in] src 源图
         * @param[in] dir 旋转方向
         * @param[in] opt 后端选项（可选）
         */
        template <Backend SrcB, typename... Opt>
        void Rotate90Inplace(const Image<T, SrcB> &src, const Rotate90Dir dir, Opt &&...opt)
            requires requires(ContextType &d, const typename Image<T, SrcB>::ContextType &s) {
                d.Rotate90Inplace(s, dir, std::forward<Opt>(opt)...);
            }
        {
            ctx.Rotate90Inplace(src.GetContext(), dir, std::forward<Opt>(opt)...);
        }
        /**
         * @brief 以本图为源，将旋转结果写入 @p dest （不修改本图）。
         * @tparam DestB 目标后端
         * @tparam Opt 可选后端选项
         * @param[out] dest 可写目标图
         * @param[in] dir 旋转方向
         * @param[in] opt 后端选项（可选）
         */
        template <Backend DestB, typename... Opt>
        void Rotate90(Image<T, DestB> &dest, const Rotate90Dir dir, Opt &&...opt) const
            requires CreateableImage<Image<T, DestB>> &&
                     ((Rotate90able<ContextType> &&
                       requires(const ContextType &s, typename Image<T, DestB>::ContextType &d) {
                           s.Rotate90(d, dir, std::forward<Opt>(opt)...);
                       }) ||
                      requires(typename Image<T, DestB>::ContextType &d, const ContextType &s) {
                          d.Rotate90Inplace(s, dir, std::forward<Opt>(opt)...);
                      })
        {
            Detail::FacadeRotate90(ctx, dest.GetContext(), dir, std::forward<Opt>(opt)...);
        }

        /**
         * @brief 以本图为源做高斯模糊，返回新图（不修改本图）。
         * @return 模糊后的新图
         */
        [[nodiscard]] Image GaussianBlur() const
            requires GaussianBlurrable<ContextType>
        {
            Image out{};
            out.GetContext() = ctx.GaussianBlur();
            return out;
        }
        /**
         * @brief 以本图为源做高斯模糊（带选项），返回新图。
         * @tparam Opt 后端模糊选项类型
         * @param[in] opt 后端选项
         * @return 模糊后的新图
         */
        template <typename Opt>
        [[nodiscard]] Image GaussianBlur(const Opt &opt) const
            requires GaussianBlurrable<ContextType>
        {
            Image out{};
            out.GetContext() = ctx.GaussianBlur(opt);
            return out;
        }
        /**
         * @brief 原地对本图做高斯模糊。
         */
        void GaussianBlurInplace()
            requires GaussianBlurrable<ContextType>
        {
            ctx.GaussianBlurInplace();
        }
        /**
         * @brief 原地对本图做高斯模糊（带选项）。
         * @tparam Opt 后端模糊选项类型
         * @param[in] opt 后端选项
         */
        template <typename Opt>
        void GaussianBlurInplace(const Opt &opt)
            requires GaussianBlurrable<ContextType>
        {
            ctx.GaussianBlurInplace(opt);
        }
        /**
         * @brief 以 @p src 为源模糊并写入本图（修改本图）。
         * @tparam SrcB 源后端
         * @tparam Opt 可选后端选项
         * @param[in] src 源图
         * @param[in] opt 后端选项（可选）
         */
        template <Backend SrcB, typename... Opt>
        void GaussianBlurInplace(const Image<T, SrcB> &src, Opt &&...opt)
            requires requires(ContextType &d, const typename Image<T, SrcB>::ContextType &s) {
                d.GaussianBlurInplace(s, std::forward<Opt>(opt)...);
            }
        {
            ctx.GaussianBlurInplace(src.GetContext(), std::forward<Opt>(opt)...);
        }
        /**
         * @brief 以本图为源，将模糊结果写入 @p dest （不修改本图）。
         * @tparam DestB 目标后端
         * @tparam Opt 可选后端选项
         * @param[out] dest 可写目标图
         * @param[in] opt 后端选项（可选）
         */
        template <Backend DestB, typename... Opt>
        void GaussianBlur(Image<T, DestB> &dest, Opt &&...opt) const
            requires CreateableImage<Image<T, DestB>> &&
                     ((GaussianBlurrable<ContextType> &&
                       requires(const ContextType &s, typename Image<T, DestB>::ContextType &d) {
                           s.GaussianBlur(d, std::forward<Opt>(opt)...);
                       }) ||
                      requires(typename Image<T, DestB>::ContextType &d, const ContextType &s) {
                          d.GaussianBlurInplace(s, std::forward<Opt>(opt)...);
                      })
        {
            Detail::FacadeGaussianBlur(ctx, dest.GetContext(), std::forward<Opt>(opt)...);
        }
    };

    /**
     * @brief 多帧图像门面；@c Size() 为帧数，@c At(i) 返回帧视图。
     * @tparam T 像素类型
     * @tparam ImageBackend 后端枚举
     * @note @c At(i) 返回 @c ImageView / @c ConstImageView（或离散等价视图），不延长多帧容器生命周期。
     */
    template <typename T = CuRGBA, Backend ImageBackend = Backend::None>
    class MultiImage
    {
    public:
        using ContextType = typename MultiImageContextType<T, ImageBackend>::Type; /**< 多帧上下文类型 */
        using PixelType = T; /**< 像素类型 */
        using SubImageType = typename ContextType::SubImageType; /**< 单帧子图类型 */

    protected:
        ContextType ctx{}; /**< 底层多帧上下文 */

    public:
        MultiImage() = default;

        /**
         * @brief 按帧数与单帧尺寸建多图（转发 @c Create(n,w,h) ）。
         * @param[in] n 帧数
         * @param[in] width 单帧宽度
         * @param[in] height 单帧高度
         */
        void Create(const size_t n, const size_t width, const size_t height)
            requires MultiCreateable<ContextType>
        {
            ctx.Create(n, width, height);
        }

        /** @brief 可写多帧上下文。 @return 见 @brief 。 */
        [[nodiscard]] ContextType &GetContext() { return ctx; }
        /** @brief 只读多帧上下文。 @return 见 @brief 。 */
        [[nodiscard]] const ContextType &GetContext() const { return ctx; }

        /** @brief 帧数。 @return 见 @brief 。 */
        [[nodiscard]] size_t Size() const { return ctx.Size(); }
        /** @brief 是否无帧。 @return 见 @brief 。 */
        [[nodiscard]] bool Empty() const { return ctx.Empty(); }

        /** @brief 后端原生对象。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) Raw() const { return ctx.Raw(); }
        /** @brief 后端原生对象。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) Raw() { return ctx.Raw(); }

        /** @brief 加载侧信息。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) GetInfo() const { return ctx.GetInfo(); }
        /** @brief 加载侧信息。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) GetInfo() { return ctx.GetInfo(); }
        /** @brief 保存参数。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) GetParam() const { return ctx.GetParam(); }
        /** @brief 保存参数。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) GetParam() { return ctx.GetParam(); }

        /**
         * @brief 取得第 @p index 帧子图。
         * @param[in] index 帧索引（0 起）
         * @return 子图门面或视图（由多帧上下文决定）
         */
        [[nodiscard]] decltype(auto) At(const size_t index) { return ctx.At(index); }
        /**
         * @brief 只读取得子图（连续缓冲为 @c ConstImageView）。
         * @param[in] index 帧索引（0 起）
         * @return 只读子图视图
         */
        [[nodiscard]] decltype(auto) At(const size_t index) const { return ctx.At(index); }

        /** @brief 按帧索引遍历起始。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) begin() { return ctx.begin(); }
        /** @brief 按帧索引遍历结束。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) end() { return ctx.end(); }
    };

#pragma region TypedefImage
    /** Backend::None：自有连续缓冲（无第三方依赖）。 */
    /** @brief 默认后端灰度图。 */
    using ImageGray = Image<CuGray, Backend::None>;
    /** @brief 默认后端 16 位灰度图。 */
    using ImageGray16 = Image<CuGray16, Backend::None>;
    /** @brief 默认后端 RGB 图。 */
    using ImageRGB = Image<CuRGB, Backend::None>;
    /** @brief 默认后端 16 位 RGB 图。 */
    using ImageRGB16 = Image<CuRGB16, Backend::None>;
    /** @brief 默认后端 32 位浮点 RGB 图。 */
    using ImageRGB32f = Image<CuRGB32f, Backend::None>;
    /** @brief 默认后端 RGBA 图。 */
    using ImageRGBA = Image<CuRGBA, Backend::None>;
    /** @brief 默认后端 16 位 RGBA 图。 */
    using ImageRGBA16 = Image<CuRGBA16, Backend::None>;
    /** @brief 默认后端 BGR 图。 */
    using ImageBGR = Image<CuBGR, Backend::None>;
    /** @brief 默认后端 RGB+不透明度图。 */
    using ImageRGBOpacity = Image<CuRGBOpacity, Backend::None>;
    /** @brief 默认后端 16 位 RGB+不透明度图。 */
    using ImageRGBOpacity16 = Image<CuRGBOpacity16, Backend::None>;
/** @def CuImg_MakeImage
 *  @brief 定义类型别名 Image&lt;颜色&gt;_&lt;后端&gt;，即 Image&lt;CuC, Backend::B&gt;。
 */
#define CuImg_MakeImage(C, B) using Image##C##_##B = Image<Cu##C, Backend::B>
/** @def CuImg_MakeDiscreteImage
 *  @brief 定义离散图类型别名 DiscreteImage&lt;颜色&gt;_&lt;后端&gt;。
 */
#define CuImg_MakeDiscreteImage(C, B) using DiscreteImage##C##_##B = DiscreteImage<Cu##C, Backend::B>
/** @def CuImg_MakeMultiImage
 *  @brief 定义多帧图类型别名 MultiImage&lt;颜色&gt;_&lt;后端&gt;。
 */
#define CuImg_MakeMultiImage(C, B) using MultiImage##C##_##B = MultiImage<Cu##C, Backend::B>

    /** @cond CuImgTypedefMacros */
#ifdef CU_IMG_HAS_STB
    CuImg_MakeImage(Gray, STB);
    CuImg_MakeImage(Gray16, STB);
    CuImg_MakeImage(RGBA, STB);
    CuImg_MakeImage(RGBA16, STB);
    CuImg_MakeImage(RGB, STB);
    CuImg_MakeImage(RGB16, STB);
    CuImg_MakeImage(RGB32f, STB);
    CuImg_MakeMultiImage(Gray, STB);
    CuImg_MakeMultiImage(RGB, STB);
    CuImg_MakeMultiImage(RGBA, STB);
#endif

#ifdef CU_IMG_HAS_DIRECTXTEX
    CuImg_MakeImage(RGBA, DirectXTex);
    CuImg_MakeMultiImage(RGBA, DirectXTex);
#endif

#ifdef CU_IMG_HAS_QT
    CuImg_MakeImage(Gray, QT);
    CuImg_MakeImage(Gray16, QT);
    CuImg_MakeImage(RGB, QT);
    CuImg_MakeImage(BGR, QT);
    CuImg_MakeImage(RGBA, QT);
    CuImg_MakeImage(RGBA16, QT);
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
    CuImg_MakeMultiImage(RGBOpacity, GraphicsMagick);
#endif
#ifdef CU_IMG_GM_USE_DEPTH_16
    CuImg_MakeDiscreteImage(RGBOpacity16, GraphicsMagick);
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
    CuImg_MakeImage(Gray, FFmpeg);
    CuImg_MakeImage(Gray16, FFmpeg);
    CuImg_MakeImage(RGB, FFmpeg);
    CuImg_MakeImage(RGB16, FFmpeg);
    CuImg_MakeImage(RGB32f, FFmpeg);
    CuImg_MakeImage(RGBA, FFmpeg);
    CuImg_MakeImage(RGBA16, FFmpeg);
    CuImg_MakeImage(BGR, FFmpeg);
    CuImg_MakeMultiImage(Gray, FFmpeg);
    CuImg_MakeMultiImage(Gray16, FFmpeg);
    CuImg_MakeMultiImage(RGB, FFmpeg);
    CuImg_MakeMultiImage(RGB16, FFmpeg);
    CuImg_MakeMultiImage(RGB32f, FFmpeg);
    CuImg_MakeMultiImage(RGBA, FFmpeg);
    CuImg_MakeMultiImage(RGBA16, FFmpeg);
    CuImg_MakeMultiImage(BGR, FFmpeg);
#endif
    /** @endcond */

#pragma endregion TypedefImage
};
