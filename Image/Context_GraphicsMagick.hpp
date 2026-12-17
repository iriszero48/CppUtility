#pragma once

/**
 * @file Context_GraphicsMagick.hpp
 * @brief GraphicsMagick Magick++ 离散图/多图上下文。
 *
 * @par 启用宏
 * - @c CU_IMG_HAS_GRAPHICSMAGICK
 * - 依 @c QuantumDepth 自动定义 @c CU_IMG_GM_USE_DEPTH_8 （8）或 @c CU_IMG_GM_USE_DEPTH_16 （16）
 *
 * @note 像素为 RGB+Opacity（非 RGBA）。包含 Magick 头后会取消可能冲突的 @c ssize_t / min / max 宏。
 * @warning 使用前需 Magick++ 运行时初始化（见 File 侧 EnsureMagickInit）。
 */

#ifdef CU_IMG_HAS_GRAPHICSMAGICK
#include "IContext.hpp"
#include "Exception.hpp"
#include "Context_None.hpp"

#include <cstdlib>
#include <cstdint>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include <Magick++.h>

#include "../Assert/Assert.hpp"
#include "../Utility/Utility.hpp"

// GraphicsMagick (Windows) may `#define ssize_t int`, which breaks wxWidgets'
// `typedef __int64 ssize_t`. Drop the macro after Magick headers.
#ifdef ssize_t
#undef ssize_t
#endif
#undef min
#undef max

// Magick PixelPacket is RGB+Opacity (not RGBA). One matte T per QuantumDepth:
// - 16: CuRGBOpacity16 (native Quantum)
// - 8: CuRGBOpacity (u8 scaled to/from Quantum)
#ifndef QuantumDepth
#error "GraphicsMagick: QuantumDepth is not defined (include Magick++ / magick headers first)"
#elif QuantumDepth == 16
/** @def CU_IMG_GM_USE_DEPTH_16
 *  @brief 当前 Magick 量化为 16 位；启用 @c CuRGBOpacity16 上下文映射。
 */
#define CU_IMG_GM_USE_DEPTH_16 1
#elif QuantumDepth == 8
#define CU_IMG_GM_USE_DEPTH_8 1
#else
#error "GraphicsMagick: unsupported QuantumDepth (only 8 or 16)"
#endif

namespace CuImg
{
    /** @brief GraphicsMagick resize 选项。 */
    struct GraphicsMagickResizeOptions
    {
        Magick::FilterTypes Filter = Magick::LanczosFilter; /**< [in] @c zoom 重采样滤波器 */
    };

    /** @brief GraphicsMagick Crop 选项（预留）。 */
    struct GraphicsMagickCropOptions
    {
    };

    /** @brief GraphicsMagick Flip 选项（预留）。 */
    struct GraphicsMagickFlipOptions
    {
    };

    /** @brief GraphicsMagick Rotate90 选项（预留）。 */
    struct GraphicsMagickRotate90Options
    {
    };

    /** @brief GraphicsMagick 高斯模糊选项。 */
    struct GraphicsMagickGaussianBlurOptions
    {
        double Width = 0; /**< [in] 卷积核宽度；0 表示由 @c sigma 推导 */
        double Sigma = 1; /**< [in] 高斯标准差 */
    };

    namespace Detail::GraphicsMagick
    {
        inline void EnsureMagickInit()
        {
            static const bool inited = []()
            {
                const char *path = nullptr;
                if (const char *home = std::getenv("MAGICK_HOME"))
                    path = home;
                else if (const char *cfg = std::getenv("MAGICK_CONFIGURE_PATH"))
                    path = cfg;
                Magick::InitializeMagick(path);
                return true;
            }();
            (void)inited;
        }

        template <bool Const = true>
        struct IteratorPixelPacketPtr
        {
            using Type = const Magick::PixelPacket *;
        };
        template <>
        struct IteratorPixelPacketPtr<false>
        {
            using Type = Magick::PixelPacket *;
        };
    }

    namespace Detail::GraphicsMagick
    {
        template <typename T>
        T FromPacket(const Magick::PixelPacket &pix)
        {
#ifdef CU_IMG_GM_USE_DEPTH_16
            if constexpr (std::is_same_v<T, CuRGBOpacity16>)
            {
                return T{pix.red, pix.green, pix.blue, pix.opacity};
            }
            else
#endif
#ifdef CU_IMG_GM_USE_DEPTH_8
            if constexpr (std::is_same_v<T, CuRGBOpacity>)
            {
                return T{static_cast<uint8_t>(pix.red), static_cast<uint8_t>(pix.green),
                         static_cast<uint8_t>(pix.blue), static_cast<uint8_t>(pix.opacity)};
            }
            else
#endif
            {
                static_assert(sizeof(T) == 0, "unsupported GraphicsMagick pixel type");
            }
        }

        template <typename T>
        void ToPacket(Magick::PixelPacket &pix, const T &src)
        {
#ifdef CU_IMG_GM_USE_DEPTH_16
            if constexpr (std::is_same_v<T, CuRGBOpacity16>)
            {
                pix.red = src.R;
                pix.green = src.G;
                pix.blue = src.B;
                pix.opacity = src.Opacity;
            }
            else
#endif
#ifdef CU_IMG_GM_USE_DEPTH_8
            if constexpr (std::is_same_v<T, CuRGBOpacity>)
            {
                pix.red = src.R;
                pix.green = src.G;
                pix.blue = src.B;
                pix.opacity = src.Opacity;
            }
            else
#endif
            {
                static_assert(sizeof(T) == 0, "unsupported GraphicsMagick pixel type");
            }
        }

        template <typename T>
        inline constexpr bool IsSupportedPixelType()
        {
#ifdef CU_IMG_GM_USE_DEPTH_8
            if constexpr (std::is_same_v<T, CuRGBOpacity>)
                return true;
            else
#endif
#ifdef CU_IMG_GM_USE_DEPTH_16
            if constexpr (std::is_same_v<T, CuRGBOpacity16>)
                return true;
            else
#endif
                return false;
        }

        template <typename T>
        inline void EnsureImageMatchesPixelType(Magick::Image &img)
        {
            static_assert(IsSupportedPixelType<T>(), "GraphicsMagick: pixel type not enabled for this Magick build");

            if (img.colorSpace() != Magick::RGBColorspace && img.colorSpace() != Magick::sRGBColorspace)
                img.colorSpace(Magick::RGBColorspace);

            img.type(Magick::TrueColorMatteType);
            if (!img.matte())
                img.matte(true);

#ifdef CU_IMG_GM_USE_DEPTH_16
            if constexpr (std::is_same_v<T, CuRGBOpacity16>)
            {
                if (img.depth() < 16)
                    img.depth(16);
            }
#endif
#ifdef CU_IMG_GM_USE_DEPTH_8
            if constexpr (std::is_same_v<T, CuRGBOpacity>)
            {
                if (img.depth() > 8)
                    img.depth(8);
            }
#endif
        }
    }

    /** @brief GraphicsMagick 加载侧可读信息。 */
    struct GraphicsMagickLoadInfo
    {
        std::string Magick{};                                      /**< [out] 格式魔数 */
        std::string Comment{};                                     /**< [out] 注释 */
        std::string Label{};                                       /**< [out] 标签 */
        std::string Page{};                                        /**< [out] 虚拟画布页 */
        double DensityX = 0;                                         /**< [out] X 分辨率 */
        double DensityY = 0;                                         /**< [out] Y 分辨率 */
        int ResolutionUnits = 0;                                   /**< [out] 分辨率单位 */
        int Orientation = 0;                                       /**< [out] 方向 */
        int ColorSpace = 0;                                        /**< [out] 色彩空间 */
        size_t Depth = 0;                                          /**< [out] 位深 */
        size_t Columns = 0;                                          /**< [out] 列数 */
        size_t Rows = 0;                                           /**< [out] 行数 */
        size_t Scene = 0;                                          /**< [out] 多图场景索引 */
        unsigned int AnimationDelay = 0;                           /**< [out] 动画帧延时 */
        unsigned int AnimationIterations = 0;                    /**< [out] 动画循环次数 */
        int ClassType = 0;                                         /**< [out] 图像类类型 */
        std::map<std::string, std::string> Attributes{};           /**< [out] 字符串属性 */
        std::map<std::string, std::vector<std::uint8_t>> Profiles{}; /**< [out] 嵌入配置文件 */
    };

    /** @brief GraphicsMagick 保存参数占位。 */
    struct GraphicsMagickSaveParam
    {
    };

    template <typename T, bool IsConst>
    /** @brief Magick::Image 非拥有离散像素视图。 */
    class BasicGraphicsMagickImageView
    {
        using ImageRef = std::conditional_t<IsConst, const Magick::Image &, Magick::Image &>;
        using ImagePtr = std::conditional_t<IsConst, const Magick::Image *, Magick::Image *>;
        ImagePtr img_ = nullptr;

    public:
        using PixelType = T;

        /** @brief 绑定 Magick 图像。 @param[in] img 源图像 */
        explicit BasicGraphicsMagickImageView(ImageRef img) : img_(std::addressof(img)) {}

        /** @brief 图像宽度（像素）。 @return 见 @brief 。 */
        [[nodiscard]] size_t Width() const { return img_ ? img_->size().width() : 0; }
        /** @brief 图像高度（像素）。 @return 见 @brief 。 */
        [[nodiscard]] size_t Height() const { return img_ ? img_->size().height() : 0; }
        /** @brief 像素总数。 @return 见 @brief 。 */
        [[nodiscard]] size_t Count() const { return Width() * Height(); }
        /** @brief 是否无有效图像数据。 @return 见 @brief 。 */
        [[nodiscard]] bool Empty() const { return !img_ || !img_->isValid(); }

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
         * @return 解码后的 @c T
         */
        [[nodiscard]] T At(const size_t row, const size_t col) const
        {
            CuAssert(img_);
            Magick::Pixels view(const_cast<Magick::Image &>(*img_));
            const auto *pix = view.get(static_cast<int>(col), static_cast<int>(row), 1, 1);
            return Detail::GraphicsMagick::FromPacket<T>(*pix);
        }

        /**
         * @brief 写入像素。
         * @param[in] row 行
         * @param[in] col 列
         * @param[in] pixel 像素值
         * @return *this
         */
        BasicGraphicsMagickImageView &Set(const size_t row, const size_t col, const T &pixel)
            requires(!IsConst)
        {
            CuAssert(img_);
            img_->modifyImage();
            Magick::Pixels view(*img_);
            auto *pix = view.get(static_cast<int>(col), static_cast<int>(row), 1, 1);
            Detail::GraphicsMagick::ToPacket<T>(*pix, pixel);
            view.sync();
            return *this;
        }
    };

    template <typename T>
    using GraphicsMagickImageView = BasicGraphicsMagickImageView<T, false>;
    template <typename T>
    using ConstGraphicsMagickImageView = BasicGraphicsMagickImageView<T, true>;

    template <typename T>
    /** @brief Magick::Image 离散像素上下文（RGBOpacity）。 */
    struct GraphicsMagickContext : IDiscreteImageContext<GraphicsMagickContext<T>, T>,
                                   ICreateable<GraphicsMagickContext<T>>,
                                   IResizeable<GraphicsMagickContext<T>>,
                                   ICroppable<GraphicsMagickContext<T>>,
                                   IFlippable<GraphicsMagickContext<T>>,
                                   IRotate90able<GraphicsMagickContext<T>>,
                                   IGaussianBlurrable<GraphicsMagickContext<T>>
    {
        using LoadInfo = GraphicsMagickLoadInfo; /**< 加载信息类型 */
        using SaveParam = GraphicsMagickSaveParam; /**< 保存参数类型 */

        LoadInfo Info{}; /**< [inout] Magick 加载元数据 */
        SaveParam Param{}; /**< [inout] 保存参数占位 */

        /**
         * @brief 经 @c Magick::Pixels 逐 @c PixelPacket 遍历的迭代器。
         * @tparam Const 是否只读
         */
        template <bool Const = false, typename PixelPacketPtr = typename Detail::GraphicsMagick::IteratorPixelPacketPtr<Const>::Type>
        class iterator
        {
            struct Context
            {
                PixelPacketPtr Pixels = nullptr;
                size_t Size = 0;
                size_t Idx = Nop();

                static constexpr size_t Nop()
                {
                    return ~0ULL;
                }
            } ctx_;

            // Magick::Pixels is not assignable; unique_ptr enables move without optional=.
            std::unique_ptr<Magick::Pixels> val_{};

            struct Proxy
            {
                PixelPacketPtr Ptr = nullptr;

                Proxy &operator=(const T &pix)
                {
                    Detail::GraphicsMagick::ToPacket<T>(*Ptr, pix);
                    return *this;
                }

                operator T() const
                {
                    return Detail::GraphicsMagick::FromPacket<T>(*Ptr);
                }
            };

            void clear()
            {
                if (!Const && val_)
                {
                    val_->sync();
                }
                val_.reset();
                ctx_ = {};
            }

        public:
            using iterator_category = std::random_access_iterator_tag; /**< 随机访问 */
            using value_type = T; /**< 像素类型 */
            using difference_type = std::int64_t; /**< 迭代器差 */
            using pointer = T *; /**< 指针类型（代理迭代） */
            using reference = Proxy; /**< 读写代理 */

            /** @brief 空迭代器（与 @c end() 等价）。 */
            iterator() {}
            /** @brief 绑定 Magick 图像并锁定像素。 @param[in] img 源图像 */
            iterator(Magick::Image &img)
            {
                if constexpr (!Const)
                    img.modifyImage();
                val_ = std::make_unique<Magick::Pixels>(img);
                const auto cs = img.columns();
                const auto rs = img.rows();
                ctx_.Pixels = val_->get(0, 0, cs, rs);
                ctx_.Size = cs * rs;
                if (cs && rs)
                    ctx_.Idx = 0;
            }
            iterator(const iterator &) = delete;
            /** @brief 移动构造。 @param[in] it 源迭代器 */
            iterator(iterator &&it) noexcept
            {
                clear();
                ctx_ = std::move(it.ctx_);
                val_ = std::move(it.val_);
                it.ctx_ = {};
            }
            /** @brief 释放像素视图。 */
            ~iterator()
            {
                clear();
            }

            iterator &operator=(const iterator &) = delete;
            /** @brief 移动赋值。 @param[in] it 源迭代器 @return *this */
            iterator &operator=(iterator &&it) noexcept
            {
                clear();
                ctx_ = std::move(it.ctx_);
                val_ = std::move(it.val_);
                it.ctx_ = {};
                return *this;
            }

            /** @brief 前进一个像素。 @return *this */
            iterator &operator++()
            {
                ctx_.Idx += 1;
                if (ctx_.Idx >= ctx_.Size)
                    ctx_.Idx = Context::Nop();
                return *this;
            }

            /** @brief 相等比较。 @param[in] other 另一迭代器 @return 索引是否相同 */
            bool operator==(const iterator &other) const { return ctx_.Idx == other.ctx_.Idx; }
            /** @brief 不等比较。 @param[in] other 另一迭代器 @return 是否不同 */
            bool operator!=(const iterator &other) const { return !(*this == other); }

            /** @brief 像素读写代理。 @return @c Proxy */
            reference operator*() const { return Proxy{ctx_.Pixels + ctx_.Idx}; }
        };

        Magick::Image Img; /**< [inout] Magick++ 图像对象 */

        /** @brief 默认构造并确保 Magick 已初始化。 */
        GraphicsMagickContext() : Img((Detail::GraphicsMagick::EnsureMagickInit(), Magick::Image{})) {}

        /** @brief 拷贝构造（@c modifyImage 分离写入拷贝）。 @param[in] other 源上下文 */
        GraphicsMagickContext(const GraphicsMagickContext &other)
            : Info(other.Info), Param(other.Param), Img((Detail::GraphicsMagick::EnsureMagickInit(), other.Img))
        {
            Img.modifyImage();
        }

        /** @brief 拷贝赋值。 @param[in] other 源上下文 @return *this */
        GraphicsMagickContext &operator=(const GraphicsMagickContext &other)
        {
            if (this != &other)
            {
                Info = other.Info;
                Param = other.Param;
                Detail::GraphicsMagick::EnsureMagickInit();
                Img = other.Img;
                Img.modifyImage();
            }
            return *this;
        }

        /** @brief 移动构造。 */
        GraphicsMagickContext(GraphicsMagickContext &&) noexcept = default;
        /** @brief 移动赋值。 @return *this */
        GraphicsMagickContext &operator=(GraphicsMagickContext &&) noexcept = default;

        /**
         * @brief 创建空白 TrueColorMatte 图像。
         * @param[in] width 宽度
         * @param[in] height 高度
         */
        void Create(const size_t width, const size_t height)
        {
            Detail::GraphicsMagick::EnsureMagickInit();
            CuAssert(width < std::numeric_limits<int>::max() && height < std::numeric_limits<int>::max());
            Img = Magick::Image(Magick::Geometry(static_cast<int>(width), static_cast<int>(height)), Magick::Color("black"));
            Detail::GraphicsMagick::EnsureImageMatchesPixelType<T>(Img);
        }

        /** @brief 图像宽度（像素）。 @return 见 @brief 。 */
        [[nodiscard]] size_t Width() const { return Img.size().width(); }
        /** @brief 图像高度（像素）。 @return 见 @brief 。 */
        [[nodiscard]] size_t Height() const { return Img.size().height(); }
        /** @brief 像素总数。 @return 见 @brief 。 */
        [[nodiscard]] size_t Count() const { return Width() * Height(); }
        /** @brief 是否无有效图像数据。 @return 见 @brief 。 */
        [[nodiscard]] bool Empty() const { return !Img.isValid(); }

        /** @brief 后端原生对象。 @return 见 @brief 。 */
        [[nodiscard]] const Magick::Image &Raw() const { return Img; }
        /** @brief 后端原生对象。 @return 见 @brief 。 */
        [[nodiscard]] Magick::Image &Raw() { return Img; }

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
        [[nodiscard]] iterator<true> begin() const { return {const_cast<Magick::Image &>(Img)}; }
        /** @brief 遍历结束。 @return 空迭代器 */
        [[nodiscard]] iterator<false> end() { return {}; }
        /** @brief 只读遍历结束。 @return 见 @brief 。 */
        [[nodiscard]] iterator<true> end() const { return {}; }

        /** @brief 非拥有子图视图。 @return @c GraphicsMagickImageView */
        [[nodiscard]] GraphicsMagickImageView<T> View() { return GraphicsMagickImageView<T>(Img); }
        /** @brief 只读非拥有子图视图。 @return @c ConstGraphicsMagickImageView */
        [[nodiscard]] ConstGraphicsMagickImageView<T> View() const { return ConstGraphicsMagickImageView<T>(Img); }

        /**
         * @brief 读取像素。
         * @param[in] row 行
         * @param[in] col 列
         * @return 解码后的 @c T
         */
        [[nodiscard]] T At(const size_t row, const size_t col) const
        {
            CuAssert(col < std::min<size_t>(Width(), std::numeric_limits<int>::max()) && row < std::min<size_t>(Height(), std::numeric_limits<int>::max()));

            const auto *pix = getPixels().get(static_cast<int>(col), static_cast<int>(row), 1, 1);
            return Detail::GraphicsMagick::FromPacket<T>(*pix);
        }

        /**
         * @brief 写入像素。
         * @param[in] row 行
         * @param[in] col 列
         * @param[in] pixel 像素值
         * @return *this
         */
        GraphicsMagickContext &Set(const size_t row, const size_t col, const T &pixel)
        {
            CuAssert(col < std::min<size_t>(Width(), std::numeric_limits<int>::max()) && row < std::min<size_t>(Height(), std::numeric_limits<int>::max()));

            auto pixels = getPixels();
            auto *pix = pixels.get(static_cast<int>(col), static_cast<int>(row), 1, 1);
            Detail::GraphicsMagick::ToPacket<T>(*pix, pixel);
            pixels.sync();
            return *this;
        }

        /** @brief 以 @c *this 为源缩放到 @p w×@p h ，返回新上下文（默认选项；不修改 @c *this ）。 @param[in] w 目标宽度 @param[in] h 目标高度 @return 新 @c GraphicsMagickContext */
        [[nodiscard]] GraphicsMagickContext Resize(const size_t w, const size_t h) const
        {
            return Resize(w, h, GraphicsMagickResizeOptions{});
        }
        /**
         * @brief 以 @c *this 为源缩放，返回新上下文（不修改 @c *this ）。
         * @param[in] w 目标宽度
         * @param[in] h 目标高度
         * @param[in] opt Magick @c zoom 选项
         * @return 新 @c GraphicsMagickContext
         */
        [[nodiscard]] GraphicsMagickContext Resize(const size_t w, const size_t h,
                                                   const GraphicsMagickResizeOptions &opt) const
        {
            GraphicsMagickContext out{};
            Resize(out, w, h, opt);
            return out;
        }
        /** @brief 原地缩放 @c *this （源即自身，默认选项）。 @param[in] w 目标宽度 @param[in] h 目标高度 */
        void ResizeInplace(const size_t w, const size_t h) { ResizeInplace(w, h, GraphicsMagickResizeOptions{}); }
        /** @brief 原地缩放 @c *this （源即自身）。 @param[in] w 目标宽度 @param[in] h 目标高度 @param[in] opt 缩放选项 */
        void ResizeInplace(const size_t w, const size_t h, const GraphicsMagickResizeOptions &opt)
        {
            GraphicsMagickContext tmp{};
            Resize(tmp, w, h, opt);
            *this = std::move(tmp);
        }
        /** @brief 以 @c *this 为源缩放写入 @p dest （默认选项；不修改 @c *this ）。 */
        template <typename DestCtx>
        void Resize(DestCtx &dest, const size_t w, const size_t h) const
        {
            Resize(dest, w, h, GraphicsMagickResizeOptions{});
        }
        /**
         * @brief 以 @c *this 为源缩放写入 @p dest （不修改 @c *this ）；目标须为 @c GraphicsMagickContext 。
         * @param[out] dest 输出上下文
         * @param[in] w 目标宽度
         * @param[in] h 目标高度
         * @param[in] opt 缩放选项
         */
        template <typename DestCtx>
        void Resize(DestCtx &dest, const size_t w, const size_t h, const GraphicsMagickResizeOptions &opt) const
        {
            static_assert(std::is_same_v<DestCtx, GraphicsMagickContext>,
                          "GraphicsMagickContext::Resize dest must be GraphicsMagickContext");
            if (w == 0 || h == 0)
                throw CuImg_GraphicsMagickException(u8"GraphicsMagickContext::Resize: zero size");
            Magick::Image img = Img;
            img.filterType(opt.Filter);
            img.zoom(Magick::Geometry(static_cast<unsigned int>(w), static_cast<unsigned int>(h)));
            dest.Img = std::move(img);
        }

        /** @brief 以 @c *this 为源裁剪 ROI，返回新上下文（默认选项；不修改 @c *this ）。 @return 新 @c GraphicsMagickContext */
        [[nodiscard]] GraphicsMagickContext Crop(const size_t x, const size_t y, const size_t w, const size_t h) const
        {
            return Crop(x, y, w, h, GraphicsMagickCropOptions{});
        }
        /** @brief 以 @c *this 为源裁剪 ROI，返回新上下文（不修改 @c *this ）。 @return 新 @c GraphicsMagickContext */
        [[nodiscard]] GraphicsMagickContext Crop(const size_t x, const size_t y, const size_t w, const size_t h,
                                                 const GraphicsMagickCropOptions &opt) const
        {
            GraphicsMagickContext out{};
            Crop(out, x, y, w, h, opt);
            return out;
        }
        /** @brief 原地裁剪 @c *this （源即自身，默认选项）。 */
        void CropInplace(const size_t x, const size_t y, const size_t w, const size_t h)
        {
            CropInplace(x, y, w, h, GraphicsMagickCropOptions{});
        }
        /** @brief 原地裁剪 @c *this （源即自身）。 @param[in] opt 预留选项 */
        void CropInplace(const size_t x, const size_t y, const size_t w, const size_t h, const GraphicsMagickCropOptions &opt)
        {
            GraphicsMagickContext tmp{};
            Crop(tmp, x, y, w, h, opt);
            *this = std::move(tmp);
        }
        /** @brief 以 @c *this 为源裁剪写入 @p dest （默认选项；不修改 @c *this ）。 */
        template <typename DestCtx>
        void Crop(DestCtx &dest, const size_t x, const size_t y, const size_t w, const size_t h) const
        {
            Crop(dest, x, y, w, h, GraphicsMagickCropOptions{});
        }
        /**
         * @brief 以 @c *this 为源裁剪 ROI 写入 @p dest （不修改 @c *this ）；目标须为 @c GraphicsMagickContext 。
         * @param[out] dest 输出上下文
         * @param[in] x 左上角列
         * @param[in] y 左上角行
         * @param[in] w 区域宽
         * @param[in] h 区域高
         */
        template <typename DestCtx>
        void Crop(DestCtx &dest, const size_t x, const size_t y, const size_t w, const size_t h,
                  const GraphicsMagickCropOptions &) const
        {
            static_assert(std::is_same_v<DestCtx, GraphicsMagickContext>,
                          "GraphicsMagickContext::Crop dest must be GraphicsMagickContext");
            if (w == 0 || h == 0 || x + w > Width() || y + h > Height())
                throw CuImg_GraphicsMagickException(u8"GraphicsMagickContext::Crop: ROI out of range");
            Magick::Image img = Img;
            img.crop(Magick::Geometry(static_cast<unsigned int>(w), static_cast<unsigned int>(h),
                                      static_cast<unsigned int>(x), static_cast<unsigned int>(y)));
            img.page(Magick::Geometry(static_cast<unsigned int>(w), static_cast<unsigned int>(h), 0, 0));
            dest.Img = std::move(img);
        }

        /** @brief 以 @c *this 为源翻转，返回新上下文（默认选项；不修改 @c *this ）。 @param[in] axis 翻转轴 @return 新 @c GraphicsMagickContext */
        [[nodiscard]] GraphicsMagickContext Flip(const FlipAxis axis) const
        {
            return Flip(axis, GraphicsMagickFlipOptions{});
        }
        /** @brief 以 @c *this 为源翻转，返回新上下文（不修改 @c *this ）。 @return 新 @c GraphicsMagickContext */
        [[nodiscard]] GraphicsMagickContext Flip(const FlipAxis axis, const GraphicsMagickFlipOptions &opt) const
        {
            GraphicsMagickContext out{};
            Flip(out, axis, opt);
            return out;
        }
        /** @brief 原地翻转 @c *this （源即自身，默认选项）。 @param[in] axis 翻转轴 */
        void FlipInplace(const FlipAxis axis) { FlipInplace(axis, GraphicsMagickFlipOptions{}); }
        /** @brief 原地翻转 @c *this （源即自身）。 @param[in] axis 翻转轴 @param[in] opt 预留选项 */
        void FlipInplace(const FlipAxis axis, const GraphicsMagickFlipOptions &opt)
        {
            GraphicsMagickContext tmp{};
            Flip(tmp, axis, opt);
            *this = std::move(tmp);
        }
        /** @brief 以 @c *this 为源翻转写入 @p dest （默认选项；不修改 @c *this ）。 */
        template <typename DestCtx>
        void Flip(DestCtx &dest, const FlipAxis axis) const
        {
            Flip(dest, axis, GraphicsMagickFlipOptions{});
        }
        /**
         * @brief 以 @c *this 为源翻转写入 @p dest （不修改 @c *this ）；目标须为 @c GraphicsMagickContext 。
         * @param[out] dest 输出上下文
         * @param[in] axis 翻转轴
         */
        template <typename DestCtx>
        void Flip(DestCtx &dest, const FlipAxis axis, const GraphicsMagickFlipOptions &) const
        {
            static_assert(std::is_same_v<DestCtx, GraphicsMagickContext>,
                          "GraphicsMagickContext::Flip dest must be GraphicsMagickContext");
            Magick::Image img = Img;
            if (axis == FlipAxis::Horizontal || axis == FlipAxis::Both)
                img.flop();
            if (axis == FlipAxis::Vertical || axis == FlipAxis::Both)
                img.flip();
            dest.Img = std::move(img);
        }

        /** @brief 以 @c *this 为源 90° 旋转，返回新上下文（默认选项；不修改 @c *this ）。 @param[in] dir 旋转方向 @return 新 @c GraphicsMagickContext */
        [[nodiscard]] GraphicsMagickContext Rotate90(const Rotate90Dir dir) const
        {
            return Rotate90(dir, GraphicsMagickRotate90Options{});
        }
        /** @brief 以 @c *this 为源 90° 旋转，返回新上下文（不修改 @c *this ）。 @return 新 @c GraphicsMagickContext */
        [[nodiscard]] GraphicsMagickContext Rotate90(const Rotate90Dir dir, const GraphicsMagickRotate90Options &opt) const
        {
            GraphicsMagickContext out{};
            Rotate90(out, dir, opt);
            return out;
        }
        /** @brief 原地 90° 旋转 @c *this （源即自身，默认选项）。 @param[in] dir 旋转方向 */
        void Rotate90Inplace(const Rotate90Dir dir) { Rotate90Inplace(dir, GraphicsMagickRotate90Options{}); }
        /** @brief 原地 90° 旋转 @c *this （源即自身）。 @param[in] dir 旋转方向 @param[in] opt 预留选项 */
        void Rotate90Inplace(const Rotate90Dir dir, const GraphicsMagickRotate90Options &opt)
        {
            GraphicsMagickContext tmp{};
            Rotate90(tmp, dir, opt);
            *this = std::move(tmp);
        }
        /** @brief 以 @c *this 为源 90° 旋转写入 @p dest （默认选项；不修改 @c *this ）。 */
        template <typename DestCtx>
        void Rotate90(DestCtx &dest, const Rotate90Dir dir) const
        {
            Rotate90(dest, dir, GraphicsMagickRotate90Options{});
        }
        /**
         * @brief 以 @c *this 为源 90° 旋转写入 @p dest （不修改 @c *this ）；目标须为 @c GraphicsMagickContext 。
         * @param[out] dest 输出上下文
         * @param[in] dir 旋转方向
         */
        template <typename DestCtx>
        void Rotate90(DestCtx &dest, const Rotate90Dir dir, const GraphicsMagickRotate90Options &) const
        {
            static_assert(std::is_same_v<DestCtx, GraphicsMagickContext>,
                          "GraphicsMagickContext::Rotate90 dest must be GraphicsMagickContext");
            Magick::Image img = Img;
            switch (dir)
            {
            case Rotate90Dir::CW:
                img.rotate(90);
                break;
            case Rotate90Dir::CCW:
                img.rotate(-90);
                break;
            case Rotate90Dir::Rotate180:
                img.rotate(180);
                break;
            }
            dest.Img = std::move(img);
        }

        /** @brief 以 @c *this 为源高斯模糊，返回新上下文（默认选项；不修改 @c *this ）。 @return 新 @c GraphicsMagickContext */
        [[nodiscard]] GraphicsMagickContext GaussianBlur() const
        {
            return GaussianBlur(GraphicsMagickGaussianBlurOptions{});
        }
        /** @brief 以 @c *this 为源高斯模糊，返回新上下文（不修改 @c *this ）。 @param[in] opt 模糊选项 @return 新 @c GraphicsMagickContext */
        [[nodiscard]] GraphicsMagickContext GaussianBlur(const GraphicsMagickGaussianBlurOptions &opt) const
        {
            GraphicsMagickContext out{};
            GaussianBlur(out, opt);
            return out;
        }
        /** @brief 原地高斯模糊 @c *this （源即自身，默认选项）。 */
        void GaussianBlurInplace() { GaussianBlurInplace(GraphicsMagickGaussianBlurOptions{}); }
        /** @brief 原地高斯模糊 @c *this （源即自身）。 @param[in] opt 模糊选项 */
        void GaussianBlurInplace(const GraphicsMagickGaussianBlurOptions &opt)
        {
            GraphicsMagickContext tmp{};
            GaussianBlur(tmp, opt);
            *this = std::move(tmp);
        }
        /** @brief 以 @c *this 为源高斯模糊写入 @p dest （默认选项；不修改 @c *this ）。 */
        template <typename DestCtx>
        void GaussianBlur(DestCtx &dest) const
        {
            GaussianBlur(dest, GraphicsMagickGaussianBlurOptions{});
        }
        /**
         * @brief 以 @c *this 为源高斯模糊写入 @p dest （不修改 @c *this ）；目标须为 @c GraphicsMagickContext 。
         * @param[out] dest 输出上下文
         * @param[in] opt 模糊选项
         */
        template <typename DestCtx>
        void GaussianBlur(DestCtx &dest, const GraphicsMagickGaussianBlurOptions &opt) const
        {
            static_assert(std::is_same_v<DestCtx, GraphicsMagickContext>,
                          "GraphicsMagickContext::GaussianBlur dest must be GraphicsMagickContext");
            Magick::Image img = Img;
            img.gaussianBlur(opt.Width, opt.Sigma);
            dest.Img = std::move(img);
        }

    private:
        void ensureModifyImage()
        {
            Img.modifyImage();
        }

        [[nodiscard]] Magick::Pixels getPixels() const
        {
            return {const_cast<Magick::Image &>(Img)};
        }

        [[nodiscard]] Magick::Pixels getPixels()
        {
            ensureModifyImage();
            return {Img};
        }
    };

	template <typename T>
	/** @brief GraphicsMagick 多图容器。 */
	struct MultiGraphicsMagickContext : IMultiImageContext<MultiGraphicsMagickContext<T>, GraphicsMagickImageView<T>>,
										IMultiCreateable<MultiGraphicsMagickContext<T>>
	{
		using LoadInfo = GraphicsMagickLoadInfo; /**< 加载信息类型 */
		using SaveParam = GraphicsMagickSaveParam; /**< 保存参数类型 */

		std::vector<Magick::Image> Images{}; /**< [inout] 各帧 Magick 图像 */
		LoadInfo Info{}; /**< [inout] 加载信息 */
		SaveParam Param{}; /**< [inout] 保存参数 */

		/** @brief 默认构造空容器。 */
		MultiGraphicsMagickContext() = default;
		/** @brief 深拷贝各帧。 @param[in] other 源容器 */
		MultiGraphicsMagickContext(const MultiGraphicsMagickContext &other) { copyFrom(other); }
		/** @brief 深拷贝赋值。 @param[in] other 源容器 @return *this */
		MultiGraphicsMagickContext &operator=(const MultiGraphicsMagickContext &other)
		{
			if (this != &other)
				copyFrom(other);
			return *this;
		}
		/** @brief 移动构造。 */
		MultiGraphicsMagickContext(MultiGraphicsMagickContext &&) noexcept = default;
		/** @brief 移动赋值。 @return *this */
		MultiGraphicsMagickContext &operator=(MultiGraphicsMagickContext &&) noexcept = default;

		/**
		 * @brief 创建 @p n 帧空白 Magick 图像。
		 * @param[in] n 帧数
		 * @param[in] width 单帧宽度
		 * @param[in] height 单帧高度
		 */
		void Create(const size_t n, const size_t width, const size_t height)
		{
			Detail::GraphicsMagick::EnsureMagickInit();
			CuAssert(width < std::numeric_limits<int>::max() && height < std::numeric_limits<int>::max());
			Images.clear();
			Images.reserve(n);
			const Magick::Geometry geom(static_cast<int>(width), static_cast<int>(height));
			for (size_t i = 0; i < n; ++i)
			{
				Magick::Image frame(geom, Magick::Color("black"));
				Detail::GraphicsMagick::EnsureImageMatchesPixelType<T>(frame);
				Images.push_back(std::move(frame));
			}
		}

		/** @brief 帧数。 @return 见 @brief 。 */
		[[nodiscard]] size_t Size() const { return Images.size(); }
		/** @brief 是否无有效图像数据。 @return 见 @brief 。 */
		[[nodiscard]] bool Empty() const { return Images.empty(); }

		/** @brief 后端原生对象。 @return 见 @brief 。 */
		[[nodiscard]] const std::vector<Magick::Image> &Raw() const { return Images; }
		/** @brief 后端原生对象。 @return 见 @brief 。 */
		[[nodiscard]] std::vector<Magick::Image> &Raw() { return Images; }

		/** @brief 加载侧信息。 @return 见 @brief 。 */
		[[nodiscard]] const LoadInfo &GetInfo() const { return Info; }
		/** @brief 加载侧信息。 @return 见 @brief 。 */
		[[nodiscard]] LoadInfo &GetInfo() { return Info; }
		/** @brief 保存参数。 @return 见 @brief 。 */
		[[nodiscard]] const SaveParam &GetParam() const { return Param; }
		/** @brief 保存参数。 @return 见 @brief 。 */
		[[nodiscard]] SaveParam &GetParam() { return Param; }

		/**
		 * @brief 取得子图视图。
		 * @param[in] index 帧索引
		 * @return @c GraphicsMagickImageView
		 */
		[[nodiscard]] GraphicsMagickImageView<T> At(const size_t index)
		{
			if (index >= Images.size())
				throw CuImg_StdException(u8"MultiGraphicsMagickContext index out of range");
			return GraphicsMagickImageView<T>(Images[index]);
		}
		/** @brief 只读取得帧视图。 @param[in] index 帧索引 @return @c ConstGraphicsMagickImageView */
		[[nodiscard]] ConstGraphicsMagickImageView<T> At(const size_t index) const
		{
			if (index >= Images.size())
				throw CuImg_StdException(u8"MultiGraphicsMagickContext index out of range");
			return ConstGraphicsMagickImageView<T>(Images[index]);
		}

	private:
		void copyFrom(const MultiGraphicsMagickContext &other)
		{
			Detail::GraphicsMagick::EnsureMagickInit();
			Info = other.Info;
			Param = other.Param;
			Images.clear();
			Images.reserve(other.Images.size());
			for (const auto &src : other.Images)
			{
				Magick::Image frame(src);
				frame.modifyImage();
				Images.push_back(std::move(frame));
			}
		}
	};
}
#endif // CU_IMG_HAS_GRAPHICSMAGICK
