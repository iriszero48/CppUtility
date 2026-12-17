#pragma once

/**
 * @file IContext.hpp
 * @brief CuImg 图像上下文 CRTP 接口：离散图、连续缓冲图、外部引用与多帧。
 */

#include <concepts>
#include <cstdint>
#include <iterator>
#include <type_traits>
#include <utility>

/**
 * @namespace CuImg
 * @brief 多后端图像门面、像素类型与文件 I/O。
 */
namespace CuImg
{
    /**
     * @brief 可空白建图的上下文 CRTP 接口（@c Create(width, height)）。
     * @tparam T 派生上下文
     * @note 不支持建图的后端不应继承本接口；@c Convert 目标需满足 @c Createable 。
     */
    template <typename T>
    struct ICreateable
    {
        /**
         * @brief 按宽高分配/重置像素存储（转发至派生类实现）。
         * @param[in] width 像素宽度
         * @param[in] height 像素高度
         */
        void Create(const size_t width, const size_t height) { static_cast<T *>(this)->Create(width, height); }
    };

    /** @brief 上下文是否继承 @c ICreateable 。 */
    template <typename Ctx>
    concept Createable = std::derived_from<Ctx, ICreateable<Ctx>>;

    /** @brief 图像门面的上下文是否可 @c Create 。 */
    template <typename Img>
    concept CreateableImage = requires { typename Img::ContextType; } && Createable<typename Img::ContextType>;

    /**
     * @brief 可空白建多帧的上下文 CRTP 接口（@c Create(n, width, height)）。
     * @tparam T 派生多图上下文
     * @note @p n 为帧/子图数量；多帧只读后端不应继承。
     */
    template <typename T>
    struct IMultiCreateable
    {
        /**
         * @brief 按帧数与单帧尺寸分配多帧存储（转发至派生类实现）。
         * @param[in] n 帧/子图数量
         * @param[in] width 单帧宽度
         * @param[in] height 单帧高度
         */
        void Create(const size_t n, const size_t width, const size_t height)
        {
            static_cast<T *>(this)->Create(n, width, height);
        }
    };

    /** @brief 上下文是否继承 @c IMultiCreateable 。 */
    template <typename Ctx>
    concept MultiCreateable = std::derived_from<Ctx, IMultiCreateable<Ctx>>;

    /** @brief 多图门面的上下文是否可 @c Create(n,w,h) 。 */
    template <typename Img>
    concept MultiCreateableImage = requires { typename Img::ContextType; } && MultiCreateable<typename Img::ContextType>;

    /**
     * @brief 绑定外部缓冲为拥有型上下文的非拥有视图（@c Create(data,w,h,linesize)）。
     * @tparam T 派生上下文（STB / OpenCV / QT 等）
     * @note 与同级 @c ImageView 构造不同：本接口改写 Context 内部句柄。
     */
    template <typename T>
    struct ICreateReferenceable
    {
        /**
         * @brief 绑定外部像素区（不拥有、不释放）。
         * @param[in] data 像素区指针
         * @param[in] width 宽度
         * @param[in] height 高度
         * @param[in] linesize 行字节跨度
         */
        void Create(std::uint8_t *data, const size_t width, const size_t height, const size_t linesize)
        {
            static_cast<T *>(this)->Create(data, width, height, linesize);
        }
    };

    /** @brief 上下文是否继承 @c ICreateReferenceable 。 */
    template <typename Ctx>
    concept CreateReferenceable = std::derived_from<Ctx, ICreateReferenceable<Ctx>>;

    /** @brief 翻转轴向。 */
    enum class FlipAxis
    {
        Horizontal, /**< 水平翻转（左右） */
        Vertical,   /**< 垂直翻转（上下） */
        Both        /**< 水平与垂直同时翻转 */
    };

    /** @brief 90° 旋转方向。 */
    enum class Rotate90Dir
    {
        CW,         /**< 顺时针 90° */
        CCW,        /**< 逆时针 90° */
        Rotate180   /**< 旋转 180° */
    };

    /**
     * @brief 可缩放上下文。
     * @tparam T 派生上下文
     * @note 四套语义：@c Resize(w,h) const 与 @c Resize(dest,…) const 不修改 @c *this ；
     *       @c ResizeInplace(w,h) 原地改自身；@c ResizeInplace(src,…) 以 src 为源写入 @c *this （由派生实现，CRTP 不强制转发）。
     * @note 带 Options 的重载由派生类提供；跨后端由门面经 DataBytes / ImageView 调度。
     */
    template <typename T>
    struct IResizeable
    {
        /**
         * @brief 以 @c *this 为源缩放到 @p w×@p h ，返回同类型新上下文（不修改 @c *this ）。
         * @param[in] w 目标宽度
         * @param[in] h 目标高度
         * @return 新上下文
         */
        [[nodiscard]] T Resize(const size_t w, const size_t h) const
        {
            return static_cast<const T *>(this)->Resize(w, h);
        }
        /**
         * @brief 原地缩放 @c *this （源即自身）。
         * @param[in] w 目标宽度
         * @param[in] h 目标高度
         */
        void ResizeInplace(const size_t w, const size_t h)
        {
            static_cast<T *>(this)->ResizeInplace(w, h);
        }
        /**
         * @brief 以 @c *this 为源，缩放结果写入可写 @p dest （不修改 @c *this ）。
         * @tparam DestCtx 目标上下文（通常 @c Createable ）
         * @param[out] dest 目标上下文
         * @param[in] w 目标宽度
         * @param[in] h 目标高度
         */
        template <typename DestCtx>
        void Resize(DestCtx &dest, const size_t w, const size_t h) const
        {
            static_cast<const T *>(this)->Resize(dest, w, h);
        }
    };

    /** @brief 上下文是否继承 @c IResizeable 。 */
    template <typename Ctx>
    concept Resizeable = std::derived_from<Ctx, IResizeable<Ctx>>;

    /** @brief 门面是否可缩放（上下文继承 @c IResizeable ）。 */
    template <typename Img>
    concept ResizeableImage = requires { typename Img::ContextType; } && Resizeable<typename Img::ContextType>;

    /**
     * @brief 可裁剪上下文（@c Crop/@c Crop(dest) 为 const；仅 @c CropInplace 改自身；异源写入见派生 @c CropInplace(src)）。
     * @tparam T 派生上下文
     */
    template <typename T>
    struct ICroppable
    {
        /**
         * @brief 以 @c *this 为源裁剪 ROI，返回新上下文（不修改 @c *this ）。
         * @param[in] x 左上角列
         * @param[in] y 左上角行
         * @param[in] w 宽度
         * @param[in] h 高度
         * @return 新上下文
         */
        [[nodiscard]] T Crop(const size_t x, const size_t y, const size_t w, const size_t h) const
        {
            return static_cast<const T *>(this)->Crop(x, y, w, h);
        }
        /**
         * @brief 原地裁剪 @c *this 。
         * @param[in] x 左上角列
         * @param[in] y 左上角行
         * @param[in] w 宽度
         * @param[in] h 高度
         */
        void CropInplace(const size_t x, const size_t y, const size_t w, const size_t h)
        {
            static_cast<T *>(this)->CropInplace(x, y, w, h);
        }
        /**
         * @brief 以 @c *this 为源，将裁剪结果写入 @p dest （不修改 @c *this ）。
         * @tparam DestCtx 目标上下文
         * @param[out] dest 目标上下文
         * @param[in] x 左上角列
         * @param[in] y 左上角行
         * @param[in] w 宽度
         * @param[in] h 高度
         */
        template <typename DestCtx>
        void Crop(DestCtx &dest, const size_t x, const size_t y, const size_t w, const size_t h) const
        {
            static_cast<const T *>(this)->Crop(dest, x, y, w, h);
        }
    };

    /** @brief 上下文是否继承 @c ICroppable 。 */
    template <typename Ctx>
    concept Croppable = std::derived_from<Ctx, ICroppable<Ctx>>;

    /**
     * @brief 可翻转上下文（@c Flip/@c Flip(dest) 为 const；仅 @c FlipInplace 改自身；异源写入见派生 @c FlipInplace(src)）。
     * @tparam T 派生上下文
     */
    template <typename T>
    struct IFlippable
    {
        /**
         * @brief 以 @c *this 为源翻转，返回新上下文（不修改 @c *this ）。
         * @param[in] axis 翻转轴向
         * @return 新上下文
         */
        [[nodiscard]] T Flip(const FlipAxis axis) const { return static_cast<const T *>(this)->Flip(axis); }
        /**
         * @brief 原地翻转 @c *this 。
         * @param[in] axis 翻转轴向
         */
        void FlipInplace(const FlipAxis axis) { static_cast<T *>(this)->FlipInplace(axis); }
        /**
         * @brief 以 @c *this 为源，将翻转结果写入 @p dest （不修改 @c *this ）。
         * @tparam DestCtx 目标上下文
         * @param[out] dest 目标上下文
         * @param[in] axis 翻转轴向
         */
        template <typename DestCtx>
        void Flip(DestCtx &dest, const FlipAxis axis) const
        {
            static_cast<const T *>(this)->Flip(dest, axis);
        }
    };

    /** @brief 上下文是否继承 @c IFlippable 。 */
    template <typename Ctx>
    concept Flippable = std::derived_from<Ctx, IFlippable<Ctx>>;

    /**
     * @brief 可 90° 旋转上下文（@c Rotate90/@c Rotate90(dest) 为 const；仅 Inplace 改自身；异源见派生 @c Rotate90Inplace(src)）。
     * @tparam T 派生上下文
     */
    template <typename T>
    struct IRotate90able
    {
        /**
         * @brief 以 @c *this 为源旋转，返回新上下文（不修改 @c *this ）。
         * @param[in] dir 旋转方向
         * @return 新上下文
         */
        [[nodiscard]] T Rotate90(const Rotate90Dir dir) const { return static_cast<const T *>(this)->Rotate90(dir); }
        /**
         * @brief 原地旋转 @c *this 。
         * @param[in] dir 旋转方向
         */
        void Rotate90Inplace(const Rotate90Dir dir) { static_cast<T *>(this)->Rotate90Inplace(dir); }
        /**
         * @brief 以 @c *this 为源，将旋转结果写入 @p dest （不修改 @c *this ）。
         * @tparam DestCtx 目标上下文
         * @param[out] dest 目标上下文
         * @param[in] dir 旋转方向
         */
        template <typename DestCtx>
        void Rotate90(DestCtx &dest, const Rotate90Dir dir) const
        {
            static_cast<const T *>(this)->Rotate90(dest, dir);
        }
    };

    /** @brief 上下文是否继承 @c IRotate90able 。 */
    template <typename Ctx>
    concept Rotate90able = std::derived_from<Ctx, IRotate90able<Ctx>>;

    /**
     * @brief 可高斯模糊上下文（@c GaussianBlur/@c GaussianBlur(dest) 为 const；仅 Inplace 改自身；异源见派生 @c GaussianBlurInplace(src)）。
     * @tparam T 派生上下文
     */
    template <typename T>
    struct IGaussianBlurrable
    {
        /**
         * @brief 以 @c *this 为源做高斯模糊，返回新上下文（不修改 @c *this ）。
         * @return 新上下文
         */
        [[nodiscard]] T GaussianBlur() const { return static_cast<const T *>(this)->GaussianBlur(); }
        /** @brief 原地对 @c *this 做高斯模糊。 */
        void GaussianBlurInplace() { static_cast<T *>(this)->GaussianBlurInplace(); }
        /**
         * @brief 以 @c *this 为源，将模糊结果写入 @p dest （不修改 @c *this ）。
         * @tparam DestCtx 目标上下文
         * @param[out] dest 目标上下文
         */
        template <typename DestCtx>
        void GaussianBlur(DestCtx &dest) const
        {
            static_cast<const T *>(this)->GaussianBlur(dest);
        }
    };

    /** @brief 上下文是否继承 @c IGaussianBlurrable 。 */
    template <typename Ctx>
    concept GaussianBlurrable = std::derived_from<Ctx, IGaussianBlurrable<Ctx>>;

    /** @brief 连续像素缓冲上下文（可包装为平面引擎输入）。 */
    template <typename Ctx>
    concept ContinuousBufferContext = requires(const Ctx &ctx) {
        { ctx.DataBytes() } -> std::convertible_to<const std::uint8_t *>;
        { ctx.Linesize() } -> std::convertible_to<size_t>;
        { ctx.Width() } -> std::convertible_to<size_t>;
        { ctx.Height() } -> std::convertible_to<size_t>;
    };

    /**
     * @brief 离散像素上下文（无连续 @c Data() 缓冲要求）。
     * @tparam T 派生上下文
     * @tparam Type 像素类型
     */
    template <typename T, typename Type>
    struct IDiscreteImageContext
    {
        /** @brief 图像宽度（像素）。 @return 见 @brief 。 */
        [[nodiscard]] size_t Width() const { return static_cast<const T *>(this)->Width(); }
        /** @brief 图像高度（像素）。 @return 见 @brief 。 */
        [[nodiscard]] size_t Height() const { return static_cast<const T *>(this)->Height(); }
        /** @brief 像素总数（通常 @c Width()*Height() ）。 @return 见 @brief 。 */
        [[nodiscard]] size_t Count() const { return static_cast<const T *>(this)->Count(); }
        /** @brief 是否无有效图像数据。 @return 见 @brief 。 */
        [[nodiscard]] bool Empty() const { return static_cast<const T *>(this)->Empty(); }

        /** @brief 只读加载侧信息（@c LoadInfo ）。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) GetInfo() const { return static_cast<const T *>(this)->GetInfo(); }
        /** @brief 可写加载侧信息。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) GetInfo() { return static_cast<T *>(this)->GetInfo(); }
        /** @brief 只读保存参数（@c SaveParam ）。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) GetParam() const { return static_cast<const T *>(this)->GetParam(); }
        /** @brief 可写保存参数。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) GetParam() { return static_cast<T *>(this)->GetParam(); }

        /**
         * @brief 读取 @p row 行 @p col 列像素。
         * @param[in] row 行索引（0 起）
         * @param[in] col 列索引（0 起）
         * @return 像素值或代理引用（由派生类决定）
         */
        [[nodiscard]] decltype(auto) At(const size_t row, const size_t col) const { return static_cast<const T *>(this)->At(row, col); }
        /**
         * @brief 写入指定位置像素。
         * @param[in] row 行索引
         * @param[in] col 列索引
         * @param[in] pix 像素值
         * @return 派生上下文引用（链式调用）
         */
        T &Set(const size_t row, const size_t col, const Type &pix) { return static_cast<T *>(this)->Set(row, col, pix); }

        /** @brief 逐像素遍历起始。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) begin() { return static_cast<T *>(this)->begin(); }
        /** @brief 只读逐像素遍历起始。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) begin() const { return static_cast<const T *>(this)->begin(); }
        /** @brief 逐像素遍历结束。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) end() { return static_cast<T *>(this)->end(); }
        /** @brief 只读逐像素遍历结束。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) end() const { return static_cast<const T *>(this)->end(); }
    };

    namespace Detail
    {
        template <typename Type, bool C = true>
        struct RawPtr
        {
            using Value = const std::uint8_t *;
        };
        template <typename Type>
        struct RawPtr<Type, false>
        {
            using Value = std::uint8_t *;
        };

        template <typename Type, bool C = true>
        struct PixPtr
        {
            using Value = const Type *;
        };
        template <typename Type>
        struct PixPtr<Type, false>
        {
            using Value = Type *;
        };

        template <typename Type, bool C = true>
        struct Ref
        {
            using Value = const Type &;
        };
        template <typename Type>
        struct Ref<Type, false>
        {
            using Value = Type &;
        };
    }

    /**
     * @brief 连续缓冲图像上下文；@c At / @c Set 按 @c Linesize 字节寻址。
     * @tparam T 派生上下文
     * @tparam Type 像素类型
     */
    template <typename T, typename Type>
    struct IImageContext
    {
        /** @brief 图像宽度（像素）。 @return 见 @brief 。 */
        [[nodiscard]] size_t Width() const { return static_cast<const T *>(this)->Width(); }
        /** @brief 图像高度（像素）。 @return 见 @brief 。 */
        [[nodiscard]] size_t Height() const { return static_cast<const T *>(this)->Height(); }
        /** @brief 像素总数。 @return 见 @brief 。 */
        [[nodiscard]] size_t Count() const { return static_cast<const T *>(this)->Count(); }
        /** @brief 是否无有效缓冲。 @return 见 @brief 。 */
        [[nodiscard]] bool Empty() const { return static_cast<const T *>(this)->Empty(); }

        /** @brief 后端原生对象（只读，类型因后端而异）。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) Raw() const { return static_cast<const T *>(this)->Raw(); }
        /** @brief 后端原生对象（可写）。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) Raw() { return static_cast<T *>(this)->Raw(); }

        /** @brief 像素区起始字节指针（只读）。 @return 见 @brief 。 */
        [[nodiscard]] const std::uint8_t *DataBytes() const { return static_cast<const T *>(this)->DataBytes(); }
        /** @brief 像素区起始字节指针（可写）。 @return 见 @brief 。 */
        [[nodiscard]] std::uint8_t *DataBytes() { return static_cast<T *>(this)->DataBytes(); }

        /**
         * @brief 像素缓冲指针；默认像素类型 @c Type ，可 @c Data&lt;uint8_t&gt;() / @c Data&lt;float&gt;() 等。
         * @note 派生类实现 @c DataBytes() 。
         */
        template <typename U = Type>
        /** @brief 只读像素缓冲指针；默认 @c Type 。 @return 见 @brief 。 */
        [[nodiscard]] const U *Data() const
        {
            return reinterpret_cast<const U *>(DataBytes());
        }
        /**
         * @brief 像素缓冲指针（可写）；默认像素类型 @c Type 。
         * @return 可写指针
         */
        template <typename U = Type>
        [[nodiscard]] U *Data()
        {
            return reinterpret_cast<U *>(DataBytes());
        }

        /**
         * @brief 第 @p i 行起始（字节 stride），再按 @tparam U 解释；默认 @c Type 。
         * @param[in] i 行索引
         * @return 行首指针
         */
        template <typename U = Type>
        [[nodiscard]] const U *Line(const size_t i) const
        {
            return reinterpret_cast<const U *>(DataBytes() + i * Linesize());
        }
        /**
         * @brief 第 @p i 行起始（可写）。
         * @param[in] i 行索引
         * @return 行首指针
         */
        template <typename U = Type>
        [[nodiscard]] U *Line(const size_t i)
        {
            return reinterpret_cast<U *>(DataBytes() + i * Linesize());
        }

        /** @brief 像素区总字节数（含行填充时含 padding）。 @return 见 @brief 。 */
        [[nodiscard]] size_t Size() const { return static_cast<const T *>(this)->Size(); }
        /** @brief 单行字节跨度（@c stride ）。 @return 见 @brief 。 */
        [[nodiscard]] size_t Linesize() const { return static_cast<const T *>(this)->Linesize(); }

        /**
         * @brief 按行列读取像素（经 @c FromMemory 解码）。
         * @param[in] row 行索引
         * @param[in] col 列索引
         * @return 解码后的 @c Type 值
         */
        [[nodiscard]] Type At(const size_t row, const size_t col) const
        {
            const auto *p = DataBytes() + row * Linesize() + col * Type::ColorSize();
            Type res{};
            Type::FromMemory(p, res);
            return res;
        }

        /**
         * @brief 按行列写入像素（经 @c ToMemory 编码）。
         * @param[in] row 行索引
         * @param[in] col 列索引
         * @param[in] pix 像素值
         * @return 派生上下文引用
         */
        T &Set(const size_t row, const size_t col, const Type &pix)
        {
            auto *p = DataBytes() + row * Linesize() + col * Type::ColorSize();
            Type::ToMemory(p, pix);
            return *static_cast<T *>(this);
        }

        /** @brief 按行优先遍历连续缓冲的随机访问迭代器。 @return 见 @brief 。 */
        template <bool Const = false>
        class iterator
        {
            constexpr static size_t Nop()
            {
                return ~0ULL;
            }

            struct Context
            {
                typename Detail::RawPtr<Type, Const>::Value Ptr = nullptr;
                size_t Width = 0;
                size_t Height = 0;
                size_t Linesize = 0;
                size_t CIdx = Nop();
                size_t RIdx = Nop();
            } ctx;

        public:
            using iterator_category = std::random_access_iterator_tag; /**< 随机访问迭代器。 */
            using value_type = Type; /**< 像素类型。 */
            using difference_type = std::int64_t; /**< 迭代器差。 */
            using pointer = typename Detail::RawPtr<Type, Const>::Value; /**< 指针类型。 */ /**< 指针类型。 */
            using reference = typename Detail::Ref<Type, Const>::Value; /**< 引用类型。 */ /**< 引用类型。 */

            /** @brief 默认构造空迭代器（与 @c end() 等价）。 */
            iterator() {}

            /**
             * @brief 从像素区构造迭代器。
             * @param[in] ptr 像素区起始
             * @param[in] width 宽度
             * @param[in] height 高度
             * @param[in] linesize 行跨度
             */
            iterator(
                typename Detail::RawPtr<Type, Const>::Value ptr,
                const size_t width,
                const size_t height,
                const size_t linesize)
            {
                if (ptr)
                {
                    ctx.Ptr = ptr;
                    ctx.Width = width;
                    ctx.Height = height;
                    ctx.Linesize = linesize;
                    ctx.CIdx = 0;
                    ctx.RIdx = 0;
                }
            }

            /** @brief 前进一个像素。 @return *this */
            iterator &operator++()
            {
                ++ctx.CIdx;

                if (ctx.CIdx >= ctx.Width)
                {
                    ctx.CIdx = 0;
                    ++ctx.RIdx;
                }

                if (ctx.RIdx >= ctx.Height)
                {
                    ctx.RIdx = Nop();
                    ctx.CIdx = Nop();
                }

                return *this;
            }

            /** @brief 相等比较。 @param[in] other 另一迭代器 @return 位置是否相同 */
            bool operator==(iterator other) const { return ctx.RIdx == other.ctx.RIdx && ctx.CIdx == other.ctx.CIdx; }
            /** @brief 不等比较。 @param[in] other 另一迭代器 @return 位置是否不同 */
            bool operator!=(iterator other) const { return !(*this == other); }
            /** @brief 行优先小于比较。 @param[in] other 另一迭代器 @return 本位置是否在前 */
            bool operator<(iterator other) const
            {
                return ctx.RIdx < other.ctx.RIdx || (ctx.RIdx == other.ctx.RIdx && ctx.CIdx < other.ctx.CIdx);
            }

            /** @brief 解引用当前像素。 @return 比较或引用结果。 */
            reference operator*()
            {
                auto *bytes = ctx.Ptr + ctx.Linesize * ctx.RIdx + Type::ColorSize() * ctx.CIdx;
                return *reinterpret_cast<typename Detail::PixPtr<Type, Const>::Value>(bytes);
            }
        };

        /** @brief 像素遍历起始（空图返回与 @c end() 相等的迭代器）。 @return 见 @brief 。 */
        [[nodiscard]] iterator<false> begin()
        {
            if (Empty())
                return {};

            return {
                DataBytes(),
                Width(),
                Height(),
                Linesize()};
        }
        /** @brief 只读像素遍历起始。 @return 见 @brief 。 */
        [[nodiscard]] iterator<true> begin() const
        {
            if (Empty())
                return {};

            return {
                DataBytes(),
                Width(),
                Height(),
                Linesize()};
        }
        /** @brief 像素遍历结束。 @return 见 @brief 。 */
        [[nodiscard]] iterator<false> end() { return {}; }
        /** @brief 只读像素遍历结束。 @return 见 @brief 。 */
        [[nodiscard]] iterator<true> end() const { return {}; }
    };

    /**
     * @brief 多帧图像上下文；@c Size() 为帧数，@c At(index) 返回子图。
     * @tparam Impl 派生多图上下文
     * @tparam SubImage 单帧子图类型
     */
    template <typename Impl, typename SubImage>
    struct IMultiImageContext
    {
        /** @brief 单帧子图类型。 @return 见 @brief 。 */
        using SubImageType = SubImage;

        /** @brief 帧/子图数量。 @return 见 @brief 。 */
        [[nodiscard]] size_t Size() const { return static_cast<const Impl *>(this)->Size(); }
        /** @brief 是否无帧。 @return 见 @brief 。 */
        [[nodiscard]] bool Empty() const { return static_cast<const Impl *>(this)->Empty(); }

        /** @brief 后端原生多帧容器（只读）。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) Raw() const { return static_cast<const Impl *>(this)->Raw(); }
        /** @brief 后端原生多帧容器（可写）。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) Raw() { return static_cast<Impl *>(this)->Raw(); }

        /** @brief 只读加载侧信息。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) GetInfo() const { return static_cast<const Impl *>(this)->GetInfo(); }
        /** @brief 可写加载侧信息。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) GetInfo() { return static_cast<Impl *>(this)->GetInfo(); }
        /** @brief 只读保存参数。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) GetParam() const { return static_cast<const Impl *>(this)->GetParam(); }
        /** @brief 可写保存参数。 @return 见 @brief 。 */
        [[nodiscard]] decltype(auto) GetParam() { return static_cast<Impl *>(this)->GetParam(); }

        /**
         * @brief 按索引取得子图视图（可写路径）。
         * @param[in] index 帧索引（0 起）
         * @return 子图上下文（通常按值返回的轻量视图）
         */
        [[nodiscard]] decltype(auto) At(const size_t index)
        {
            return static_cast<Impl *>(this)->At(index);
        }

        /**
         * @brief 按索引取得只读子图视图。
         * @param[in] index 帧索引
         * @return 子图视图
         */
        [[nodiscard]] decltype(auto) At(const size_t index) const
        {
            return static_cast<const Impl *>(this)->At(index);
        }

        /** @brief 按帧索引遍历的随机访问迭代器。 @return 见 @brief 。 */
        class iterator
        {
            Impl *ImplPtr = nullptr;
            size_t Index = 0;

        public:
            using iterator_category = std::random_access_iterator_tag; /**< 随机访问迭代器 */
            using value_type = SubImage; /**< 子图值类型 */
            using difference_type = std::ptrdiff_t; /**< 迭代器差类型 */
            using pointer = void; /**< 无独立指针语义 */
            using reference = decltype(std::declval<Impl &>().At(size_t{})); /**< 解引用为子图视图 */

            /** @brief 默认构造空迭代器。 */
            iterator() = default;
            /**
             * @brief 绑定多帧上下文与帧索引。
             * @param[in] impl 多帧上下文指针
             * @param[in] index 起始帧索引
             */
            iterator(Impl *impl, const size_t index) : ImplPtr(impl), Index(index) {}

            /** @brief 解引用当前帧子图。 @return 子图视图 */
            reference operator*() const { return ImplPtr->At(Index); }

            /** @brief 前进一帧。 @return *this */
            iterator &operator++()
            {
                ++Index;
                return *this;
            }
            /** @brief 前进一帧（后置）。 @return 前进前的副本 */
            iterator operator++(int)
            {
                iterator tmp = *this;
                ++(*this);
                return tmp;
            }
            /** @brief 后退一帧。 @return *this */
            iterator &operator--()
            {
                --Index;
                return *this;
            }
            /** @brief 后退一帧（后置）。 @return 后退前的副本 */
            iterator operator--(int)
            {
                iterator tmp = *this;
                --(*this);
                return tmp;
            }

            /** @brief 按帧偏移前进。 @param[in] n 帧数 @return *this */
            iterator &operator+=(difference_type n)
            {
                Index = static_cast<size_t>(static_cast<difference_type>(Index) + n);
                return *this;
            }
            /** @brief 按帧偏移后退。 @param[in] n 帧数 @return *this */
            iterator &operator-=(difference_type n) { return *this += -n; }
            /** @brief 副本加帧偏移。 @param[in] n 帧数 @return 新迭代器 */
            iterator operator+(difference_type n) const
            {
                iterator tmp = *this;
                return tmp += n;
            }
            /** @brief 副本减帧偏移。 @param[in] n 帧数 @return 新迭代器 */
            iterator operator-(difference_type n) const
            {
                iterator tmp = *this;
                return tmp -= n;
            }
            /** @brief 两迭代器帧索引差。 @param[in] other 另一迭代器 @return 帧数差 */
            difference_type operator-(const iterator &other) const
            {
                return static_cast<difference_type>(Index) - static_cast<difference_type>(other.Index);
            }

            /** @brief 相等比较。 @param[in] other 另一迭代器 @return 是否同容器同索引 */
            bool operator==(const iterator &other) const { return ImplPtr == other.ImplPtr && Index == other.Index; }
            /** @brief 不等比较。 @param[in] other 另一迭代器 @return 是否不同位置 */
            bool operator!=(const iterator &other) const { return !(*this == other); }
            /** @brief 帧索引小于比较。 @param[in] other 另一迭代器 @return 本索引是否更小 */
            bool operator<(const iterator &other) const { return Index < other.Index; }
        };

        /** @brief 子图遍历起始。 @return 见 @brief 。 */
        [[nodiscard]] iterator begin() { return Empty() ? end() : iterator{static_cast<Impl *>(this), 0}; }
        /** @brief 子图遍历结束。 @return 见 @brief 。 */
        [[nodiscard]] iterator end() { return iterator{static_cast<Impl *>(this), Size()}; }
    };
};

