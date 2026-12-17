#pragma once

/**
 * @file Color.hpp
 * @brief CuImg 像素颜色类型、内存编解码与通道转换。
 * @note 提供 Gray/RGB/BGR/RGBA/RGBOpacity 等模板，以及 @c CuGray / @c CuRGB / @c CuRGBA 等别名。
 */

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <type_traits>

namespace CuImg
{
    /**
     * @namespace CuImg::Color
     * @brief 像素颜色类型、内存编解码与跨类型转换。
     */
    namespace Color
    {
        /** @brief 颜色类型 CRTP 接口：FromMemory/ToMemory、ColorSize、ComponentCount。 */
        template <typename T>
        struct IColor
        {
            static constexpr bool HasAlpha = false;   /**< 是否含 Alpha 通道 */
            static constexpr bool HasOpacity = false; /**< 是否含 Opacity 通道（GM 语义） */
            static constexpr bool IsGray = false;     /**< 是否为灰度 */

            /**
             * @brief 从内存解码像素（转发至 @c T::FromMemory ）。
             * @param[in] data 源字节指针
             * @param[out] value 输出像素
             * @return 消费的字节数
             */
            static size_t FromMemory(const void *data, T &value)
            {
                return T::FromMemory(data, value);
            }

            /**
             * @brief 将像素编码到内存（转发至 @c T::ToMemory ）。
             * @param[out] data 目标字节区
             * @param[in] value 源像素
             * @return 写入的字节数
             */
            static size_t ToMemory(void *data, const T &value)
            {
                return T::ToMemory(data, value);
            }

            /** @brief 单像素占用字节数。 @return 字节数 */
            static constexpr size_t ColorSize()
            {
                return T::ColorSize();
            }

            /** @brief 通道数。 @return 通道个数 */
            static constexpr size_t ComponentCount()
            {
                return T::ComponentCount();
            }
        };

        /**
         * @brief 单通道灰度像素。
         * @tparam T 分量存储类型（默认 @c uint8_t ）
         */
        template <typename T = uint8_t>
        struct Gray : IColor<Gray<T>>
        {
            using Type = T; /**< 分量存储类型 */
            static constexpr bool IsGray = true; /**< 灰度类型标记 */

            T V = 0; /**< 灰度分量 */

            /** @brief 默认构造（分量置零）。 */
            Gray() = default;
            /**
             * @brief 各通道同值初始化。
             * @param[in] v 灰度值
             */
            Gray(const T v) : V(v) {}
            /**
             * @brief 从单元素数组初始化。
             * @param[in] arr 长度为 1 的分量数组
             */
            Gray(const T (&arr)[1]) : V(arr[0]) {}

            /**
             * @brief 分量静态转换为另一标度类型的灰度。
             * @tparam DstT 目标分量类型
             * @return 转换后的 @c Gray&lt;DstT&gt;
             */
            template <typename DstT>
            Gray<DstT> StaticCast()
            {
                return Gray<DstT>(static_cast<DstT>(V));
            }

            /**
             * @brief 从内存读取灰度值。
             * @param[in] data 源指针（按 @c T 解释）
             * @param[out] value 输出
             * @return @c ColorSize()
             */
            static size_t FromMemory(const void *data, Gray &value)
            {
                const auto *ptr = static_cast<const T *>(data);
                value.V = ptr[0];
                return ColorSize();
            }

            /**
             * @brief 写入灰度值到内存。
             * @param[out] data 目标字节区
             * @param[in] value 源像素
             * @return 写入字节数
             */
            static size_t ToMemory(void *data, const Gray &value)
            {
                auto *ptr = static_cast<T *>(data);
                ptr[0] = value.V;
                return ColorSize();
            }

            /** @brief 通道数（1）。 @return 1 */
            static constexpr size_t ComponentCount()
            {
                return 1;
            }

            /** @brief 单像素字节数。 @return @c sizeof(T) */
            static constexpr size_t ColorSize()
            {
                return sizeof(T) * ComponentCount();
            }
        };

        /**
         * @brief RGB 顺序三通道像素。
         * @tparam T 分量类型（默认 @c uint8_t ）
         */
        template <typename T = uint8_t>
        struct RGB : IColor<RGB<T>>
        {
            using Type = T; /**< 分量存储类型 */

            T R = 0; /**< 红 */
            T G = 0; /**< 绿 */
            T B = 0; /**< 蓝 */

            /** @brief 默认构造（分量置零）。 */
            RGB() = default;
            /** @brief 三通道同值。 @param[in] v R/G/B */
            RGB(const T v) : R(v), G(v), B(v) {}

            /**
             * @brief 指定 R/G/B。
             * @param[in] r 红
             * @param[in] g 绿
             * @param[in] b 蓝
             */
            RGB(const T r, const T g, const T b) : R(r), G(g), B(b) {}

            /** @brief 从长度为 3 的数组初始化。 @param[in] arr R,G,B */
            RGB(const T (&arr)[3]) : R(arr[0]), G(arr[1]), B(arr[2]) {}

            /**
             * @brief 分量静态转换为另一标度类型的 RGB。
             * @tparam DstT 目标分量类型
             * @return @c RGB&lt;DstT&gt;
             */
            template <typename DstT>
            RGB<DstT> StaticCast()
            {
                return ColorRgb<DstT>(static_cast<DstT>(R), static_cast<DstT>(G), static_cast<DstT>(B));
            }

            /**
             * @brief 从内存读取 R,G,B。
             * @param[in] data 源指针
             * @param[out] value 输出像素
             * @return 消费字节数
             */
            static size_t FromMemory(const void *data, RGB &value)
            {
                const auto *ptr = static_cast<const T *>(data);
                value.R = ptr[0];
                value.G = ptr[1];
                value.B = ptr[2];
                return ColorSize();
            }

            /**
             * @brief 写入 R,G,B 到内存。
             * @param[out] data 目标区
             * @param[in] value 源像素
             * @return 写入字节数
             */
            static size_t ToMemory(void *data, const RGB &value)
            {
                auto *ptr = static_cast<T *>(data);
                ptr[0] = value.R;
                ptr[1] = value.G;
                ptr[2] = value.B;
                return ColorSize();
            }

            /** @brief 通道数（3）。 @return 3 */
            static constexpr size_t ComponentCount()
            {
                return 3;
            }

            /** @brief 单像素字节数。 @return @c 3*sizeof(T) */
            static constexpr size_t ColorSize()
            {
                return sizeof(T) * ComponentCount();
            }
        };

        /**
         * @brief BGR 顺序三通道像素（OpenCV 等常用布局）。
         * @tparam T 分量类型
         */
        template <typename T = uint8_t>
        struct BGR : IColor<BGR<T>>
        {
            using Type = T; /**< 分量存储类型 */

            T B = 0; /**< 蓝（内存首字节） */
            T G = 0; /**< 绿 */
            T R = 0; /**< 红 */

            /** @brief 默认构造（分量置零）。 */
            BGR() = default;
            /** @brief 三通道同值。 @param[in] v B/G/R */
            BGR(const T v) : B(v), G(v), R(v) {}

            /**
             * @brief 指定 B/G/R。
             * @param[in] b 蓝
             * @param[in] g 绿
             * @param[in] r 红
             */
            BGR(const T b, const T g, const T r) : B(b), G(g), R(r) {}

            /** @brief 从长度为 3 的数组初始化（B,G,R）。 @param[in] arr 分量数组 */
            BGR(const T (&arr)[3]) : B(arr[0]), G(arr[1]), R(arr[2]) {}

            /**
             * @brief 分量静态转换。
             * @tparam DstT 目标分量类型
             * @return @c BGR&lt;DstT&gt;
             */
            template <typename DstT>
            BGR<DstT> StaticCast()
            {
                return ColorRgb<DstT>(static_cast<DstT>(B), static_cast<DstT>(G), static_cast<DstT>(R));
            }

            /**
             * @brief 从内存按 B,G,R 顺序读取。
             * @param[in] data 源指针
             * @param[out] value 输出像素
             * @return 消费字节数
             */
            static size_t FromMemory(const void *data, BGR &value)
            {
                const auto *ptr = static_cast<const T *>(data);
                value.B = ptr[0];
                value.G = ptr[1];
                value.R = ptr[2];
                return ColorSize();
            }

            /**
             * @brief 按 B,G,R 顺序写入内存。
             * @param[out] data 目标区
             * @param[in] value 源像素
             * @return 写入字节数
             */
            static size_t ToMemory(void *data, const BGR &value)
            {
                auto *ptr = static_cast<T *>(data);
                ptr[0] = value.B;
                ptr[1] = value.G;
                ptr[2] = value.R;
                return ColorSize();
            }

            /** @brief 通道数（3）。 @return 3 */
            static constexpr size_t ComponentCount()
            {
                return 3;
            }

            /** @brief 单像素字节数。 @return @c 3*sizeof(T) */
            static constexpr size_t ColorSize()
            {
                return sizeof(T) * ComponentCount();
            }
        };

        /**
         * @brief RGBA 四通道像素（A 为直线 Alpha）。
         * @tparam T 分量类型
         */
        template <typename T = uint8_t>
        struct RGBA : IColor<RGBA<T>>
        {
            using Type = T; /**< 分量存储类型 */
            static constexpr bool HasAlpha = true; /**< 含 Alpha 通道 */

            T R = 0; /**< 红 */
            T G = 0; /**< 绿 */
            T B = 0; /**< 蓝 */
            T A = std::numeric_limits<T>::max(); /**< Alpha */

            /** @brief 默认构造（分量置零）。 */
            RGBA() = default;
            /** @brief 四通道同值。 @param[in] v R/G/B/A */
            RGBA(const T v) : R(v), G(v), B(v), A(v) {}
            /**
             * @brief RGB 同值并指定 Alpha。
             * @param[in] v R/G/B
             * @param[in] a Alpha
             */
            RGBA(const T v, const T a) : R(v), G(v), B(v), A(a) {}
            /**
             * @brief 指定 R/G/B/A。
             * @param[in] r 红
             * @param[in] g 绿
             * @param[in] b 蓝
             * @param[in] a Alpha
             */
            RGBA(const T r, const T g, const T b, const T a) : R(r), G(g), B(b), A(a) {}
            /** @brief 从长度为 4 的数组初始化。 @param[in] arr R,G,B,A */
            RGBA(const T (&arr)[4]) : R(arr[0]), G(arr[1]), B(arr[2]), A(arr[3]) {}

            /**
             * @brief 分量静态转换。
             * @tparam DstT 目标分量类型
             * @return @c RGBA&lt;DstT&gt;
             */
            template <typename DstT>
            RGBA<DstT> StaticCast()
            {
                return ColorRgba<DstT>(static_cast<DstT>(R), static_cast<DstT>(G), static_cast<DstT>(B), static_cast<DstT>(A));
            }

            /**
             * @brief 从内存读取 R,G,B,A。
             * @param[in] data 源指针
             * @param[out] value 输出像素
             * @return 消费字节数
             */
            static size_t FromMemory(const void *data, RGBA &value)
            {
                const auto *ptr = static_cast<const T *>(data);
                value.R = ptr[0];
                value.G = ptr[1];
                value.B = ptr[2];
                value.A = ptr[3];
                return ColorSize();
            }

            /**
             * @brief 写入 R,G,B,A 到内存。
             * @param[out] data 目标区
             * @param[in] value 源像素
             * @return 写入字节数
             */
            static size_t ToMemory(void *data, const RGBA &value)
            {
                auto *ptr = static_cast<T *>(data);
                ptr[0] = value.R;
                ptr[1] = value.G;
                ptr[2] = value.B;
                ptr[3] = value.A;
                return ColorSize();
            }

            /** @brief 通道数（4）。 @return 4 */
            static constexpr size_t ComponentCount()
            {
                return 4;
            }

            /** @brief 单像素字节数。 @return @c 4*sizeof(T) */
            static constexpr size_t ColorSize()
            {
                return sizeof(T) * ComponentCount();
            }
        };

        /**
         * @brief RGB + Opacity 四通道（GraphicsMagick @c PixelPacket 语义，Opacity 与 Alpha 互补）。
         * @tparam T 分量类型
         */
        template <typename T = uint8_t>
        struct RGBOpacity : IColor<RGBOpacity<T>>
        {
            using Type = T; /**< 分量存储类型 */
            static constexpr bool HasOpacity = true; /**< 含 Opacity 通道（GM 语义） */

            T R = 0;        /**< 红 */
            T G = 0;        /**< 绿 */
            T B = 0;        /**< 蓝 */
            T Opacity = 0;  /**< 不透明度（与 Alpha 反向映射） */

            /** @brief 默认构造（分量置零）。 */
            RGBOpacity() = default;
            /** @brief 四通道同值。 @param[in] v R/G/B/Opacity */
            RGBOpacity(const T v) : R(v), G(v), B(v), Opacity(v) {}
            /**
             * @brief RGB 同值并指定 Opacity。
             * @param[in] v R/G/B
             * @param[in] opacity 不透明度
             */
            RGBOpacity(const T v, const T opacity) : R(v), G(v), B(v), Opacity(opacity) {}
            /**
             * @brief 指定 R/G/B/Opacity。
             * @param[in] r 红
             * @param[in] g 绿
             * @param[in] b 蓝
             * @param[in] opacity 不透明度
             */
            RGBOpacity(const T r, const T g, const T b, const T opacity) : R(r), G(g), B(b), Opacity(opacity) {}
            /** @brief 从长度为 4 的数组初始化。 @param[in] arr R,G,B,Opacity */
            RGBOpacity(const T (&arr)[4]) : R(arr[0]), G(arr[1]), B(arr[2]), Opacity(arr[3]) {}

            /**
             * @brief 分量静态转换。
             * @tparam DstT 目标分量类型
             * @return @c RGBOpacity&lt;DstT&gt;
             */
            template <typename DstT>
            RGBOpacity<DstT> StaticCast()
            {
                return RGBOpacity<DstT>(static_cast<DstT>(R), static_cast<DstT>(G), static_cast<DstT>(B), static_cast<DstT>(Opacity));
            }

            /**
             * @brief 从内存读取 R,G,B,Opacity。
             * @param[in] data 源指针
             * @param[out] value 输出像素
             * @return 消费字节数
             */
            static size_t FromMemory(const void *data, RGBOpacity &value)
            {
                const auto *ptr = static_cast<const T *>(data);
                value.R = ptr[0];
                value.G = ptr[1];
                value.B = ptr[2];
                value.Opacity = ptr[3];
                return ColorSize();
            }

            /**
             * @brief 写入 R,G,B,Opacity 到内存。
             * @param[out] data 目标区
             * @param[in] value 源像素
             * @return 写入字节数
             */
            static size_t ToMemory(void *data, const RGBOpacity &value)
            {
                auto *ptr = static_cast<T *>(data);
                ptr[0] = value.R;
                ptr[1] = value.G;
                ptr[2] = value.B;
                ptr[3] = value.Opacity;
                return ColorSize();
            }

            /** @brief 通道数（4）。 @return 4 */
            static constexpr size_t ComponentCount()
            {
                return 4;
            }

            /** @brief 单像素字节数。 @return @c 4*sizeof(T) */
            static constexpr size_t ColorSize()
            {
                return sizeof(T) * ComponentCount();
            }
        };
    }

    using CuGray = Color::Gray<uint8_t>;       /**< 8 位灰度 */
    using CuGray16 = Color::Gray<uint16_t>;    /**< 16 位灰度 */
    using CuRGB = Color::RGB<uint8_t>;         /**< 8 位 RGB */
    using CuRGB16 = Color::RGB<uint16_t>;      /**< 16 位 RGB */
    using CuRGB32f = Color::RGB<float>;        /**< 32 位浮点 RGB */
    using CuRGBA = Color::RGBA<uint8_t>;       /**< 8 位 RGBA */
    using CuRGBA16 = Color::RGBA<uint16_t>;    /**< 16 位 RGBA */
    using CuBGR = Color::BGR<uint8_t>;         /**< 8 位 BGR */
    using CuRGBOpacity = Color::RGBOpacity<uint8_t>;     /**< 8 位 RGB+Opacity（GM） */
    using CuRGBOpacity16 = Color::RGBOpacity<uint16_t>; /**< 16 位 RGB+Opacity（GM） */

    namespace Color
    {
        /** @brief 读取像素类型上的 @c HasAlpha / @c HasOpacity / @c IsGray。 */
        template <typename T>
        inline constexpr bool HasAlpha = T::HasAlpha;
        /** @brief @p T 是否含 Opacity 通道（转发 @c T::HasOpacity ）。 */
        template <typename T>
        inline constexpr bool HasOpacity = T::HasOpacity;
        /** @brief @p T 是否为灰度像素（转发 @c T::IsGray ）。 */
        template <typename T>
        inline constexpr bool IsGray = T::IsGray;

        /** @brief 编码域 RGB→灰度亮度系数；默认 Rec.709 / sRGB。 */
        struct LumaCoefficients
        {
            double R = 0.2126; /**< [in] 红通道亮度权重 */
            double G = 0.7152; /**< [in] 绿通道亮度权重 */
            double B = 0.0722; /**< [in] 蓝通道亮度权重 */
        };

        inline constexpr LumaCoefficients DefaultLumaCoefficients{};

        /** @brief 像素类型转换函子。同类型赋值；跨类型由按目标类型的偏特化处理。 */
        template <typename Src, typename Dest>
        struct Converter
        {
            /**
             * @brief 将 @p src 转换并写入 @p dest。
             * @param[in] src 源像素
             * @param[out] dest 目标像素
             */
            void operator()(const Src &src, Dest &dest) const
            {
                dest = src;
            }
        };

        namespace Detail
        {
            template <typename Dest, typename Src>
            Dest ConvertUIntRange(const Src val)
            {
                static_assert(std::numeric_limits<Src>::min() == 0);
                static_assert(std::numeric_limits<Dest>::min() == 0);

                if constexpr (std::is_same_v<Src, Dest>)
                    return val;

                return static_cast<Dest>(static_cast<std::uint64_t>(val) * std::numeric_limits<Dest>::max() /
                                          std::numeric_limits<Src>::max());
            }

            template <typename T>
            T ReverseOpacityAlpha(const T opacity)
            {
                return std::numeric_limits<T>::max() - opacity;
            }

            template <typename Dest, typename Src>
            Dest MapComponent(const Src val)
            {
                if constexpr (std::is_same_v<Src, Dest>)
                    return val;
                else if constexpr (std::is_integral_v<Src> && std::is_integral_v<Dest>)
                    return ConvertUIntRange<Dest>(val);
                else if constexpr (std::is_floating_point_v<Dest> && std::is_integral_v<Src>)
                    return static_cast<Dest>(static_cast<double>(val) / static_cast<double>(std::numeric_limits<Src>::max()));
                else if constexpr (std::is_integral_v<Dest> && std::is_floating_point_v<Src>)
                {
                    const double x = std::clamp(static_cast<double>(val), 0.0, 1.0);
                    return static_cast<Dest>(std::llround(x * static_cast<double>(std::numeric_limits<Dest>::max())));
                }
                else
                    return static_cast<Dest>(val);
            }

            template <typename Comp>
            double ToUnit(const Comp val)
            {
                if constexpr (std::is_floating_point_v<Comp>)
                    return static_cast<double>(val);
                else
                    return static_cast<double>(val) / static_cast<double>(std::numeric_limits<Comp>::max());
            }

            template <typename Comp>
            Comp FromUnit(const double val)
            {
                if constexpr (std::is_floating_point_v<Comp>)
                    return static_cast<Comp>(val);
                else
                {
                    const double x = std::clamp(val, 0.0, 1.0);
                    return static_cast<Comp>(std::llround(x * static_cast<double>(std::numeric_limits<Comp>::max())));
                }
            }

            template <typename Comp>
            Comp BlendOver(const Comp src, const Comp alpha, const Comp bg)
            {
                const Comp max = std::numeric_limits<Comp>::max();
                if (alpha == max)
                    return src;
                if constexpr (sizeof(Comp) == 1)
                    return static_cast<Comp>(src * alpha / max + bg * (max - alpha) / max);
                else
                {
                    const auto wideMax = static_cast<std::uint64_t>(max);
                    return static_cast<Comp>((static_cast<std::uint64_t>(src) * alpha +
                                               static_cast<std::uint64_t>(bg) * (wideMax - alpha)) /
                                              wideMax);
                }
            }

            template <typename DestComp, typename Src>
            DestComp StraightAlpha(const Src &src)
            {
                if constexpr (HasAlpha<Src>)
                    return MapComponent<DestComp>(src.A);
                else if constexpr (HasOpacity<Src>)
                    return MapComponent<DestComp>(ReverseOpacityAlpha(src.Opacity));
                else if constexpr (std::is_floating_point_v<DestComp>)
                    return DestComp{1};
                else
                    return std::numeric_limits<DestComp>::max();
            }

            template <typename Src>
            void DecodeUnit(const Src &src, double &r, double &g, double &b, double &a)
            {
                if constexpr (IsGray<Src>)
                    r = g = b = ToUnit(src.V);
                else
                {
                    r = ToUnit(src.R);
                    g = ToUnit(src.G);
                    b = ToUnit(src.B);
                }
                if constexpr (HasAlpha<Src>)
                    a = ToUnit(src.A);
                else if constexpr (HasOpacity<Src>)
                    a = 1.0 - ToUnit(src.Opacity);
                else
                    a = 1.0;
            }

            template <typename Dest>
            void BackgroundUnit(const Dest &bg, double &r, double &g, double &b)
            {
                if constexpr (IsGray<Dest>)
                    r = g = b = ToUnit(bg.V);
                else
                {
                    r = ToUnit(bg.R);
                    g = ToUnit(bg.G);
                    b = ToUnit(bg.B);
                }
            }

            template <typename Src, typename Dest>
            void ConvertColor(const Src &src, Dest &dest, const Dest &background,
                              const LumaCoefficients &luma = DefaultLumaCoefficients)
            {
                using DC = typename Dest::Type;
                using SC = typename Src::Type;

                if constexpr (std::is_same_v<Src, Dest>)
                {
                    dest = src;
                }
                else if constexpr (IsGray<Src> && IsGray<Dest>)
                {
                    dest.V = MapComponent<DC>(src.V);
                }
                else if constexpr (std::is_floating_point_v<SC> || std::is_floating_point_v<DC> || IsGray<Dest>)
                {
                    double r = 0;
                    double g = 0;
                    double b = 0;
                    double a = 1;
                    DecodeUnit(src, r, g, b, a);
                    if constexpr (!HasAlpha<Dest> && !HasOpacity<Dest>)
                    {
                        double br = 1;
                        double bg = 1;
                        double bb = 1;
                        BackgroundUnit(background, br, bg, bb);
                        r = r * a + br * (1.0 - a);
                        g = g * a + bg * (1.0 - a);
                        b = b * a + bb * (1.0 - a);
                    }
                    if constexpr (IsGray<Dest>)
                    {
                        dest.V = FromUnit<DC>(luma.R * r + luma.G * g + luma.B * b);
                    }
                    else
                    {
                        dest.R = FromUnit<DC>(r);
                        dest.G = FromUnit<DC>(g);
                        dest.B = FromUnit<DC>(b);
                        if constexpr (HasAlpha<Dest>)
                            dest.A = FromUnit<DC>(a);
                        else if constexpr (HasOpacity<Dest>)
                            dest.Opacity = FromUnit<DC>(1.0 - a);
                    }
                }
                else
                {
                    DC r{};
                    DC g{};
                    DC b{};
                    if constexpr (IsGray<Src>)
                        r = g = b = MapComponent<DC>(src.V);
                    else
                    {
                        r = MapComponent<DC>(src.R);
                        g = MapComponent<DC>(src.G);
                        b = MapComponent<DC>(src.B);
                    }
                    const DC alpha = StraightAlpha<DC>(src);
                    if constexpr (!HasAlpha<Dest> && !HasOpacity<Dest>)
                    {
                        r = BlendOver(r, alpha, background.R);
                        g = BlendOver(g, alpha, background.G);
                        b = BlendOver(b, alpha, background.B);
                    }
                    dest.R = r;
                    dest.G = g;
                    dest.B = b;
                    if constexpr (HasAlpha<Dest>)
                        dest.A = alpha;
                    else if constexpr (HasOpacity<Dest>)
                        dest.Opacity = ReverseOpacityAlpha(alpha);
                }
            }
        }

/** @def CuImg__MakeConverterBg
 *  @brief 生成带可配置背景色的 @c Converter 偏特化（RGB/BGR 等叠底用）。
 *  @hideinitializer
 */
#define CuImg__MakeConverterBg(Dest, ...)                                                \
    template <typename SrcT>                                                             \
    struct Converter<SrcT, Dest>                                                         \
    {                                                                                    \
        Dest BackgroundColor = __VA_ARGS__;                                              \
        void operator()(const SrcT &src, Dest &dest) const                               \
        {                                                                                \
            Detail::ConvertColor(src, dest, BackgroundColor);                            \
        }                                                                                \
    };

/** @def CuImg__MakeConverterGray
 *  @brief 生成灰度目标 @c Converter 偏特化（可调亮度系数与背景灰度）。
 *  @hideinitializer
 */
#define CuImg__MakeConverterGray(Dest, ...)                                              \
    template <typename SrcT>                                                             \
    struct Converter<SrcT, Dest>                                                         \
    {                                                                                    \
        Dest BackgroundColor = __VA_ARGS__;                                              \
        LumaCoefficients Luma = DefaultLumaCoefficients;                                 \
        void operator()(const SrcT &src, Dest &dest) const                               \
        {                                                                                \
            Detail::ConvertColor(src, dest, BackgroundColor, Luma);                      \
        }                                                                                \
    };

/** @def CuImg__MakeConverter
 *  @brief 生成使用默认背景的 @c Converter 偏特化。
 *  @hideinitializer
 */
#define CuImg__MakeConverter(Dest)                                                       \
    template <typename SrcT>                                                             \
    struct Converter<SrcT, Dest>                                                         \
    {                                                                                    \
        void operator()(const SrcT &src, Dest &dest) const                               \
        {                                                                                \
            Detail::ConvertColor(src, dest, Dest{});                                     \
        }                                                                                \
    };

        /** @cond CuImgConverterMacros */
        CuImg__MakeConverterGray(CuGray, CuGray(255))
        CuImg__MakeConverterGray(CuGray16, CuGray16(65535))
        CuImg__MakeConverterBg(CuRGB, CuRGB(255, 255, 255))
        CuImg__MakeConverterBg(CuRGB16, CuRGB16(65535, 65535, 65535))
        CuImg__MakeConverterBg(CuRGB32f, CuRGB32f(1.f, 1.f, 1.f))
        CuImg__MakeConverterBg(CuBGR, CuBGR(255, 255, 255))
        CuImg__MakeConverter(CuRGBA)
        CuImg__MakeConverter(CuRGBA16)
        CuImg__MakeConverter(CuRGBOpacity)
        CuImg__MakeConverter(CuRGBOpacity16)
        /** @endcond */

#define CuImg__MakeConvertTo(c)                                                          \
    /** @brief 将源像素转为对应 Cu 颜色类型并返回。 */                                      \
    template <typename T>                                                                \
    Cu##c ConvertTo##c(const T &src, Converter<T, Cu##c> &&conv = Converter<T, Cu##c>{}) \
    {                                                                                    \
        Cu##c ret{};                                                                     \
        conv(src, ret);                                                                  \
        return ret;                                                                      \
    }

        /** @cond CuImgConverterMacros */
        CuImg__MakeConvertTo(Gray);
        CuImg__MakeConvertTo(Gray16);
        CuImg__MakeConvertTo(RGB);
        CuImg__MakeConvertTo(RGB16);
        CuImg__MakeConvertTo(RGB32f);
        CuImg__MakeConvertTo(RGBA);
        CuImg__MakeConvertTo(RGBA16);
        CuImg__MakeConvertTo(BGR);
        CuImg__MakeConvertTo(RGBOpacity);
        CuImg__MakeConvertTo(RGBOpacity16);
        /** @endcond */
    }
}

/** @namespace CuColor
 *  @brief @c CuImg::Color 命名空间别名。
 */
namespace CuColor = CuImg::Color;
