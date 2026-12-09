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
    namespace Color
    {
        /** @brief 颜色类型 CRTP 接口：FromMemory/ToMemory、ColorSize、ComponentCount。 */
        template <typename T>
        struct IColor
        {
            static constexpr bool HasAlpha = false;
            static constexpr bool HasOpacity = false;
            static constexpr bool IsGray = false;

            static size_t FromMemory(const void *data, T &value)
            {
                return T::FromMemory(data, value);
            }

            static size_t ToMemory(void *data, const T &value)
            {
                return T::ToMemory(data, value);
            }

            static constexpr size_t ColorSize()
            {
                return T::ColorSize();
            }

            static constexpr size_t ComponentCount()
            {
                return T::ComponentCount();
            }
        };

        template <typename T = uint8_t>
        struct Gray : IColor<Gray<T>>
        {
            using Type = T;
            static constexpr bool IsGray = true;

            T V = 0;

            Gray() = default;
            Gray(const T v) : V(v) {}
            Gray(const T (&arr)[1]) : V(arr[0]) {}

            template <typename DstT>
            Gray<DstT> StaticCast()
            {
                return Gray<DstT>(static_cast<DstT>(V));
            }

            static size_t FromMemory(const void *data, Gray &value)
            {
                const auto *ptr = static_cast<const T *>(data);
                value.V = ptr[0];
                return ColorSize();
            }

            static size_t ToMemory(void *data, const Gray &value)
            {
                auto *ptr = static_cast<T *>(data);
                ptr[0] = value.V;
                return ColorSize();
            }

            static constexpr size_t ComponentCount()
            {
                return 1;
            }

            static constexpr size_t ColorSize()
            {
                return sizeof(T) * ComponentCount();
            }
        };

        template <typename T = uint8_t>
        struct RGB : IColor<RGB<T>>
        {
            using Type = T;

            T R = 0;
            T G = 0;
            T B = 0;

            RGB() = default;
            RGB(const T v) : R(v), G(v), B(v) {}

            RGB(const T r, const T g, const T b) : R(r), G(g), B(b) {}

            RGB(const T (&arr)[3]) : R(arr[0]), G(arr[1]), B(arr[2]) {}

            template <typename DstT>
            RGB<DstT> StaticCast()
            {
                return ColorRgb<DstT>(static_cast<DstT>(R), static_cast<DstT>(G), static_cast<DstT>(B));
            }

            static size_t FromMemory(const void *data, RGB &value)
            {
                const auto *ptr = static_cast<const T *>(data);
                value.R = ptr[0];
                value.G = ptr[1];
                value.B = ptr[2];
                return ColorSize();
            }

            static size_t ToMemory(void *data, const RGB &value)
            {
                auto *ptr = static_cast<T *>(data);
                ptr[0] = value.R;
                ptr[1] = value.G;
                ptr[2] = value.B;
                return ColorSize();
            }

            static constexpr size_t ComponentCount()
            {
                return 3;
            }

            static constexpr size_t ColorSize()
            {
                return sizeof(T) * ComponentCount();
            }
        };

        template <typename T = uint8_t>
        struct BGR : IColor<BGR<T>>
        {
            using Type = T;

            T B = 0;
            T G = 0;
            T R = 0;

            BGR() = default;
            BGR(const T v) : B(v), G(v), R(v) {}

            BGR(const T b, const T g, const T r) : B(b), G(g), R(r) {}

            BGR(const T (&arr)[3]) : B(arr[0]), G(arr[1]), R(arr[2]) {}

            template <typename DstT>
            BGR<DstT> StaticCast()
            {
                return ColorRgb<DstT>(static_cast<DstT>(B), static_cast<DstT>(G), static_cast<DstT>(R));
            }

            static size_t FromMemory(const void *data, BGR &value)
            {
                const auto *ptr = static_cast<const T *>(data);
                value.B = ptr[0];
                value.G = ptr[1];
                value.R = ptr[2];
                return ColorSize();
            }

            static size_t ToMemory(void *data, const BGR &value)
            {
                auto *ptr = static_cast<T *>(data);
                ptr[0] = value.B;
                ptr[1] = value.G;
                ptr[2] = value.R;
                return ColorSize();
            }

            static constexpr size_t ComponentCount()
            {
                return 3;
            }

            static constexpr size_t ColorSize()
            {
                return sizeof(T) * ComponentCount();
            }
        };

        template <typename T = uint8_t>
        struct RGBA : IColor<RGBA<T>>
        {
            using Type = T;
            static constexpr bool HasAlpha = true;

            T R = 0;
            T G = 0;
            T B = 0;
            T A = std::numeric_limits<T>::max();

            RGBA() = default;
            RGBA(const T v) : R(v), G(v), B(v), A(v) {}
            RGBA(const T v, const T a) : R(v), G(v), B(v), A(a) {}
            RGBA(const T r, const T g, const T b, const T a) : R(r), G(g), B(b), A(a) {}
            RGBA(const T (&arr)[4]) : R(arr[0]), G(arr[1]), B(arr[2]), A(arr[3]) {}

            template <typename DstT>
            RGBA<DstT> StaticCast()
            {
                return ColorRgba<DstT>(static_cast<DstT>(R), static_cast<DstT>(G), static_cast<DstT>(B), static_cast<DstT>(A));
            }

            static size_t FromMemory(const void *data, RGBA &value)
            {
                const auto *ptr = static_cast<const T *>(data);
                value.R = ptr[0];
                value.G = ptr[1];
                value.B = ptr[2];
                value.A = ptr[3];
                return ColorSize();
            }

            static size_t ToMemory(void *data, const RGBA &value)
            {
                auto *ptr = static_cast<T *>(data);
                ptr[0] = value.R;
                ptr[1] = value.G;
                ptr[2] = value.B;
                ptr[3] = value.A;
                return ColorSize();
            }

            static constexpr size_t ComponentCount()
            {
                return 4;
            }

            static constexpr size_t ColorSize()
            {
                return sizeof(T) * ComponentCount();
            }
        };

        template <typename T = uint8_t>
        struct RGBOpacity : IColor<RGBOpacity<T>>
        {
            using Type = T;
            static constexpr bool HasOpacity = true;

            T R = 0;
            T G = 0;
            T B = 0;
            T Opacity = 0;

            RGBOpacity() = default;
            RGBOpacity(const T v) : R(v), G(v), B(v), Opacity(v) {}
            RGBOpacity(const T v, const T opacity) : R(v), G(v), B(v), Opacity(opacity) {}
            RGBOpacity(const T r, const T g, const T b, const T opacity) : R(r), G(g), B(b), Opacity(opacity) {}
            RGBOpacity(const T (&arr)[4]) : R(arr[0]), G(arr[1]), B(arr[2]), Opacity(arr[3]) {}

            template <typename DstT>
            RGBOpacity<DstT> StaticCast()
            {
                return RGBOpacity<DstT>(static_cast<DstT>(R), static_cast<DstT>(G), static_cast<DstT>(B), static_cast<DstT>(Opacity));
            }

            static size_t FromMemory(const void *data, RGBOpacity &value)
            {
                const auto *ptr = static_cast<const T *>(data);
                value.R = ptr[0];
                value.G = ptr[1];
                value.B = ptr[2];
                value.Opacity = ptr[3];
                return ColorSize();
            }

            static size_t ToMemory(void *data, const RGBOpacity &value)
            {
                auto *ptr = static_cast<T *>(data);
                ptr[0] = value.R;
                ptr[1] = value.G;
                ptr[2] = value.B;
                ptr[3] = value.Opacity;
                return ColorSize();
            }

            static constexpr size_t ComponentCount()
            {
                return 4;
            }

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
        template <typename T>
        inline constexpr bool HasOpacity = T::HasOpacity;
        template <typename T>
        inline constexpr bool IsGray = T::IsGray;

        /** @brief 像素类型转换函子。同类型赋值；跨类型由按目标类型的偏特化处理。 */
        template <typename Src, typename Dest>
        struct Converter
        {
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

            /** @brief 编码域 RGB→灰度亮度系数；默认 Rec.709 / sRGB。 */
            struct LumaCoefficients
            {
                double R = 0.2126;
                double G = 0.7152;
                double B = 0.0722;
            };

            inline constexpr LumaCoefficients DefaultLumaCoefficients{};

            // 无 Alpha/Opacity 的目标叠在 Background 上（默认白）。灰度用 Luma 系数。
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

        using LumaCoefficients = Detail::LumaCoefficients;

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

#define CuImg__MakeConverterGray(Dest, ...)                                              \
    template <typename SrcT>                                                             \
    struct Converter<SrcT, Dest>                                                         \
    {                                                                                    \
        Dest BackgroundColor = __VA_ARGS__;                                              \
        LumaCoefficients Luma = Detail::DefaultLumaCoefficients;                         \
        void operator()(const SrcT &src, Dest &dest) const                               \
        {                                                                                \
            Detail::ConvertColor(src, dest, BackgroundColor, Luma);                      \
        }                                                                                \
    };

#define CuImg__MakeConverter(Dest)                                                       \
    template <typename SrcT>                                                             \
    struct Converter<SrcT, Dest>                                                         \
    {                                                                                    \
        void operator()(const SrcT &src, Dest &dest) const                               \
        {                                                                                \
            Detail::ConvertColor(src, dest, Dest{});                                     \
        }                                                                                \
    };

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


#define CuImg__MakeConvertTo(c)                                                          \
    template <typename T>                                                                \
    Cu##c ConvertTo##c(const T &src, Converter<T, Cu##c> &&conv = Converter<T, Cu##c>{}) \
    {                                                                                    \
        Cu##c ret{};                                                                     \
        conv(src, ret);                                                                  \
        return ret;                                                                      \
    }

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
    }
}

namespace CuColor = CuImg::Color;
