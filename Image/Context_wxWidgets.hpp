#pragma once

/**
 * @file Context_wxWidgets.hpp
 * @brief wxWidgets @c wxImage 离散 RGBA 上下文。
 * @par 启用宏
 * - @c CU_IMG_HAS_WXWIDGETS
 * @note 默认通过 @c std::call_once 调用 @c wxInitAllImageHandlers ；可用 @c WxImageConfig::DoNotInit / @c WxImageDiscreteContext::InitConfig 跳过。
 */

#ifdef CU_IMG_HAS_WXWIDGETS

#include "IContext.hpp"
#include "Color.hpp"
#include "Exception.hpp"

#include "wx/image.h"

#include "../Assert/Assert.hpp"
#include "../Utility/Utility.hpp"

#include <map>
#include <mutex>
#include <string>
#include <type_traits>
#include <utility>

namespace CuImg
{
    /** @brief wxWidgets @c wxImage::Scale 选项。 */
    struct WxResizeOptions
    {
        int Quality = wxIMAGE_QUALITY_NORMAL; /**< [in] @c wxImage::Scale 质量（ @c wxIMAGE_QUALITY_* ） */
    };

    /** @brief wx Crop 选项（预留）。 */
    struct WxCropOptions
    {
    };

    /** @brief wx Flip 选项（预留）。 */
    struct WxFlipOptions
    {
    };

    /** @brief wx Rotate90 选项（预留）。 */
    struct WxRotate90Options
    {
    };

    /** @brief wxWidgets @c wxImage::Blur 选项（近似高斯）。 */
    struct WxGaussianBlurOptions
    {
        int Radius = 1; /**< [in] 模糊半径（像素） */
    };

    template <bool IsConst>
    /** @brief @c wxImage 非拥有离散 RGBA 视图。 */
    class BasicWxImageView
    {
        using ImageRef = std::conditional_t<IsConst, const wxImage &, wxImage &>;
        using ImagePtr = std::conditional_t<IsConst, const wxImage *, wxImage *>;
        ImagePtr img_ = nullptr;

    public:
        using PixelType = CuRGBA;

        /** @brief 绑定 @c wxImage 。 @param[in] img 源图像 */
        explicit BasicWxImageView(ImageRef img) : img_(std::addressof(img)) {}

        /** @brief 图像宽度（像素）。 @return 见 @brief 。 */
        [[nodiscard]] size_t Width() const { return img_ && img_->Ok() ? static_cast<size_t>(img_->GetWidth()) : 0; }
        /** @brief 图像高度（像素）。 @return 见 @brief 。 */
        [[nodiscard]] size_t Height() const { return img_ && img_->Ok() ? static_cast<size_t>(img_->GetHeight()) : 0; }
        /** @brief 像素总数。 @return 见 @brief 。 */
        [[nodiscard]] size_t Count() const { return Width() * Height(); }
        /** @brief 是否无有效图像数据。 @return 见 @brief 。 */
        [[nodiscard]] bool Empty() const { return !img_ || !img_->Ok(); }

        /** @brief 后端原生对象。 @return 见 @brief 。 */
        [[nodiscard]] ImageRef Raw() const
        {
            CuAssert(img_);
            return *img_;
        }

        /**
         * @brief 读取像素。
         * @param[in] row 行
         * @param[in] col 列
         * @return RGBA 像素
         */
        [[nodiscard]] CuRGBA At(const size_t row, const size_t col) const
        {
            CuAssert(img_);
            CuAssert(row < Height() && col < Width());
            const auto *rgb = img_->GetData() + row * Width() * 3 + col * 3;
            return {rgb[0], rgb[1], rgb[2], img_->GetAlpha()[row * Width() + col]};
        }

        /**
         * @brief 写入像素。
         * @param[in] row 行
         * @param[in] col 列
         * @param[in] pix RGBA 值
         * @return *this
         */
        BasicWxImageView &Set(const size_t row, const size_t col, const CuRGBA &pix)
            requires(!IsConst)
        {
            CuAssert(img_);
            CuAssert(row < Height() && col < Width());
            auto *rgb = img_->GetData() + row * Width() * 3 + col * 3;
            auto *a = img_->GetAlpha() + row * Width() + col;
            rgb[0] = pix.R;
            rgb[1] = pix.G;
            rgb[2] = pix.B;
            a[0] = pix.A;
            return *this;
        }
    };

    using WxImageView = BasicWxImageView<false>;
    using ConstWxImageView = BasicWxImageView<true>;

    /** @brief wxWidgets 图像处理器全局配置（见 @c WxImageDiscreteContext::InitConfig ）。 */
    struct WxImageConfig
    {
        bool DoNotInit = false; /**< [in] 为 true 时不自动 @c wxInitAllImageHandlers */
    };

	namespace Detail::WxImage
	{
        static std::once_flag InitFlag{};

        template <bool C = true>
        struct Ptr
        {
            using Value = const uint8_t *;
        };

        template <>
        struct Ptr<false>
        {
            using Value = uint8_t *;
        };
	}

    /** @brief wxImage 离散 RGBA 上下文。 */
    struct WxImageDiscreteContext : IDiscreteImageContext<WxImageDiscreteContext, CuRGBA>,
                                    ICreateable<WxImageDiscreteContext>,
                                    IResizeable<WxImageDiscreteContext>,
                                    ICroppable<WxImageDiscreteContext>,
                                    IFlippable<WxImageDiscreteContext>,
                                    IRotate90able<WxImageDiscreteContext>,
                                    IGaussianBlurrable<WxImageDiscreteContext>
    {
        /** @brief wx 加载后的图像元数据。 */
        struct LoadInfo
        {
            int Width = 0;                              /**< [out] 宽度 */
            int Height = 0;                             /**< [out] 高度 */
            bool IsOk = false;                          /**< [out] @c wxImage::IsOk */
            bool HasAlpha = false;                      /**< [out] 是否有 Alpha 通道 */
            bool HasMask = false;                       /**< [out] 是否有 mask 色键 */
            int MaskR = 0;                              /**< [out] mask 红 */
            int MaskG = 0;                              /**< [out] mask 绿 */
            int MaskB = 0;                              /**< [out] mask 蓝 */
            int Type = 0;                               /**< [out] @c wxBitmapType */
            std::map<std::string, std::string> Options{}; /**< [out] 加载选项快照 */
        } Info{}; /**< [inout] wx 加载元数据 */

        /** @brief wx 保存参数占位。 */
        struct SaveParam
        {

        } Param{}; /**< [inout] 保存占位 */

        wxImage Img{}; /**< [inout] 拥有型 @c wxImage */

        /** @brief 全局初始化配置（构造时生效）。 */
        inline static WxImageConfig InitConfig{};

        /** @brief 一次性调用 @c wxInitAllImageHandlers（除非 @c InitConfig.DoNotInit ）。 */
        static void Init()
        {
            std::call_once(Detail::WxImage::InitFlag, []() { if (!InitConfig.DoNotInit) wxInitAllImageHandlers(); });
        }

        /** @brief 构造并确保 wx 图像处理器已初始化。 */
        WxImageDiscreteContext()
        {
            Init();
        }

        /** @brief 深拷贝 @c wxImage 。 @param[in] other 源上下文 */
        WxImageDiscreteContext(const WxImageDiscreteContext &other) : Info(other.Info), Param(other.Param)
        {
            Init();
            Img = other.Img.Copy();
        }

        /** @brief 深拷贝赋值。 @param[in] other 源上下文 @return *this */
        WxImageDiscreteContext &operator=(const WxImageDiscreteContext &other)
        {
            if (this != &other)
            {
                Info = other.Info;
                Param = other.Param;
                Img = other.Img.Copy();
            }
            return *this;
        }

        /** @brief 移动构造。 */
        WxImageDiscreteContext(WxImageDiscreteContext &&) noexcept = default;
        /** @brief 移动赋值。 @return *this */
        WxImageDiscreteContext &operator=(WxImageDiscreteContext &&) noexcept = default;

        /** @brief 遍历 @c wxImage RGB+Alpha 的迭代器。 @tparam Const 是否只读 */
        template <bool Const = false>
        class iterator
        {
            constexpr static size_t nop()
            {
                return ~0ULL;
            }

            struct Context
            {
                typename Detail::WxImage::Ptr<Const>::Value Rgb = nullptr;
                typename Detail::WxImage::Ptr<Const>::Value A = nullptr;
                size_t Count = 0;
                size_t Idx = nop();
            } ctx_;

            struct Proxy
            {
                typename Detail::WxImage::Ptr<Const>::Value Rgb = nullptr;
                typename Detail::WxImage::Ptr<Const>::Value a = nullptr;

                Proxy &operator=(const CuRGBA &pix)
                {
                    Rgb[0] = pix.R;
                    Rgb[1] = pix.G;
                    Rgb[2] = pix.B;
                    a[0] = pix.A;
                    return *this;
                }

                operator CuRGBA() const
                {
                    return {
                        Rgb[0],
                        Rgb[1],
                        Rgb[2],
                        a[0]};
                }
            };

        public:
            using iterator_category = std::random_access_iterator_tag; /**< 随机访问 */
            using value_type = CuRGBOpacity16; /**< 逻辑像素类型 */
            using difference_type = std::int64_t; /**< 迭代器差 */
            using pointer = const CuRGBOpacity16 *; /**< 指针类型（未使用） */
            using reference = Proxy; /**< 读写代理 */

            /** @brief 空迭代器。 */
            iterator() {}

            /** @brief 绑定有效 @c wxImage 。 @param[in] img 源图像 */
            iterator(wxImage &img)
            {
                if (img.IsOk())
                {
                    ctx_.Rgb = img.GetData();
                    ctx_.A = img.GetAlpha();
                    ctx_.Count = img.GetWidth() * img.GetHeight();
                    ctx_.Idx = 0;
                }
            }

            /** @brief 前进一个像素。 @return *this */
            iterator &operator++()
            {
                ++ctx_.Idx;
                if (ctx_.Idx >= ctx_.Count)
                    ctx_.Idx = nop();
                return *this;
            }

            /** @brief 相等比较。 @param[in] other 另一迭代器 @return 索引是否相同 */
            bool operator==(iterator other) const { return ctx_.Idx == other.ctx_.Idx; }
            /** @brief 不等比较。 @param[in] other 另一迭代器 @return 是否不同 */
            bool operator!=(iterator other) const { return !(*this == other); }
            // bool operator<(iterator other) const { return idx < other.idx; }

            /** @brief 像素代理。 @return @c Proxy */
            reference operator*() { return Proxy{ctx_.Rgb + ctx_.Idx * 3, ctx_.A + ctx_.Idx}; }
        };

        /**
         * @brief 创建空白 RGBA @c wxImage（含 Alpha）。
         * @param[in] width 宽度
         * @param[in] height 高度
         */
        void Create(const size_t width, const size_t height)
        {
            CuAssert(width <= std::numeric_limits<int>::max() && height <= std::numeric_limits<int>::max());

            Img = {};
            Img.Create(static_cast<int>(width), static_cast<int>(height));
            Img.InitAlpha();
        }

        /** @brief 图像宽度（像素）。 @return 见 @brief 。 */
        [[nodiscard]] size_t Width() const { return Empty() ? 0 : Img.GetWidth(); }
        /** @brief 图像高度（像素）。 @return 见 @brief 。 */
        [[nodiscard]] size_t Height() const { return Empty() ? 0 : Img.GetHeight(); }
        /** @brief 像素总数。 @return 见 @brief 。 */
        [[nodiscard]] size_t Count() const { return Empty() ? 0 : Img.GetWidth() * Img.GetHeight(); }
        /** @brief 是否无有效图像数据。 @return 见 @brief 。 */
        [[nodiscard]] bool Empty() const { return !Img.Ok(); }

        /** @brief 后端原生对象。 @return 见 @brief 。 */
        [[nodiscard]] const wxImage &Raw() const { return Img; }
        /** @brief 后端原生对象。 @return 见 @brief 。 */
        [[nodiscard]] wxImage &Raw() { return Img; }

        /** @brief 加载侧信息。 @return 见 @brief 。 */
        [[nodiscard]] const LoadInfo &GetInfo() const { return Info; }
        /** @brief 加载侧信息。 @return 见 @brief 。 */
        [[nodiscard]] LoadInfo &GetInfo() { return Info; }
        /** @brief 保存参数。 @return 见 @brief 。 */
        [[nodiscard]] const SaveParam &GetParam() const { return Param; }
        /** @brief 保存参数。 @return 见 @brief 。 */
        [[nodiscard]] SaveParam &GetParam() { return Param; }

        /** @brief 逐像素遍历起始。 @return 迭代器 */
        [[nodiscard]] iterator<false> begin() { return {Img}; }
        /** @brief 只读遍历起始。 @return 见 @brief 。 */
        [[nodiscard]] iterator<true> begin() const { return {const_cast<wxImage &>(Img)}; }
        /** @brief 遍历结束。 @return 空迭代器 */
        [[nodiscard]] iterator<false> end() { return {}; }
        /** @brief 只读遍历结束。 @return 见 @brief 。 */
        [[nodiscard]] iterator<true> end() const { return {}; }

        /**
         * @brief 读取像素。
         * @param[in] row 行
         * @param[in] col 列
         * @return RGBA 像素
         */
        [[nodiscard]] CuRGBA At(const size_t row, const size_t col) const
        {
            CuAssert(row < Height() && col < Width());

            const auto *rgb = Img.GetData() + row * Width() * 3 * 1 + col * 3 * 1;
            return {
                rgb[0],
                rgb[1],
                rgb[2],
                Img.GetAlpha()[row * Width() * 1 * 1 + col * 1 * 1]};
        }

        /**
         * @brief 写入像素。
         * @param[in] row 行
         * @param[in] col 列
         * @param[in] pix RGBA
         * @return 本上下文引用
         */
        decltype(auto) Set(const size_t row, const size_t col, const CuRGBA &pix)
        {
            CuAssert(row < Height() && col < Width());

            auto *rgb = Img.GetData() + row * Width() * 3 * 1 + col * 3 * 1;
            auto *a = Img.GetAlpha() + row * Width() * 1 * 1 + col * 1 * 1;
            rgb[0] = pix.R;
            rgb[1] = pix.G;
            rgb[2] = pix.B;
            a[0] = pix.A;
            return *this;
        }

        /** @brief 非拥有离散像素视图。 @return @c WxImageView */
        [[nodiscard]] WxImageView View() { return WxImageView(Img); }
        /** @brief 只读非拥有离散像素视图。 @return @c ConstWxImageView */
        [[nodiscard]] ConstWxImageView View() const { return ConstWxImageView(Img); }

        /** @brief 以 @c *this 为源缩放到 @p w×@p h ，返回新上下文（默认选项；不修改 @c *this ）。 @param[in] w 目标宽度 @param[in] h 目标高度 @return 新 @c WxImageDiscreteContext */
        [[nodiscard]] WxImageDiscreteContext Resize(const size_t w, const size_t h) const
        {
            return Resize(w, h, WxResizeOptions{});
        }
        /**
         * @brief 以 @c *this 为源缩放，返回新上下文（不修改 @c *this ）。
         * @param[in] w 目标宽度
         * @param[in] h 目标高度
         * @param[in] opt @c wxImage::Scale 选项
         * @return 新 @c WxImageDiscreteContext
         */
        [[nodiscard]] WxImageDiscreteContext Resize(const size_t w, const size_t h, const WxResizeOptions &opt) const
        {
            WxImageDiscreteContext out{};
            Resize(out, w, h, opt);
            return out;
        }
        /** @brief 原地缩放 @c *this （源即自身，默认选项）。 @param[in] w 目标宽度 @param[in] h 目标高度 */
        void ResizeInplace(const size_t w, const size_t h) { ResizeInplace(w, h, WxResizeOptions{}); }
        /** @brief 原地缩放 @c *this （源即自身）。 @param[in] w 目标宽度 @param[in] h 目标高度 @param[in] opt 缩放选项 */
        void ResizeInplace(const size_t w, const size_t h, const WxResizeOptions &opt)
        {
            WxImageDiscreteContext tmp{};
            Resize(tmp, w, h, opt);
            *this = std::move(tmp);
        }
        /** @brief 以 @c *this 为源缩放写入 @p dest （默认选项；不修改 @c *this ）。 */
        template <typename DestCtx>
        void Resize(DestCtx &dest, const size_t w, const size_t h) const
        {
            Resize(dest, w, h, WxResizeOptions{});
        }
        /**
         * @brief 以 @c *this 为源缩放写入 @p dest （不修改 @c *this ）；目标须为 @c WxImageDiscreteContext 。
         * @param[out] dest 输出上下文
         * @param[in] w 目标宽度
         * @param[in] h 目标高度
         * @param[in] opt 缩放选项
         */
        template <typename DestCtx>
        void Resize(DestCtx &dest, const size_t w, const size_t h, const WxResizeOptions &opt) const
        {
            static_assert(std::is_same_v<DestCtx, WxImageDiscreteContext>,
                          "WxImageDiscreteContext::Resize dest must be WxImageDiscreteContext");
            if (w == 0 || h == 0)
                throw CuImg_WxImageException(u8"WxImageDiscreteContext::Resize: zero size");
            dest.Img = Img.Scale(static_cast<int>(w), static_cast<int>(h), static_cast<wxImageResizeQuality>(opt.Quality));
        }

        /** @brief 以 @c *this 为源裁剪 ROI，返回新上下文（默认选项；不修改 @c *this ）。 @return 新 @c WxImageDiscreteContext */
        [[nodiscard]] WxImageDiscreteContext Crop(const size_t x, const size_t y, const size_t w, const size_t h) const
        {
            return Crop(x, y, w, h, WxCropOptions{});
        }
        /** @brief 以 @c *this 为源裁剪 ROI，返回新上下文（不修改 @c *this ）。 @return 新 @c WxImageDiscreteContext */
        [[nodiscard]] WxImageDiscreteContext Crop(const size_t x, const size_t y, const size_t w, const size_t h,
                                                  const WxCropOptions &opt) const
        {
            WxImageDiscreteContext out{};
            Crop(out, x, y, w, h, opt);
            return out;
        }
        /** @brief 原地裁剪 @c *this （源即自身，默认选项）。 */
        void CropInplace(const size_t x, const size_t y, const size_t w, const size_t h)
        {
            CropInplace(x, y, w, h, WxCropOptions{});
        }
        /** @brief 原地裁剪 @c *this （源即自身）。 @param[in] opt 预留选项 */
        void CropInplace(const size_t x, const size_t y, const size_t w, const size_t h, const WxCropOptions &opt)
        {
            WxImageDiscreteContext tmp{};
            Crop(tmp, x, y, w, h, opt);
            *this = std::move(tmp);
        }
        /** @brief 以 @c *this 为源裁剪写入 @p dest （默认选项；不修改 @c *this ）。 */
        template <typename DestCtx>
        void Crop(DestCtx &dest, const size_t x, const size_t y, const size_t w, const size_t h) const
        {
            Crop(dest, x, y, w, h, WxCropOptions{});
        }
        /**
         * @brief 以 @c *this 为源裁剪 ROI 写入 @p dest （不修改 @c *this ）；目标须为 @c WxImageDiscreteContext 。
         * @param[out] dest 输出上下文
         * @param[in] x 左上角列
         * @param[in] y 左上角行
         * @param[in] w 区域宽
         * @param[in] h 区域高
         */
        template <typename DestCtx>
        void Crop(DestCtx &dest, const size_t x, const size_t y, const size_t w, const size_t h,
                  const WxCropOptions &) const
        {
            static_assert(std::is_same_v<DestCtx, WxImageDiscreteContext>,
                          "WxImageDiscreteContext::Crop dest must be WxImageDiscreteContext");
            if (w == 0 || h == 0 || x + w > Width() || y + h > Height())
                throw CuImg_WxImageException(u8"WxImageDiscreteContext::Crop: ROI out of range");
            dest.Img =
                Img.GetSubImage(wxRect(static_cast<int>(x), static_cast<int>(y), static_cast<int>(w), static_cast<int>(h)));
        }

        /** @brief 以 @c *this 为源翻转，返回新上下文（默认选项；不修改 @c *this ）。 @param[in] axis 翻转轴 @return 新 @c WxImageDiscreteContext */
        [[nodiscard]] WxImageDiscreteContext Flip(const FlipAxis axis) const { return Flip(axis, WxFlipOptions{}); }
        /** @brief 以 @c *this 为源翻转，返回新上下文（不修改 @c *this ）。 @return 新 @c WxImageDiscreteContext */
        [[nodiscard]] WxImageDiscreteContext Flip(const FlipAxis axis, const WxFlipOptions &opt) const
        {
            WxImageDiscreteContext out{};
            Flip(out, axis, opt);
            return out;
        }
        /** @brief 原地翻转 @c *this （源即自身，默认选项）。 @param[in] axis 翻转轴 */
        void FlipInplace(const FlipAxis axis) { FlipInplace(axis, WxFlipOptions{}); }
        /** @brief 原地翻转 @c *this （源即自身）。 @param[in] axis 翻转轴 @param[in] opt 预留选项 */
        void FlipInplace(const FlipAxis axis, const WxFlipOptions &opt)
        {
            WxImageDiscreteContext tmp{};
            Flip(tmp, axis, opt);
            *this = std::move(tmp);
        }
        /** @brief 以 @c *this 为源翻转写入 @p dest （默认选项；不修改 @c *this ）。 */
        template <typename DestCtx>
        void Flip(DestCtx &dest, const FlipAxis axis) const
        {
            Flip(dest, axis, WxFlipOptions{});
        }
        /**
         * @brief 以 @c *this 为源翻转写入 @p dest （不修改 @c *this ）；目标须为 @c WxImageDiscreteContext 。
         * @param[out] dest 输出上下文
         * @param[in] axis 翻转轴
         */
        template <typename DestCtx>
        void Flip(DestCtx &dest, const FlipAxis axis, const WxFlipOptions &) const
        {
            static_assert(std::is_same_v<DestCtx, WxImageDiscreteContext>,
                          "WxImageDiscreteContext::Flip dest must be WxImageDiscreteContext");
            wxImage img = Img.Copy();
            if (axis == FlipAxis::Horizontal || axis == FlipAxis::Both)
                img = img.Mirror(true);
            if (axis == FlipAxis::Vertical || axis == FlipAxis::Both)
                img = img.Mirror(false);
            dest.Img = std::move(img);
        }

        /** @brief 以 @c *this 为源 90° 旋转，返回新上下文（默认选项；不修改 @c *this ）。 @param[in] dir 旋转方向 @return 新 @c WxImageDiscreteContext */
        [[nodiscard]] WxImageDiscreteContext Rotate90(const Rotate90Dir dir) const
        {
            return Rotate90(dir, WxRotate90Options{});
        }
        /** @brief 以 @c *this 为源 90° 旋转，返回新上下文（不修改 @c *this ）。 @return 新 @c WxImageDiscreteContext */
        [[nodiscard]] WxImageDiscreteContext Rotate90(const Rotate90Dir dir, const WxRotate90Options &opt) const
        {
            WxImageDiscreteContext out{};
            Rotate90(out, dir, opt);
            return out;
        }
        /** @brief 原地 90° 旋转 @c *this （源即自身，默认选项）。 @param[in] dir 旋转方向 */
        void Rotate90Inplace(const Rotate90Dir dir) { Rotate90Inplace(dir, WxRotate90Options{}); }
        /** @brief 原地 90° 旋转 @c *this （源即自身）。 @param[in] dir 旋转方向 @param[in] opt 预留选项 */
        void Rotate90Inplace(const Rotate90Dir dir, const WxRotate90Options &opt)
        {
            WxImageDiscreteContext tmp{};
            Rotate90(tmp, dir, opt);
            *this = std::move(tmp);
        }
        /** @brief 以 @c *this 为源 90° 旋转写入 @p dest （默认选项；不修改 @c *this ）。 */
        template <typename DestCtx>
        void Rotate90(DestCtx &dest, const Rotate90Dir dir) const
        {
            Rotate90(dest, dir, WxRotate90Options{});
        }
        /**
         * @brief 以 @c *this 为源 90° 旋转写入 @p dest （不修改 @c *this ）；目标须为 @c WxImageDiscreteContext 。
         * @param[out] dest 输出上下文
         * @param[in] dir 旋转方向
         */
        template <typename DestCtx>
        void Rotate90(DestCtx &dest, const Rotate90Dir dir, const WxRotate90Options &) const
        {
            static_assert(std::is_same_v<DestCtx, WxImageDiscreteContext>,
                          "WxImageDiscreteContext::Rotate90 dest must be WxImageDiscreteContext");
            switch (dir)
            {
            case Rotate90Dir::CW:
                dest.Img = Img.Rotate90(true);
                break;
            case Rotate90Dir::CCW:
                dest.Img = Img.Rotate90(false);
                break;
            case Rotate90Dir::Rotate180:
                dest.Img = Img.Rotate180();
                break;
            }
        }

        /** @brief 以 @c *this 为源高斯模糊，返回新上下文（默认选项；不修改 @c *this ）。 @return 新 @c WxImageDiscreteContext */
        [[nodiscard]] WxImageDiscreteContext GaussianBlur() const { return GaussianBlur(WxGaussianBlurOptions{}); }
        /** @brief 以 @c *this 为源高斯模糊，返回新上下文（不修改 @c *this ）。 @param[in] opt 模糊选项 @return 新 @c WxImageDiscreteContext */
        [[nodiscard]] WxImageDiscreteContext GaussianBlur(const WxGaussianBlurOptions &opt) const
        {
            WxImageDiscreteContext out{};
            GaussianBlur(out, opt);
            return out;
        }
        /** @brief 原地高斯模糊 @c *this （源即自身，默认选项）。 */
        void GaussianBlurInplace() { GaussianBlurInplace(WxGaussianBlurOptions{}); }
        /** @brief 原地高斯模糊 @c *this （源即自身）。 @param[in] opt 模糊选项 */
        void GaussianBlurInplace(const WxGaussianBlurOptions &opt)
        {
            WxImageDiscreteContext tmp{};
            GaussianBlur(tmp, opt);
            *this = std::move(tmp);
        }
        /** @brief 以 @c *this 为源高斯模糊写入 @p dest （默认选项；不修改 @c *this ）。 */
        template <typename DestCtx>
        void GaussianBlur(DestCtx &dest) const
        {
            GaussianBlur(dest, WxGaussianBlurOptions{});
        }
        /**
         * @brief 以 @c *this 为源高斯模糊写入 @p dest （不修改 @c *this ）；目标须为 @c WxImageDiscreteContext 。
         * @param[out] dest 输出上下文
         * @param[in] opt 模糊选项
         */
        template <typename DestCtx>
        void GaussianBlur(DestCtx &dest, const WxGaussianBlurOptions &opt) const
        {
            static_assert(std::is_same_v<DestCtx, WxImageDiscreteContext>,
                          "WxImageDiscreteContext::GaussianBlur dest must be WxImageDiscreteContext");
            if (opt.Radius < 0)
                throw CuImg_WxImageException(u8"WxImageDiscreteContext::GaussianBlur: negative radius");
            dest.Img = Img.Blur(opt.Radius);
        }
    };
}
#endif