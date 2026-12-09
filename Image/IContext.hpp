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

namespace CuImg
{
    /**
     * @brief 可空白建图的上下文 CRTP 接口（@c Create(width, height)）。
     * @tparam T 派生上下文
     * @note 不支持建图的后端（Ref 等）不应继承本接口；@c Convert 目标需满足 @c Createable 。
     */
    template <typename T>
    struct ICreateable
    {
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
     * @brief 离散像素上下文（无连续 @c Data() 缓冲要求）。
     * @tparam T 派生上下文
     * @tparam Type 像素类型
     */
    template <typename T, typename Type>
    struct IDiscreteImageContext
    {
        void Resize(const size_t width, const size_t height) { static_cast<T *>(this)->Resize(width, height); }

        [[nodiscard]] size_t Width() const { return static_cast<const T *>(this)->Width(); }
        [[nodiscard]] size_t Height() const { return static_cast<const T *>(this)->Height(); }
        [[nodiscard]] size_t Count() const { return static_cast<const T *>(this)->Count(); }
        [[nodiscard]] bool Empty() const { return static_cast<const T *>(this)->Empty(); }

        [[nodiscard]] decltype(auto) GetInfo() const { return static_cast<const T *>(this)->GetInfo(); }
        [[nodiscard]] decltype(auto) GetInfo() { return static_cast<T *>(this)->GetInfo(); }
        [[nodiscard]] decltype(auto) GetParam() const { return static_cast<const T *>(this)->GetParam(); }
        [[nodiscard]] decltype(auto) GetParam() { return static_cast<T *>(this)->GetParam(); }

        [[nodiscard]] decltype(auto) At(const size_t row, const size_t col) const { return static_cast<const T *>(this)->At(row, col); }
        T &Set(const size_t row, const size_t col, const Type &pix) { return static_cast<T *>(this)->Set(row, col, pix); }

        [[nodiscard]] decltype(auto) begin() { return static_cast<T *>(this)->begin(); }
        [[nodiscard]] decltype(auto) begin() const { return static_cast<const T *>(this)->begin(); }
        [[nodiscard]] decltype(auto) end() { return static_cast<T *>(this)->end(); }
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
        [[nodiscard]] size_t Width() const { return static_cast<const T *>(this)->Width(); }
        [[nodiscard]] size_t Height() const { return static_cast<const T *>(this)->Height(); }
        [[nodiscard]] size_t Count() const { return static_cast<const T *>(this)->Count(); }
        [[nodiscard]] bool Empty() const { return static_cast<const T *>(this)->Empty(); }

        [[nodiscard]] decltype(auto) Raw() const { return static_cast<const T *>(this)->Raw(); }
        [[nodiscard]] decltype(auto) Raw() { return static_cast<T *>(this)->Raw(); }

        [[nodiscard]] const std::uint8_t *DataBytes() const { return static_cast<const T *>(this)->DataBytes(); }
        [[nodiscard]] std::uint8_t *DataBytes() { return static_cast<T *>(this)->DataBytes(); }

        /**
         * @brief 像素缓冲指针；默认像素类型 @c Type ，可 @c Data&lt;uint8_t&gt;() / @c Data&lt;float&gt;() 等。
         * @note 派生类实现 @c DataBytes() 。
         */
        template <typename U = Type>
        [[nodiscard]] const U *Data() const
        {
            return reinterpret_cast<const U *>(DataBytes());
        }
        template <typename U = Type>
        [[nodiscard]] U *Data()
        {
            return reinterpret_cast<U *>(DataBytes());
        }

        /** @brief 第 @p i 行起始（字节 stride），再按 @tparam U 解释；默认 @c Type 。 */
        template <typename U = Type>
        [[nodiscard]] const U *Line(const size_t i) const
        {
            return reinterpret_cast<const U *>(DataBytes() + i * Linesize());
        }
        template <typename U = Type>
        [[nodiscard]] U *Line(const size_t i)
        {
            return reinterpret_cast<U *>(DataBytes() + i * Linesize());
        }

        [[nodiscard]] size_t Size() const { return static_cast<const T *>(this)->Size(); }
        [[nodiscard]] size_t Linesize() const { return static_cast<const T *>(this)->Linesize(); }

        [[nodiscard]] Type At(const size_t row, const size_t col) const
        {
            const auto *p = DataBytes() + row * Linesize() + col * Type::ColorSize();
            Type res{};
            Type::FromMemory(p, res);
            return res;
        }

        T &Set(const size_t row, const size_t col, const Type &pix)
        {
            auto *p = DataBytes() + row * Linesize() + col * Type::ColorSize();
            Type::ToMemory(p, pix);
            return *static_cast<T *>(this);
        }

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
            using iterator_category = std::random_access_iterator_tag;
            using value_type = Type;
            using difference_type = std::int64_t;
            using pointer = typename Detail::RawPtr<Type, Const>::Value;
            using reference = typename Detail::Ref<Type, Const>::Value;

            iterator() {}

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

            bool operator==(iterator other) const { return ctx.RIdx == other.ctx.RIdx && ctx.CIdx == other.ctx.CIdx; }
            bool operator!=(iterator other) const { return !(*this == other); }
            bool operator<(iterator other) const
            {
                return ctx.RIdx < other.ctx.RIdx || (ctx.RIdx == other.ctx.RIdx && ctx.CIdx < other.ctx.CIdx);
            }

            reference operator*()
            {
                auto *bytes = ctx.Ptr + ctx.Linesize * ctx.RIdx + Type::ColorSize() * ctx.CIdx;
                return *reinterpret_cast<typename Detail::PixPtr<Type, Const>::Value>(bytes);
            }
        };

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
        [[nodiscard]] iterator<false> end() { return {}; }
        [[nodiscard]] iterator<true> end() const { return {}; }
    };

    /**
     * @brief 外部缓冲引用视图；@c SetSource 不取得所有权。
     * @tparam Pointer 数据指针类型（可 const）
     */
    template <typename Pointer>
    struct IRefContext
    {
        Pointer RefData = nullptr;
        size_t RefWidth = 0;
        size_t RefHeight = 0;
        size_t RefLinesize = 0;

        void SetSource(Pointer data, const size_t width, const size_t height, const size_t linesize)
        {
            RefData = data;
            RefWidth = width;
            RefHeight = height;
            RefLinesize = linesize;
        }
    };

    /**
     * @brief 多帧图像上下文；@c Size() 为帧数，@c At(index) 返回子图。
     * @tparam Impl 派生多图上下文
     * @tparam SubImage 单帧子图类型
     */
    template <typename Impl, typename SubImage>
    struct IMultiImageContext
    {
        using SubImageType = SubImage;

        [[nodiscard]] size_t Size() const { return static_cast<const Impl *>(this)->Size(); }
        [[nodiscard]] bool Empty() const { return static_cast<const Impl *>(this)->Empty(); }

        [[nodiscard]] decltype(auto) Raw() const { return static_cast<const Impl *>(this)->Raw(); }
        [[nodiscard]] decltype(auto) Raw() { return static_cast<Impl *>(this)->Raw(); }

        [[nodiscard]] decltype(auto) GetInfo() const { return static_cast<const Impl *>(this)->GetInfo(); }
        [[nodiscard]] decltype(auto) GetInfo() { return static_cast<Impl *>(this)->GetInfo(); }
        [[nodiscard]] decltype(auto) GetParam() const { return static_cast<const Impl *>(this)->GetParam(); }
        [[nodiscard]] decltype(auto) GetParam() { return static_cast<Impl *>(this)->GetParam(); }

        [[nodiscard]] decltype(auto) At(const size_t index)
        {
            return static_cast<Impl *>(this)->At(index);
        }

        [[nodiscard]] decltype(auto) At(const size_t index) const
        {
            return static_cast<const Impl *>(this)->At(index);
        }

        class iterator
        {
            Impl *ImplPtr = nullptr;
            size_t Index = 0;

        public:
            using iterator_category = std::random_access_iterator_tag;
            using value_type = SubImage;
            using difference_type = std::ptrdiff_t;
            using pointer = void;
            using reference = decltype(std::declval<Impl &>().At(size_t{}));

            iterator() = default;
            iterator(Impl *impl, const size_t index) : ImplPtr(impl), Index(index) {}

            reference operator*() const { return ImplPtr->At(Index); }

            iterator &operator++()
            {
                ++Index;
                return *this;
            }
            iterator operator++(int)
            {
                iterator tmp = *this;
                ++(*this);
                return tmp;
            }
            iterator &operator--()
            {
                --Index;
                return *this;
            }
            iterator operator--(int)
            {
                iterator tmp = *this;
                --(*this);
                return tmp;
            }

            iterator &operator+=(difference_type n)
            {
                Index = static_cast<size_t>(static_cast<difference_type>(Index) + n);
                return *this;
            }
            iterator &operator-=(difference_type n) { return *this += -n; }
            iterator operator+(difference_type n) const
            {
                iterator tmp = *this;
                return tmp += n;
            }
            iterator operator-(difference_type n) const
            {
                iterator tmp = *this;
                return tmp -= n;
            }
            difference_type operator-(const iterator &other) const
            {
                return static_cast<difference_type>(Index) - static_cast<difference_type>(other.Index);
            }

            bool operator==(const iterator &other) const { return ImplPtr == other.ImplPtr && Index == other.Index; }
            bool operator!=(const iterator &other) const { return !(*this == other); }
            bool operator<(const iterator &other) const { return Index < other.Index; }
        };

        [[nodiscard]] iterator begin() { return Empty() ? end() : iterator{static_cast<Impl *>(this), 0}; }
        [[nodiscard]] iterator end() { return iterator{static_cast<Impl *>(this), Size()}; }
    };
};
