#pragma once

/**
 * @file String.hpp
 * @brief 字符串工具与 UTF-8 封装（@c CuStr::U8String / @c Format / 编码转换等）。
 * @note 有 @c __cpp_lib_char8_t 时定义 @c CU_STR_USE_CHAR8 ，底层用 @c std::u8string 。
 */

/**
 * @namespace CuStr
 * @brief 多编码字符串操作、@c ToString 、类 @c std::format 的 @c Format ，以及 UTF-8 辅助类型。
 */

#include <algorithm>
#include <cctype>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <iomanip>
#include <iterator>
#include <limits>
#include <locale>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#ifdef __cpp_lib_ranges
#include <ranges>
#endif

#include "../Time/Time.hpp"
#include "../Utility/Utility.hpp"

#ifdef __cpp_lib_char8_t
#define CU_STR_USE_CHAR8
#endif

namespace CuStr
{
    /** @brief 库版本号，元素依次为 major、minor、patch、build。 */
    constexpr int Version[]{1, 0, 0, 0};

    class U8String;
    class U8StringView;

    /**
     * @brief 当前编译配置下的 UTF-8 字符串类型。
     * @details 定义了 @c CU_STR_USE_CHAR8 时为 @c std::u8string ，否则为 @c CuStr::U8String 。
     */
    using U8StringType =
#ifdef CU_STR_USE_CHAR8
            std::u8string;
#else
            U8String;
#endif

    /**
     * @brief 当前编译配置下的 UTF-8 字符串视图类型。
     * @details 定义了 @c CU_STR_USE_CHAR8 时为 @c std::u8string_view ，否则为 @c CuStr::U8StringView 。
     */
    using U8StringViewType =
#ifdef CU_STR_USE_CHAR8
            std::u8string_view;
#else
            U8StringView;
#endif

    /**
     * @brief 语义为 UTF-8 的 @c char 字符串（无 @c char8_t 时由本类型承担；有 @c char8_t 时见 @c U8StringType ）。
     * @details 继承 @c std::basic_string<char> ，可与 @c std::filesystem::path 互转（无 @c char8_t 时提供到 @c path 的转换）。
     */
    class U8String : public std::basic_string<char>
    {
    public:
        using std::basic_string<char>::basic_string;

        /**
         * @brief 从“脏”UTF-8 字节串构造（按 @c std::string 原样拷贝，不做校验）。
         * @param[in] dirtyU8 原始 UTF-8 字节，存储为 @c char 序列。
         */
        U8String(const std::string& dirtyU8) : std::basic_string<char>::basic_string(dirtyU8.c_str(), dirtyU8.length())
        {

        }

        /** @brief 从 UTF-8 视图构造。 */
        U8String(U8StringView);

#ifndef CU_STR_USE_CHAR8
        /**
         * @brief 转为本机路径（经 @c std::filesystem::u8path ）。
         * @return 文件系统路径对象。
         */
        operator std::filesystem::path() const
        {
            return std::filesystem::u8path(std::string_view{data(), size()});
        }
#endif
    };

    /**
     * @brief 语义为 UTF-8 的只读字符串视图。
     * @details 继承 @c std::basic_string_view<char> ；无 @c char8_t 时可隐式转为 @c std::filesystem::path 。
     */
    class U8StringView : public std::basic_string_view<char>
    {
    public:
        using std::basic_string_view<char>::basic_string_view;

        /**
         * @brief 从 @c U8String 构造视图。
         * @param[in] str 源 UTF-8 字符串。
         */
        U8StringView(const U8String& str) : std::basic_string_view<char>(str.c_str(), str.length())
        {

        }

#ifndef CU_STR_USE_CHAR8
        /**
         * @brief 转为本机路径（经 @c std::filesystem::u8path ）。
         * @return 文件系统路径对象。
         */
        operator std::filesystem::path() const
        {
            return std::filesystem::u8path(std::string_view{data(), size()});
        }
#endif
    };

    /**
     * @brief @c U8StringView 到 @c U8String 的构造函数实现。
     * @param[in] str UTF-8 视图。
     */
    inline U8String::U8String(U8StringView str) : U8String(std::string(str.data(), str.length())) {}

    /**
     * @brief 判断 @c T 是否为某一窄/宽字符标量类型（@c char / @c wchar_t / @c char8_t / @c char16_t / @c char32_t ）。
     * @tparam T 待测类型。
     */
    template <typename T>
    struct IsChar : std::integral_constant<bool, std::is_same_v<T, std::string::value_type> || std::is_same_v<
	                                           T, std::wstring::value_type> ||
                                           std::is_same_v<T, decltype(std::filesystem::path{}.u8string())::value_type>
                                           ||
                                           std::is_same_v<T, std::u16string::value_type> || std::is_same_v<
	                                           T, std::u32string::value_type>>
    {
    };

    /** @brief @c IsChar<T>::value 的变量模板别名。 */
    template <typename T>
    inline constexpr auto IsCharV = IsChar<T>::value;

    namespace _Detail
    {
        template <class, class = void>
        struct HasValueType : std::false_type
        {
        };

        template <class T>
        struct HasValueType<T, std::void_t<typename T::value_type>> : std::true_type
        {
        };

        template <class T, typename ToMatch>
        struct IsCString : std::integral_constant<bool, std::is_same<ToMatch const *, typename std::decay<T>::type>::value ||
                                                            std::is_same<ToMatch *, typename std::decay<T>::type>::value>
        {
        };

        // Sub-second fraction with 7 digits (common std::format / MSVC style).
        template <typename Duration>
        std::string FormatSubseconds(const std::chrono::time_point<std::chrono::system_clock, Duration> &tp)
        {
            using namespace std::chrono;
            const auto whole = time_point_cast<seconds>(tp);
            auto rem = tp - whole;
            if (rem < Duration::zero())
            {
                rem += seconds{1};
            }
            const auto ticks = duration_cast<duration<std::int64_t, std::ratio<1, 10'000'000>>>(rem).count();
            char frac[16]{};
            std::snprintf(frac, sizeof(frac), ".%07lld", static_cast<long long>(ticks < 0 ? -ticks : ticks));
            return frac;
        }

        template <typename Duration>
        std::tm TimePointToGmtTm(const std::chrono::time_point<std::chrono::system_clock, Duration> &tp)
        {
            using namespace std::chrono;
            const auto secTp = time_point_cast<seconds>(tp);
            std::time_t tt = static_cast<std::time_t>(secTp.time_since_epoch().count());
            std::tm gmt{};
            CuTime::Gmt(&gmt, &tt);
            return gmt;
        }

        template <typename Duration>
        std::string FormatSystemTimePointDefault(const std::chrono::time_point<std::chrono::system_clock, Duration> &tp)
        {
            const std::tm gmt = TimePointToGmtTm(tp);
            char buf[64]{};
            if (std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &gmt) == 0)
                throw std::runtime_error("ToStringImpl error: strftime failed for system_clock::time_point");
            return std::string(buf) + FormatSubseconds(tp);
        }

        template <typename Period>
        constexpr const char *DurationUnitSuffix()
        {
            using namespace std::chrono;
            if constexpr (std::is_same_v<Period, std::nano>)
                return "ns";
            else if constexpr (std::is_same_v<Period, std::micro>)
                return "us";
            else if constexpr (std::is_same_v<Period, std::milli>)
                return "ms";
            else if constexpr (std::is_same_v<Period, seconds::period>)
                return "s";
            else if constexpr (std::is_same_v<Period, minutes::period>)
                return "min";
            else if constexpr (std::is_same_v<Period, hours::period>)
                return "h";
            else
                return "s";
        }

        template <typename T>
        [[nodiscard]] std::filesystem::path ToStringImpl(const T &t)
        {
            if constexpr (std::is_same_v<T, std::filesystem::path>)
            {
                return t;
            }
            else if constexpr (std::is_same_v<T, std::string::value_type> || std::is_same_v<T, std::wstring::value_type> ||
                               std::is_same_v<T, decltype(std::filesystem::path{}.u8string())::value_type> ||
                               std::is_same_v<T, std::u16string::value_type> || std::is_same_v<T, std::u32string::value_type>)
            {
                return std::basic_string<T>(1, t);
            }
            else if constexpr (std::is_same_v<T, bool>)
            {
                return t ? "true" : "false";
            }
            else if constexpr (requires {
                                   typename T::clock;
                                   requires std::is_same_v<typename T::clock, std::chrono::system_clock>;
                                   std::chrono::system_clock::to_time_t(t);
                               })
            {
                return FormatSystemTimePointDefault(t);
            }
            else if constexpr (std::is_integral_v<T>)
            {
                constexpr auto bufSiz = 65;
                char buf[bufSiz]{0};
                if (const auto [p, e] = std::to_chars(buf, buf + bufSiz, t); e != std::errc{})
                    throw std::runtime_error("ToStringImpl error: invalid literal: " + std::string(p));
                return buf;
            }
            else if constexpr (std::is_floating_point_v<T>)
            {
                std::ostringstream buf;
                buf << t;
                return buf.str();
            }
            else if constexpr (IsCString<T, char>::value || IsCString<T, wchar_t>::value ||
                               IsCString<T, decltype(std::filesystem::path{}.u8string())::value_type>::value ||
                               IsCString<T, char16_t>::value || IsCString<T, char32_t>::value)
            {
                return t;
            }
            else if constexpr (HasValueType<T>::value)
            {
                if constexpr ((std::is_base_of_v<std::basic_string<typename T::value_type>, T> ||
                               std::is_base_of_v<std::basic_string_view<typename T::value_type>, T>))
                {
                    if constexpr (std::is_same_v<U8String, T> || std::is_same_v<U8StringView, T>)
                    {
                        U8StringView sv(t);
#ifdef CU_STR_USE_CHAR8
                        return std::u8string_view{(const char8_t*)sv.data(), sv.length()};
#else
                        return std::filesystem::u8path(std::string_view {sv.data(), sv.length()});
#endif
                    }
                    else
                    {
                        return t;
                    }
                }
                else
                {
                    std::u32string str = U"{";
                    auto i = t.begin();
                    auto end = t.end();
                    if (end - i == 0)
                        return U"{}";
                    for (; i < end - 1; ++i)
                    {
                        str.append(ToStringImpl(*i).u32string());
                        str.append(U", ");
                    }
                    str.append(ToStringImpl(*i).u32string());
                    str.append(U"}");
                    return str;
                }
            }
            else
            {
                std::ostringstream buf;
                buf << t;
                return buf.str();
            }
        }

        template <typename It>
        [[nodiscard]] std::filesystem::path ToStringImpl(It begin, It end)
        {
            const auto size = end - begin;
            if (size == 0)
                return "{}";

            std::u32string str = U"{";
            for (auto i = begin; i != end; ++i)
            {
                str.append(ToStringImpl(*i).u32string());
                str.append(U", ");
            }

            str.erase(str.length() - 2);
            str.append(U"}");
            return str;
        }

        template <typename T, size_t S>
        [[nodiscard]] std::filesystem::path ToStringImpl(const std::array<T, S> &t)
        {
            return ToStringImpl(t.begin(), t.end());
        }

        template <typename T>
        struct GetStrFunc
        {
        };

        template <>
        struct GetStrFunc<std::string>
        {
            [[nodiscard]] decltype(auto) operator()(const std::filesystem::path &str) const
            {
                return str.string();
            }
        };

        template <>
        struct GetStrFunc<std::wstring>
        {
            [[nodiscard]] decltype(auto) operator()(const std::filesystem::path &str) const
            {
                return str.wstring();
            }
        };
#ifdef CU_STR_USE_CHAR8
        template <>
        struct GetStrFunc<std::u8string>
        {
            [[nodiscard]] decltype(auto) operator()(const std::filesystem::path &str) const
            {
#if defined(__clang__) && __clang_major__ < 13
                const auto u8str = str.u8string();
                return std::u8string{(const char8_t *)u8str.c_str(), u8str.length()};
#else
                return str.u8string();
#endif
            }
        };
#endif
        template <>
        struct GetStrFunc<U8String>
        {
            [[nodiscard]] decltype(auto) operator()(const std::filesystem::path &str) const
            {
                const auto u8 = str.u8string();
                return U8String(std::string_view((const char*)u8.c_str(), u8.length()));
            }
        };
        template <>
        struct GetStrFunc<std::u16string>
        {
            [[nodiscard]] decltype(auto) operator()(const std::filesystem::path &str) const
            {
                return str.u16string();
            }
        };

        template <>
        struct GetStrFunc<std::u32string>
        {
            [[nodiscard]] decltype(auto) operator()(const std::filesystem::path &str) const
            {
                return str.u32string();
            }
        };

        template <typename CharType, typename T>
        [[nodiscard]] constexpr bool IsTypeString()
        {
            constexpr auto subcheck = _Detail::HasValueType<T>::value && (std::is_base_of_v<std::basic_string<CharType>, T> ||
                                                                          std::is_base_of_v<std::basic_string_view<CharType>, T>);
            return subcheck || _Detail::IsCString<T, CharType>::value;
        }

#ifdef CU_STR_USE_CHAR8
#define CuStr__Suit2(macro, func)          \
    macro(std::string, func);         \
    macro(std::wstring, func##W);     \
    macro(std::u8string, func##U8);   \
    macro(std::u16string, func##U16); \
    macro(std::u32string, func##U32)

#define CuStr__Suit3(macro, src, func)          \
    macro(src, std::string, func);         \
    macro(src, std::wstring, func##W);     \
    macro(src, std::u8string, func##U8);   \
    macro(src, std::u16string, func##U16); \
    macro(src, std::u32string, func##U32)
#else
#define CuStr__Suit2(macro, func)                               \
    macro(std::string, func);                              \
    macro(std::wstring, func##W);                          \
    macro(std::u16string, func##U16);                      \
    macro(std::u32string, func##U32);                      \
    macro(U8String, func##U8)

#define CuStr__Suit3(macro, src, func)                                    \
    macro(src, std::string, func);                                   \
    macro(src, std::wstring, func##W);                               \
    macro(src, std::u16string, func##U16);                           \
    macro(src, std::u32string, func##U32);                           \
    macro(src, U8String, func##U8);
#endif

#define CuStr__Args1(src, type, func)            \
    template <typename Str>                 \
    [[nodiscard]] type func(const Str &str) \
    {                                       \
        return src<type>(str);              \
    };
    } // namespace _Detail

    /**
     * @brief 判断 @c T 是否为 @c char 字符串或 C 字符串。
     * @tparam T 待测类型。
     * @return 匹配 @c char 串类型时为 @c true 。
     */
    template <typename T>
    [[nodiscard]] constexpr bool IsCharString() { return _Detail::IsTypeString<char, T>(); }
    /**
     * @brief 判断 @c T 是否为 @c wchar_t 字符串或宽 C 字符串。
     * @tparam T 待测类型。
     * @return 匹配 @c wchar_t 串类型时为 @c true 。
     */
    template <typename T>
    [[nodiscard]] constexpr bool IsWCharString() { return _Detail::IsTypeString<wchar_t, T>(); }
    /**
     * @brief 判断 @c T 是否为 @c char16_t 字符串或对应 C 字符串。
     * @tparam T 待测类型。
     * @return 匹配 @c char16_t 串类型时为 @c true 。
     */
    template <typename T>
    [[nodiscard]] constexpr bool IsChar16String() { return _Detail::IsTypeString<char16_t, T>(); }
    /**
     * @brief 判断 @c T 是否为 @c char32_t 字符串或对应 C 字符串。
     * @tparam T 待测类型。
     * @return 匹配 @c char32_t 串类型时为 @c true 。
     */
    template <typename T>
    [[nodiscard]] constexpr bool IsChar32String() { return _Detail::IsTypeString<char32_t, T>(); }
#ifdef CU_STR_USE_CHAR8
    /**
     * @brief 判断 @c T 是否为 @c char8_t 字符串或对应 C 字符串。
     * @tparam T 待测类型。
     * @return 匹配 @c char8_t 串类型时为 @c true 。
     */
    template <typename T>
    [[nodiscard]] constexpr bool IsChar8String()
    {
        return _Detail::IsTypeString<char8_t, T>();
    }
#endif

    /**
     * @brief 判断 @c T 是否为任意支持的字符串类型。
     * @tparam T 待测类型。
     * @return 为任一受支持串类型时为 @c true 。
     */
    template <typename T>
    [[nodiscard]] constexpr bool IsString()
    {
        return IsCharString<T>() || IsWCharString<T>() || IsChar16String<T>() || IsChar32String<T>()
#ifdef CU_STR_USE_CHAR8
               || IsChar8String<T>()
#endif
            ;
    }

#pragma region UpperLower

    /**
     * @brief 就地转换为大写（使用 C locale 的 @c toupper ）。
     * @tparam Str 可修改的字符串类型。
     * @param[inout] string 输入并原地修改的字符串。
     */
    template <typename Str>
    void Upper(Str &string)
    {
        std::transform(string.begin(), string.end(), string.begin(), static_cast<int (*)(int)>(std::toupper));
    }

    /**
     * @brief 转为大写并以 @c Ret 编码返回新字符串。
     * @tparam Ret 返回的字符串类型（如 @c std::string ）。
     * @tparam Str 输入字符串类型。
     * @param[in] str 源字符串。
     * @return 大写副本。
     * @note 另有按编码命名的 @c ToUpper 、@c ToUpperW 、@c ToUpperU8 等便捷重载。
     */
    template <typename Ret, typename Str>
    [[nodiscard]] Ret ToUpperAs(const Str &str)
    {
        using BufType = std::basic_string<typename Str::value_type>;
        BufType buf(str);
        Upper(buf);
        if constexpr (std::is_same_v<Ret, BufType>)
            return buf;
        return _Detail::GetStrFunc<Ret>{}(buf);
    }

    CuStr__Suit3(CuStr__Args1, ToUpperAs, ToUpper);

    /**
     * @brief 就地转换为小写（使用 C locale 的 @c tolower ）。
     * @tparam Str 可修改的字符串类型。
     * @param[inout] string 输入并原地修改的字符串。
     */
    template <typename Str>
    void Lower(Str &string)
    {
        std::transform(string.begin(), string.end(), string.begin(), static_cast<int (*)(int)>(std::tolower));
    }

    /**
     * @brief 转为小写并以 @c Ret 编码返回新字符串。
     * @tparam Ret 返回的字符串类型。
     * @tparam Str 输入字符串类型。
     * @param[in] str 源字符串。
     * @return 小写副本。
     * @note 另有 @c ToLower 、@c ToLowerW 、@c ToLowerU8 等便捷重载。
     */
    template <typename Ret, typename Str>
    [[nodiscard]] Ret ToLowerAs(const Str &str)
    {
        using BufType = std::basic_string<typename Str::value_type>;
        BufType buf(str);
        Lower(buf);
        if constexpr (std::is_same_v<Ret, BufType>)
            return buf;
        return _Detail::GetStrFunc<Ret>{}(buf);
    }

    CuStr__Suit3(CuStr__Args1, ToLowerAs, ToLower);
#pragma endregion UpperLower

#pragma region Pad
#define CuStr__PadImpl(src, type, funcName)                                                                         \
    template <typename Str>                                                                                    \
    [[nodiscard]] type funcName(const Str &str, const std::uint32_t width, const typename Str::value_type pad) \
    {                                                                                                          \
        return src<type>(str, width, pad);                                                                     \
    };

    /**
     * @brief 左侧填充至指定宽度（不足时在开头插入填充字符）。
     * @tparam Str 字符串类型。
     * @param[inout] str 待填充字符串。
     * @param[in] width 目标字符数（按字符串长度计）。
     * @param[in] pad 填充字符。
     */
    template <typename Str>
    void PadLeftTo(Str &str, const std::uint32_t width, const typename Str::value_type pad)
    {
        std::int64_t n = width - str.length();
        if (n <= 0)
            return;
        str.insert(str.begin(), n, pad);
    }

    /**
     * @brief 左填充后返回 @c Ret 类型新字符串。
     * @tparam Ret 返回字符串类型。
     * @tparam Str 输入字符串类型。
     * @param[in] str 源字符串。
     * @param[in] width 目标宽度。
     * @param[in] pad 填充字符。
     * @return 填充后的副本。
     * @note 另有 @c PadLeft 、@c PadLeftW 、@c PadLeftU8 等重载。
     */
    template <typename Ret, typename Str>
    [[nodiscard]] Ret PadLeftAs(const Str &str, const std::uint32_t width, const typename Str::value_type pad)
    {
        auto buf = str;
        PadLeftTo(buf, width, pad);
        if constexpr (std::is_same_v<Ret, Str>)
            return buf;
        return _Detail::GetStrFunc<Ret>{}(buf);
    }

    CuStr__Suit3(CuStr__PadImpl, PadLeftAs, PadLeft);

    /**
     * @brief 右侧填充至指定宽度（不足时在末尾追加填充字符）。
     * @tparam Str 字符串类型。
     * @param[inout] str 待填充字符串。
     * @param[in] width 目标字符数。
     * @param[in] pad 填充字符。
     */
    template <typename Str>
    void PadRightTo(Str &str, const std::uint32_t width, const typename Str::value_type pad)
    {
        std::int64_t n = width - str.length();
        if (n <= 0)
            return;
        str.append(n, pad);
    }

    /**
     * @brief 右填充后返回 @c Ret 类型新字符串。
     * @tparam Ret 返回字符串类型。
     * @tparam Str 输入字符串类型。
     * @param[in] str 源字符串。
     * @param[in] width 目标宽度。
     * @param[in] pad 填充字符。
     * @return 填充后的副本。
     * @note 另有 @c PadRight 、@c PadRightW 、@c PadRightU8 等重载。
     */
    template <typename Ret, typename Str>
    [[nodiscard]] Ret PadRightAs(const Str &str, const std::uint32_t width, const typename Str::value_type pad)
    {
        auto buf = str;
        PadRightTo(buf, width, pad);
        if constexpr (std::is_same_v<Ret, Str>)
            return buf;
        return _Detail::GetStrFunc<Ret>{}(buf);
    }

    CuStr__Suit3(CuStr__PadImpl, PadRightAs, PadRight);
#pragma endregion Pad

#pragma region Appends
    /**
     * @brief 向字符串末尾依次追加多个片段。
     * @tparam Str 目标字符串类型。
     * @tparam Args 可传给 @c append 的参数类型。
     * @param[inout] str 目标字符串。
     * @param[in] args 要追加的内容。
     */
    template <typename Str, typename... Args>
    void AppendsTo(Str &str, Args &&...args)
    {
        (str.append(args), ...);
    }

    /**
     * @brief 创建新字符串并依次追加所有参数。
     * @tparam Ret 返回的字符串类型。
     * @tparam Args 片段类型。
     * @param[in] args 要拼接的内容。
     * @return 拼接结果。
     * @note 另有 @c Appends 、@c AppendsW 、@c AppendsU8 等重载。
     */
    template <typename Ret, typename... Args>
    [[nodiscard]] Ret AppendsAs(Args &&...args)
    {
        Ret buf{};
        AppendsTo(buf, std::forward<Args>(args)...);
        return buf;
    }

#define CuStr__AppendsImpl(type, func)                            \
    template <typename... Args>                              \
    [[nodiscard]] type func(Args &&...args)                  \
    {                                                        \
        return AppendsAs<type>(std::forward<Args>(args)...); \
    }

    CuStr__Suit2(CuStr__AppendsImpl, Appends);
#pragma endregion

#pragma region Combine

    /**
     * @brief 用流式 @c operator<< 将参数组合为 @c Ret 字符串。
     * @tparam Ret 返回字符串类型（决定字符类型与编码）。
     * @tparam Args 可流输出的参数。
     * @param[in] args 要组合的值。
     * @return 组合后的字符串。
     */
    template <typename Ret, typename... Args>
    [[nodiscard]] Ret CombineAs(Args &&...args)
    {
        std::basic_ostringstream<typename Ret::value_type> buf{};
        (buf << ... << args);
        return buf.str();
    }

#define CuStr__CombineImpl(type, func)                            \
    template <typename... Args>                              \
    [[nodiscard]] type func(Args &&...args)                  \
    {                                                        \
        return CombineAs<type>(std::forward<Args>(args)...); \
    }

    /** @brief @c CombineAs<std::string> 的便捷别名。 */
    CuStr__CombineImpl(std::string, Combine);
    /** @brief @c CombineAs<std::wstring> 的便捷别名。 */
    CuStr__CombineImpl(std::wstring, CombineW);
#pragma endregion Combine

#pragma region ToString

    /**
     * @brief 将任意受支持类型转为指定编码的字符串。
     * @tparam Str 目标字符串类型。
     * @tparam T 源值类型（整数、浮点、chrono、容器、@c path 等）。
     * @param[in] t 待转换的值。
     * @return 字符串表示。
     */
    template <typename Str, typename T>
    [[nodiscard]] Str ToStringAs(const T &t)
    {
        return _Detail::GetStrFunc<Str>()(_Detail::ToStringImpl(t));
    }

    /**
     * @brief 将值转为 @c std::filesystem::path 。
     * @tparam T 源值类型。
     * @param[in] t 待转换的值。
     * @return 路径对象。
     */
    template <typename T>
    [[nodiscard]] std::filesystem::path ToPath(const T &t)
    {
        return _Detail::ToStringImpl(t);
    }

    /**
     * @brief 转为 @c std::string 。
     * @tparam T 源值类型。
     * @param[in] t 待转换的值。
     * @return 窄字符串副本。
     */
    template <typename T>
    [[nodiscard]] std::string ToString(const T &t)
    {
        return ToStringAs<std::string>(t);
    }

    /**
     * @brief 转为 @c std::wstring 。
     * @tparam T 源值类型。
     * @param[in] t 待转换的值。
     * @return 宽字符串副本。
     */
    template <typename T>
    [[nodiscard]] std::wstring ToWString(const T &t)
    {
        return ToStringAs<std::wstring>(t);
    }

    /**
     * @brief 转为 UTF-8 字符串（类型见 @c U8StringType ）。
     * @tparam T 源值类型。
     * @param[in] t 待转换的值。
     * @return UTF-8 字符串副本。
     */
    template <typename T>
    [[nodiscard]] U8StringType ToU8String(const T &t)
    {
        return ToStringAs<U8StringType>(t);
    }

    /**
     * @brief 转为 @c std::u16string 。
     * @tparam T 源值类型。
     * @param[in] t 待转换的值。
     * @return @c char16_t 字符串副本。
     */
    template <typename T>
    [[nodiscard]] std::u16string ToU16String(const T &t)
    {
        return ToStringAs<std::u16string>(t);
    }

    /**
     * @brief 转为 @c std::u32string 。
     * @tparam T 源值类型。
     * @param[in] t 待转换的值。
     * @return @c char32_t 字符串副本。
     */
    template <typename T>
    [[nodiscard]] std::u32string ToU32String(const T &t)
    {
        return ToStringAs<std::u32string>(t);
    }

#pragma endregion ToString

#pragma region Join

    /**
     * @brief 将区间元素用分隔符串联并写入已有字符串。
     * @tparam It 随机访问迭代器。
     * @tparam Str 分隔符字符串类型。
     * @tparam Out 输出字符串类型。
     * @param[inout] str 输出目标。
     * @param[in] beg 区间起始。
     * @param[in] end 区间尾后。
     * @param[in] seq 元素间分隔符。
     */
    template <typename It, typename Str, typename Out>
    void JoinTo(Out &str, It beg, It end, const Str &seq)
    {
        auto i = beg;
        if (end - beg == 0)
            return;
        for (; i < end - 1; ++i)
        {
            str.append(ToStringAs<Out>(*i));
            str.append(ToStringAs<Out>(seq));
        }
        str.append(ToStringAs<Out>(*i));
    }

    /**
     * @brief 连接区间元素并返回新字符串。
     * @tparam Ret 返回字符串类型。
     * @tparam It 迭代器类型。
     * @tparam Str 分隔符类型。
     * @param[in] beg 区间起始。
     * @param[in] end 区间尾后。
     * @param[in] seq 分隔符。
     * @return 连接结果。
     * @note 另有 @c Join 、@c JoinW 、@c JoinU8 等重载。
     */
    template <typename Ret, typename It, typename Str>
    [[nodiscard]] Ret JoinAs(It beg, It end, const Str &seq)
    {
        Ret buf{};
        JoinTo(buf, beg, end, seq);
        return buf;
    }

#define CuStr__JoinImpl(type, func)                              \
    template <typename It, typename Str>                    \
    [[nodiscard]] type func(It beg, It end, const Str &seq) \
    {                                                       \
        return JoinAs<type>(beg, end, seq);                 \
    }

    CuStr__Suit2(CuStr__JoinImpl, Join);

    /**
     * @brief 基于 C++20 @c std::ranges 的 Join 便捷命名空间。
     */
    namespace Views
    {

#define CuStr__JoinViewsImpl(type, func)                              \
    template <std::ranges::range Rng, typename Str>                       \
    [[nodiscard]] type func(Rng rng, const Str &seq) \
    {                                                       \
        return JoinAs<std::basic_string<char>>(rng.begin(), rng.end(), seq);                 \
    }

#ifdef __cpp_lib_ranges
        /**
         * @brief 对整个 range 执行 Join（结果为 @c std::basic_string<char> ；另有宽字符重载）。
         * @tparam Rng 满足 @c std::ranges::range 的范围。
         * @tparam Str 分隔符字符串类型。
         * @param[in] rng 输入范围。
         * @param[in] seq 元素间分隔符。
         */
        CuStr__Suit2(CuStr__JoinViewsImpl, Join);
#endif
    }
#pragma endregion Join

#pragma region Split
    /**
     * @brief 按分隔符拆分并对每个子串调用回调（不含空拆分逻辑，连续分隔产生空段）。
     * @tparam Str 源字符串类型。
     * @tparam SplitCh 分隔符类型（单字符或子串）。
     * @tparam Func 可调用对象，签名为接受 @c basic_string_view<value_type> 。
     * @param[in] str 待拆分字符串。
     * @param[in] ch 分隔符。
     * @param[in] func 对每个子串调用的回调。
     */
    template <typename Str, typename SplitCh, typename Func>
    void Split(const Str &str, const SplitCh &ch, Func &&func)
    {
        const auto len = str.size();
        for (size_t i = 0; i < len && i != str.npos;)
        {
            const auto p = str.find(ch, i);
            auto end = p;
            if (end == str.npos)
                end = len;
            func(std::basic_string_view<typename Str::value_type>(str.data() + i, end - i));
            if (p == str.npos)
                break;
            i = p + 1;
        }
    }

    /**
     * @brief 按分隔符拆分并返回子串向量。
     * @tparam Str 源字符串类型。
     * @tparam SplitCh 分隔符类型。
     * @param[in] str 待拆分字符串。
     * @param[in] ch 分隔符。
     * @return 各段组成的 @c std::vector 。
     */
    template <typename Str, typename SplitCh>
    auto Split(const Str& str, const SplitCh& ch)
    {
        std::vector<std::basic_string<typename Str::value_type>> res{};
        Split(str, ch, [&](const auto& v) { res.emplace_back(v); });
        return res;
    }
#pragma endregion Split


#pragma region Format

    /**
     * @brief 格式化失败时抛出 @c std::runtime_error 。
     * @param[in] msg 错误描述（会前缀 @c "CuStr::Format error: " ）。
     */
    [[noreturn]] inline void FormatError(const char *msg)
    {
        throw std::runtime_error(std::string("CuStr::Format error: ") + msg);
    }

    /**
     * @brief 具名格式化参数，用于 @c Format / @c FormatTo 中的 @c {name} 占位符。
     * @tparam T 参数值类型。
     * @tparam NameChar 参数名字符类型（须与格式串字符类型一致或可转换）。
     */
    template <typename T, typename NameChar>
    struct FormatArg
    {
        /** @brief 参数名（格式串中 @c {name} 的标识符）。 */
        std::basic_string_view<NameChar> name;
        /** @brief 参数值引用（生命周期须覆盖整次格式化）。 */
        const T &value;

        /**
         * @brief 构造具名参数。
         * @param[in] n 参数名。
         * @param[in] v 参数值。
         */
        FormatArg(std::basic_string_view<NameChar> n, const T &v) : name(n), value(v) {}
    };

    /** @brief @c FormatArg 的 CTAD 引导：C 字符串名。 */
    template <typename NameChar, typename T>
    FormatArg(const NameChar *, const T &) -> FormatArg<T, NameChar>;

    /** @brief @c FormatArg 的 CTAD 引导：字符串视图名。 */
    template <typename NameChar, typename T>
    FormatArg(std::basic_string_view<NameChar>, const T &) -> FormatArg<T, NameChar>;

    /** @brief @c FormatArg 的 CTAD 引导：@c basic_string 名。 */
    template <typename NameChar, typename Traits, typename Alloc, typename T>
    FormatArg(const std::basic_string<NameChar, Traits, Alloc> &, const T &) -> FormatArg<T, NameChar>;

    /**
     * @brief 判断类型是否为 @c FormatArg （元函数，主模板为 @c false_type ）。
     * @tparam T 待测类型。
     */
    template <typename T>
    struct IsFormatArg : std::false_type
    {
    };
    /** @brief @c FormatArg 特化。 */
    template <typename T, typename NameChar>
    struct IsFormatArg<FormatArg<T, NameChar>> : std::true_type
    {
    };

    /**
     * @brief 解析格式化说明符时的上下文（类似 @c std::format_parse_context ）。
     * @tparam CharT 格式字符类型。
     */
    template <typename CharT>
    class BasicFormatParseContext
    {
    public:
        /** @brief 格式字符类型。 */
        using char_type = CharT;
        /** @brief 说明符迭代器类型。 */
        using iterator = typename std::basic_string_view<CharT>::iterator;

        /**
         * @brief 构造解析上下文。
         * @param[in] fmt 待解析的说明符子串视图。
         */
        explicit BasicFormatParseContext(std::basic_string_view<CharT> fmt) : fmt_(fmt), it_(fmt.begin()) {}

        /** @brief 当前解析位置。
         *  @return 当前迭代器。 */
        iterator begin() const noexcept { return it_; }
        /** @brief 说明符尾后迭代器。
         *  @return 尾后迭代器。 */
        iterator end() const noexcept { return fmt_.end(); }
        /**
         * @brief 将当前位置推进到 @p it 。
         * @param[in] it 新位置。
         */
        void advance_to(iterator it) { it_ = it; }

        /**
         * @brief 自动参数索引模式下获取下一个参数下标。
         * @return 下一个自动索引值。
         */
        std::size_t next_arg_id()
        {
            if (manual_)
                FormatError("cannot mix automatic and manual argument indexing");
            automatic_ = true;
            return auto_id_++;
        }
        /**
         * @brief 手动参数索引模式下校验参数编号（并禁止与自动索引混用）。
         * @param[in] id 显式指定的参数下标（未使用，仅用于 API 对称）。
         */
        void check_arg_id(std::size_t id)
        {
            if (automatic_)
                FormatError("cannot mix automatic and manual argument indexing");
            manual_ = true;
        }

    private:
        std::basic_string_view<CharT> fmt_;
        iterator it_;
        std::size_t auto_id_ = 0;
        bool automatic_ = false;
        bool manual_ = false;
    };

    /**
     * @brief 格式化输出上下文（类似 @c std::format_context ）。
     * @tparam OutIt 输出迭代器类型。
     * @tparam CharT 字符类型。
     */
    template <typename OutIt, typename CharT>
    class BasicFormatContext
    {
    public:
        /** @brief 输出字符类型。 */
        using char_type = CharT;
        /** @brief 输出迭代器类型。 */
        using iterator = OutIt;
        /**
         * @brief 构造输出上下文。
         * @param[in] out 输出起始迭代器。
         */
        explicit BasicFormatContext(OutIt out) : out_(out) {}
        /** @brief 当前输出迭代器。
         *  @return 输出起始或当前位置。 */
        iterator out() { return out_; }
        /**
         * @brief 更新输出位置。
         * @param[in] it 新的输出迭代器。
         */
        void advance_to(iterator it) { out_ = it; }

    private:
        OutIt out_;
    };

    /**
     * @brief 类型 @c T 在字符类型 @c CharT 格式串下的格式化器（主模板：不可格式化）。
     * @tparam T 值类型。
     * @tparam CharT 格式串字符类型，默认 @c char 。
     * @details 对内置类型提供特化；用户可为自定义类型特化本模板以支持 @c Format 。
     */
    template <typename T, typename CharT = char>
    struct Formatter
    {
        // primary: not formattable
    };

    namespace _Detail
    {
        template <typename CharT>
        constexpr bool IsAsciiDigit(CharT c)
        {
            return c >= CharT{'0'} && c <= CharT{'9'};
        }
        template <typename CharT>
        constexpr bool IsIdentStart(CharT c)
        {
            return (c >= CharT{'a'} && c <= CharT{'z'}) || (c >= CharT{'A'} && c <= CharT{'Z'}) || c == CharT{'_'};
        }
        template <typename CharT>
        constexpr bool IsIdentCont(CharT c)
        {
            return IsIdentStart(c) || IsAsciiDigit(c);
        }
        template <typename CharT>
        constexpr char ToAscii(CharT c)
        {
            return static_cast<char>(static_cast<std::make_unsigned_t<CharT>>(c));
        }

        template <typename CharT>
        int ParseNonnegInt(std::basic_string_view<CharT> &s)
        {
            if (s.empty() || !IsAsciiDigit(s.front()))
                FormatError("expected nonnegative integer");
            int v = 0;
            while (!s.empty() && IsAsciiDigit(s.front()))
            {
                const int d = static_cast<int>(ToAscii(s.front()) - '0');
                if (v > (std::numeric_limits<int>::max() - d) / 10)
                    FormatError("integer overflow in format-spec");
                v = v * 10 + d;
                s.remove_prefix(1);
            }
            return v;
        }

        template <typename CharT>
        void AppendAscii(std::basic_string<CharT> &out, std::string_view ascii)
        {
            for (unsigned char c : ascii)
                out.push_back(static_cast<CharT>(c));
        }
        template <typename CharT>
        void AppendAscii(std::basic_string<CharT> &out, char ch, std::size_t n)
        {
            out.append(n, static_cast<CharT>(static_cast<unsigned char>(ch)));
        }

        template <typename CharT>
        struct StdFormatSpec
        {
            CharT fill = CharT{' '};
            char align = 0;
            char sign = '-';
            bool negativeZeroAsPositive = false;
            bool alternate = false;
            bool zeroPad = false;
            int width = -1;
            int widthArg = -1;
            int precision = -1;
            int precisionArg = -1;
            bool localized = false;
            char type = 0;
            // chrono / range extras stored as raw remaining for specialized parsers
            std::basic_string_view<CharT> chronoSpecs{};
            bool rangeNoBrackets = false;
            char rangeType = 0; // 0, 'm', 's', 'S' for ?s
            bool rangeHasUnderlying = false;
            std::basic_string_view<CharT> underlyingSpec{};
            char tupleType = 0; // 0, 'm', 'n'
            char pathType = 0;  // 0, 'g', 'n', 'd'
            bool debugString = false;
        };

        template <typename CharT>
        int ParseNestedArgId(std::basic_string_view<CharT> &s, int &autoIndex, bool &usedAuto, bool &usedManual)
        {
            if (s.empty() || s.front() != CharT{'{'})
                FormatError("expected '{' in nested replacement field");
            s.remove_prefix(1);
            int id = -1;
            if (!s.empty() && IsAsciiDigit(s.front()))
            {
                id = ParseNonnegInt(s);
                usedManual = true;
                if (usedAuto)
                    FormatError("cannot mix automatic and manual argument indexing");
            }
            else
            {
                usedAuto = true;
                if (usedManual)
                    FormatError("cannot mix automatic and manual argument indexing");
                id = autoIndex++;
            }
            if (s.empty() || s.front() != CharT{'}'})
                FormatError("unclosed nested replacement field");
            s.remove_prefix(1);
            return id;
        }

        template <typename CharT>
        StdFormatSpec<CharT> ParseStdFormatSpec(std::basic_string_view<CharT> s, int &autoIndex, bool &usedAuto,
                                                bool &usedManual)
        {
            StdFormatSpec<CharT> spec{};
            if (s.empty())
                return spec;

            if (s.size() >= 2 && (s[1] == CharT{'<'} || s[1] == CharT{'>'} || s[1] == CharT{'^'}))
            {
                if (s[0] == CharT{'{'} || s[0] == CharT{'}'})
                    FormatError("fill character cannot be '{' or '}'");
                spec.fill = s[0];
                spec.align = ToAscii(s[1]);
                s.remove_prefix(2);
            }
            else if (s[0] == CharT{'<'} || s[0] == CharT{'>'} || s[0] == CharT{'^'})
            {
                spec.align = ToAscii(s[0]);
                s.remove_prefix(1);
            }

            if (!s.empty() && (s[0] == CharT{'+'} || s[0] == CharT{'-'} || s[0] == CharT{' '}))
            {
                spec.sign = ToAscii(s[0]);
                s.remove_prefix(1);
            }
            if (!s.empty() && s[0] == CharT{'z'})
            {
                spec.negativeZeroAsPositive = true;
                s.remove_prefix(1);
            }
            if (!s.empty() && s[0] == CharT{'#'})
            {
                spec.alternate = true;
                s.remove_prefix(1);
            }
            if (!s.empty() && s[0] == CharT{'0'})
            {
                spec.zeroPad = true;
                s.remove_prefix(1);
            }
            if (!s.empty() && s[0] == CharT{'{'})
                spec.widthArg = ParseNestedArgId(s, autoIndex, usedAuto, usedManual);
            else if (!s.empty() && IsAsciiDigit(s[0]))
            {
                const int w = ParseNonnegInt(s);
                if (w == 0)
                    FormatError("width must be a positive integer");
                spec.width = w;
            }
            if (!s.empty() && s[0] == CharT{'.'})
            {
                s.remove_prefix(1);
                if (s.empty())
                    FormatError("missing precision");
                if (s[0] == CharT{'{'})
                    spec.precisionArg = ParseNestedArgId(s, autoIndex, usedAuto, usedManual);
                else
                    spec.precision = ParseNonnegInt(s);
            }
            if (!s.empty() && s[0] == CharT{'L'})
            {
                spec.localized = true;
                s.remove_prefix(1);
            }
            if (!s.empty())
            {
                static constexpr std::string_view kTypes = "aAbBcdeEfFgGopPsxX?";
                const char t = ToAscii(s[0]);
                if (kTypes.find(t) == std::string_view::npos)
                    FormatError("invalid type specifier");
                spec.type = t;
                s.remove_prefix(1);
            }
            if (!s.empty())
                FormatError("unexpected characters in format-spec");
            if (spec.align != 0)
                spec.zeroPad = false;
            return spec;
        }

        template <typename CharT>
        void ApplyAlign(std::basic_string<CharT> &out, StdFormatSpec<CharT> spec, std::size_t contentBegin, char defAlign)
        {
            if (spec.width < 0)
                return;
            const auto width = static_cast<std::size_t>(spec.width);
            const auto contentSize = out.size() - contentBegin;
            if (contentSize >= width)
                return;
            const auto pad = width - contentSize;
            char align = spec.align == 0 ? defAlign : spec.align;
            std::basic_string<CharT> body = out.substr(contentBegin);
            out.resize(contentBegin);
            if (align == '<')
            {
                out += body;
                out.append(pad, spec.fill);
            }
            else if (align == '^')
            {
                const auto left = pad / 2;
                out.append(left, spec.fill);
                out += body;
                out.append(pad - left, spec.fill);
            }
            else
            {
                out.append(pad, spec.fill);
                out += body;
            }
        }

        template <typename Int>
        std::string IntToChars(Int v, int base, bool upper)
        {
            char buf[128];
            std::to_chars_result r{};
            if (base == 10)
                r = std::to_chars(buf, buf + sizeof(buf), v);
            else
                r = std::to_chars(buf, buf + sizeof(buf), v, base);
            if (r.ec != std::errc{})
                FormatError("to_chars failed");
            std::string s(buf, r.ptr);
            if (upper)
                for (char &c : s)
                    if (c >= 'a' && c <= 'f')
                        c = static_cast<char>(c - 'a' + 'A');
            return s;
        }

        inline void InsertThousands(std::string &digits, char sep)
        {
            if (digits.empty())
                return;
            std::string out;
            out.reserve(digits.size() + digits.size() / 3);
            const int n = static_cast<int>(digits.size());
            for (int i = 0; i < n; ++i)
            {
                if (i > 0 && (n - i) % 3 == 0)
                    out.push_back(sep);
                out.push_back(digits[static_cast<std::size_t>(i)]);
            }
            digits.swap(out);
        }

        template <typename CharT, typename Int>
        void FormatIntegerTo(std::basic_string<CharT> &out, Int value, StdFormatSpec<CharT> spec)
        {
            const char type = spec.type == 0 ? 'd' : spec.type;
            if (type == 'c')
            {
                if (spec.precision >= 0 || spec.precisionArg >= 0)
                    FormatError("precision not allowed for integer type 'c'");
                using U = std::make_unsigned_t<std::conditional_t<std::is_same_v<Int, bool>, unsigned, Int>>;
                const auto uv = static_cast<U>(value);
                if (uv > 0x7F)
                    FormatError("type 'c' only supports ASCII code points in this implementation");
                const auto begin = out.size();
                out.push_back(static_cast<CharT>(uv));
                ApplyAlign(out, spec, begin, '>');
                return;
            }
            if (!(type == 'd' || type == 'b' || type == 'B' || type == 'o' || type == 'x' || type == 'X'))
                FormatError("invalid type for integer");
            if (spec.precision >= 0 || spec.precisionArg >= 0)
                FormatError("precision not allowed for integer arguments");

            const bool neg = value < Int{} && type == 'd';
            using U = std::make_unsigned_t<std::conditional_t<std::is_same_v<Int, bool>, int, Int>>;
            U mag{};
            if constexpr (std::is_signed_v<Int>)
                mag = neg ? static_cast<U>(0) - static_cast<U>(value) : static_cast<U>(value);
            else
                mag = static_cast<U>(value);

            int base = 10;
            bool upper = false;
            std::string prefix;
            switch (type)
            {
            case 'b':
                base = 2;
                if (spec.alternate)
                    prefix = "0b";
                break;
            case 'B':
                base = 2;
                upper = true;
                if (spec.alternate)
                    prefix = "0B";
                break;
            case 'o':
                base = 8;
                if (spec.alternate && mag != 0)
                    prefix = "0";
                break;
            case 'x':
                base = 16;
                if (spec.alternate)
                    prefix = "0x";
                break;
            case 'X':
                base = 16;
                upper = true;
                if (spec.alternate)
                    prefix = "0X";
                break;
            default:
                break;
            }
            std::string digits = IntToChars(mag, base, upper);
            if (spec.localized && type == 'd')
            {
                try
                {
                    const char sep = std::use_facet<std::numpunct<char>>(std::locale()).thousands_sep();
                    if (sep)
                        InsertThousands(digits, sep);
                }
                catch (...)
                {
                }
            }
            std::string signStr;
            if (neg)
                signStr = "-";
            else if (spec.sign == '+')
                signStr = "+";
            else if (spec.sign == ' ')
                signStr = " ";

            const auto begin = out.size();
            if (spec.zeroPad && spec.width > 0 && spec.align == 0)
            {
                AppendAscii(out, signStr);
                AppendAscii(out, prefix);
                const auto used = signStr.size() + prefix.size() + digits.size();
                if (static_cast<int>(used) < spec.width)
                    AppendAscii(out, '0', static_cast<std::size_t>(spec.width) - used);
                AppendAscii(out, digits);
            }
            else
            {
                AppendAscii(out, signStr);
                AppendAscii(out, prefix);
                AppendAscii(out, digits);
                ApplyAlign(out, spec, begin, '>');
            }
        }

        template <typename CharT>
        void FormatFloatTo(std::basic_string<CharT> &out, long double value, StdFormatSpec<CharT> spec)
        {
            char type = spec.type == 0 ? 'g' : spec.type;
            if (!(type == 'a' || type == 'A' || type == 'e' || type == 'E' || type == 'f' || type == 'F' || type == 'g' ||
                  type == 'G'))
                FormatError("invalid type for floating-point");
            if (spec.negativeZeroAsPositive && value == 0.0L && std::signbit(value))
                value = 0.0L;

            const bool neg = std::signbit(value) && !std::isnan(value);
            const long double mag = neg ? -value : value;
            std::string signStr;
            if (neg)
                signStr = "-";
            else if (spec.sign == '+')
                signStr = "+";
            else if (spec.sign == ' ')
                signStr = " ";

            auto emitSpecial = [&](const char *lower, const char *upper) {
                const auto begin = out.size();
                AppendAscii(out, signStr);
                AppendAscii(out, (type == 'A' || type == 'E' || type == 'F' || type == 'G') ? upper : lower);
                ApplyAlign(out, spec, begin, '>');
            };
            if (std::isnan(mag))
            {
                emitSpecial("nan", "NAN");
                return;
            }
            if (std::isinf(mag))
            {
                emitSpecial("inf", "INF");
                return;
            }

            std::string body;
            if (type == 'a' || type == 'A')
            {
                // Match std::format: std::to_chars(..., chars_format::hex[, precision])
                char buf[128]{};
                std::to_chars_result r{};
                const double dv = static_cast<double>(mag);
                if (spec.precision < 0)
                    r = std::to_chars(buf, buf + sizeof(buf), dv, std::chars_format::hex);
                else
                    r = std::to_chars(buf, buf + sizeof(buf), dv, std::chars_format::hex, spec.precision);
                if (r.ec != std::errc{})
                    FormatError("float hex format failed");
                body.assign(buf, r.ptr);
                if (type == 'A')
                    for (char &c : body)
                        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            }
            else
            {
                int prec = spec.precision < 0 ? 6 : spec.precision;
                std::ostringstream oss;
                try
                {
                    oss.imbue(spec.localized ? std::locale() : std::locale::classic());
                }
                catch (...)
                {
                    oss.imbue(std::locale::classic());
                }
                if (spec.alternate)
                    oss << std::showpoint;
                oss << std::setprecision(prec);
                switch (type)
                {
                case 'e':
                    oss << std::scientific << std::nouppercase << static_cast<double>(mag);
                    break;
                case 'E':
                    oss << std::scientific << std::uppercase << static_cast<double>(mag);
                    break;
                case 'f':
                    oss << std::fixed << std::nouppercase << static_cast<double>(mag);
                    break;
                case 'F':
                    oss << std::fixed << std::uppercase << static_cast<double>(mag);
                    break;
                case 'g':
                    oss << std::defaultfloat << std::nouppercase << static_cast<double>(mag);
                    break;
                case 'G':
                    oss << std::defaultfloat << std::uppercase << static_cast<double>(mag);
                    break;
                default:
                    break;
                }
                body = oss.str();
            }

            const auto begin = out.size();
            if (spec.zeroPad && spec.width > 0 && spec.align == 0)
            {
                AppendAscii(out, signStr);
                const auto used = signStr.size() + body.size();
                if (static_cast<int>(used) < spec.width)
                    AppendAscii(out, '0', static_cast<std::size_t>(spec.width) - used);
                AppendAscii(out, body);
            }
            else
            {
                AppendAscii(out, signStr);
                AppendAscii(out, body);
                ApplyAlign(out, spec, begin, '>');
            }
        }

        template <typename CharT>
        std::basic_string<CharT> DebugEscape(std::basic_string_view<CharT> s)
        {
            std::basic_string<CharT> out;
            out.push_back(CharT{'"'});
            for (CharT ch : s)
            {
                const auto u = static_cast<std::uint32_t>(ch);
                if (ch == CharT{'"'})
                    AppendAscii(out, "\\\"");
                else if (ch == CharT{'\\'})
                    AppendAscii(out, "\\\\");
                else if (ch == CharT{'\n'})
                    AppendAscii(out, "\\n");
                else if (ch == CharT{'\r'})
                    AppendAscii(out, "\\r");
                else if (ch == CharT{'\t'})
                    AppendAscii(out, "\\t");
                else if (u < 0x20 || u == 0x7F)
                {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\x%02x", static_cast<unsigned>(u & 0xFF));
                    AppendAscii(out, buf);
                }
                else
                    out.push_back(ch);
            }
            out.push_back(CharT{'"'});
            return out;
        }

        template <typename CharT>
        void FormatStringTo(std::basic_string<CharT> &out, std::basic_string<CharT> s, StdFormatSpec<CharT> spec)
        {
            const char type = spec.type == 0 ? 's' : spec.type;
            if (!(type == 's' || type == '?'))
                FormatError("invalid type for string");
            if (type == '?')
                s = DebugEscape(std::basic_string_view<CharT>(s));
            if (spec.precision >= 0 && static_cast<std::size_t>(spec.precision) < s.size())
                s.resize(static_cast<std::size_t>(spec.precision));
            const auto begin = out.size();
            out += s;
            ApplyAlign(out, spec, begin, '<');
        }

        template <typename CharT>
        void FormatPointerTo(std::basic_string<CharT> &out, const void *p, StdFormatSpec<CharT> spec)
        {
            char type = spec.type == 0 ? 'p' : spec.type;
            if (!(type == 'p' || type == 'P'))
                FormatError("invalid type for pointer");
            if (spec.precision >= 0 || spec.precisionArg >= 0)
                FormatError("precision not allowed for pointer");
            std::ostringstream oss;
            // Match std::format: p -> 0x + lowercase digits; P -> 0X + uppercase digits
            oss << (type == 'P' ? "0X" : "0x") << std::hex
                << (type == 'P' ? std::uppercase : std::nouppercase)
                << reinterpret_cast<std::uintptr_t>(p);
            const auto begin = out.size();
            AppendAscii(out, oss.str());
            ApplyAlign(out, spec, begin, '>');
        }

        template <typename FmtChar, typename NameChar>
        std::basic_string<FmtChar> FormatArgNameAs(std::basic_string_view<NameChar> name)
        {
            if constexpr (std::is_same_v<FmtChar, NameChar>)
                return std::basic_string<FmtChar>(name);
            else
                return ToStringAs<std::basic_string<FmtChar>>(name);
        }

        template <typename CharT>
        bool NameEquals(std::basic_string_view<CharT> a, std::basic_string_view<CharT> b)
        {
            return a == b;
        }

        template <typename T>
        inline constexpr bool IsCharTypeV =
            std::is_same_v<T, char> || std::is_same_v<T, wchar_t> || std::is_same_v<T, char16_t> ||
            std::is_same_v<T, char32_t>
#ifdef __cpp_char8_t
            || std::is_same_v<T, char8_t>
#endif
            ;

        template <typename T>
        struct IsStdStringLike : std::false_type
        {
        };
        template <typename C, typename Tr, typename A>
        struct IsStdStringLike<std::basic_string<C, Tr, A>> : std::true_type
        {
        };
        template <typename C, typename Tr>
        struct IsStdStringLike<std::basic_string_view<C, Tr>> : std::true_type
        {
        };

        template <typename Tuple>
        int ResolveDynamicInt(const Tuple &args, int argId)
        {
            if (argId < 0 || argId >= static_cast<int>(std::tuple_size_v<std::decay_t<Tuple>>))
                FormatError("argument index out of range");
            int result = -1;
            bool ok = false;
            auto tryOne = [&]<std::size_t I>() {
                if (static_cast<int>(I) != argId)
                    return;
                const auto &v = std::get<I>(args);
                using V = std::decay_t<decltype(v)>;
                if constexpr (IsFormatArg<V>::value)
                    FormatError("width/precision argument is not an integer");
                else if constexpr (std::is_integral_v<V> && !std::is_same_v<V, bool> && !IsCharTypeV<V>)
                {
                    if (v < 0)
                        FormatError("width/precision argument must be nonnegative");
                    result = static_cast<int>(v);
                    ok = true;
                }
                else
                    FormatError("width/precision argument is not an integer");
            };
            [&]<std::size_t... I>(std::index_sequence<I...>) {
                (tryOne.template operator()<I>(), ...);
            }(std::make_index_sequence<std::tuple_size_v<std::decay_t<Tuple>>>{});
            if (!ok)
                FormatError("failed to resolve dynamic width/precision");
            return result;
        }

        template <typename CharT, typename Tuple>
        void ResolveDynamic(StdFormatSpec<CharT> &spec, const Tuple &args)
        {
            if (spec.widthArg >= 0)
                spec.width = ResolveDynamicInt(args, spec.widthArg);
            if (spec.precisionArg >= 0)
                spec.precision = ResolveDynamicInt(args, spec.precisionArg);
        }

        // Forward: format one value with raw spec view
        template <typename CharT, typename T, typename Tuple>
        void FormatValueWithSpec(std::basic_string<CharT> &out, const T &value, std::basic_string_view<CharT> specView,
                                 int &autoIndex, bool &usedAuto, bool &usedManual, const Tuple &args);

        template <typename CharT>
        std::basic_string<CharT> ToBasicString(std::string_view s)
        {
            std::basic_string<CharT> out;
            AppendAscii(out, s);
            return out;
        }

        template <typename CharT, typename T>
        std::basic_string<CharT> ValueAsBasicString(const T &value)
        {
            if constexpr (std::is_same_v<std::decay_t<T>, std::basic_string<CharT>>)
                return value;
            else if constexpr (std::is_same_v<std::decay_t<T>, std::basic_string_view<CharT>>)
                return std::basic_string<CharT>(value);
            else
                return ToBasicString<CharT>(ToStringImpl(value).string());
        }
    } // namespace _Detail

    /** @addtogroup CuStrFormatter 内置 Formatter 特化
     *  @brief @c Format / @c FormatTo 使用的内置 @c Formatter 特化（说明符语义接近 C++20 @c std::format ）。
     *  @{ */

    /** @brief 整数类型（除 @c bool 与字符类型）的格式化。 */
    template <typename T, typename CharT>
        requires(std::is_integral_v<T> && !std::is_same_v<T, bool> && !_Detail::IsCharTypeV<T>)
    struct Formatter<T, CharT>
    {
        /** @brief 已解析的格式说明符状态。 */
        _Detail::StdFormatSpec<CharT> spec{};
        /** @brief 解析占位符内的格式说明符。
         *  @tparam ParseContext 解析上下文类型。
         *  @param[in,out] ctx 解析上下文。
         *  @return 说明符消费完毕后的迭代器。 */
        template <typename ParseContext>
        constexpr typename ParseContext::iterator parse(ParseContext &ctx)
        {
            auto s = std::basic_string_view<CharT>(ctx.begin(), ctx.end());
            int autoIndex = 0;
            bool usedAuto = false, usedManual = false;
            // width nested fields use FormatToImpl's indices — stored as widthArg; resolved later
            spec = _Detail::ParseStdFormatSpec(s, autoIndex, usedAuto, usedManual);
            // consume all
            return ctx.end();
        }
        /** @brief 将值按 @c spec 格式化写入输出迭代器。
         *  @tparam FormatContext 输出上下文类型。
         *  @param[in] v 待格式化的值。
         *  @param[in,out] ctx 输出上下文。
         *  @return 写入后的输出迭代器。 */
        template <typename FormatContext>
        typename FormatContext::iterator format(const T &v, FormatContext &ctx) const
        {
            std::basic_string<CharT> tmp;
            auto sp = spec;
            _Detail::FormatIntegerTo(tmp, v, sp);
            auto out = ctx.out();
            out = std::copy(tmp.begin(), tmp.end(), out);
            return out;
        }
        /** @brief 注入已解析的说明符（供 @c FormatToImpl 复用）。
         *  @param[in] s 说明符状态。 */
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };

    /** @brief 浮点类型的格式化。 */
    template <typename T, typename CharT>
        requires std::is_floating_point_v<T>
    struct Formatter<T, CharT>
    {
        /** @brief 已解析的格式说明符状态。 */
        _Detail::StdFormatSpec<CharT> spec{};
        /** @brief 解析占位符内的格式说明符。
         *  @tparam ParseContext 解析上下文类型。
         *  @param[in,out] ctx 解析上下文。
         *  @return 说明符消费完毕后的迭代器。 */
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            auto s = std::basic_string_view<CharT>(ctx.begin(), ctx.end());
            int a = 0;
            bool ua = false, um = false;
            spec = _Detail::ParseStdFormatSpec(s, a, ua, um);
            return ctx.end();
        }
        /** @brief 将值按 @c spec 格式化写入输出迭代器。
         *  @tparam FormatContext 输出上下文类型。
         *  @param[in] v 待格式化的值。
         *  @param[in,out] ctx 输出上下文。
         *  @return 写入后的输出迭代器。 */
        template <typename FormatContext>
        typename FormatContext::iterator format(const T &v, FormatContext &ctx) const
        {
            std::basic_string<CharT> tmp;
            _Detail::FormatFloatTo(tmp, static_cast<long double>(v), spec);
            return std::copy(tmp.begin(), tmp.end(), ctx.out());
        }
        /** @brief 注入已解析的说明符（供 @c FormatToImpl 复用）。
         *  @param[in] s 说明符状态。 */
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };

    /** @brief @c bool 的格式化（@c true/false 或整型 0/1 ）。 */
    template <typename CharT>
    struct Formatter<bool, CharT>
    {
        /** @brief 已解析的格式说明符状态。 */
        _Detail::StdFormatSpec<CharT> spec{};
        /** @brief 解析占位符内的格式说明符。
         *  @tparam ParseContext 解析上下文类型。
         *  @param[in,out] ctx 解析上下文。
         *  @return 说明符消费完毕后的迭代器。 */
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            auto s = std::basic_string_view<CharT>(ctx.begin(), ctx.end());
            int a = 0;
            bool ua = false, um = false;
            spec = _Detail::ParseStdFormatSpec(s, a, ua, um);
            return ctx.end();
        }
        /** @brief 将 @c bool 格式化写入输出迭代器。
         *  @tparam FormatContext 输出上下文类型。
         *  @param[in] v 布尔值。
         *  @param[in,out] ctx 输出上下文。
         *  @return 写入后的输出迭代器。 */
        template <typename FormatContext>
        typename FormatContext::iterator format(const bool &v, FormatContext &ctx) const
        {
            std::basic_string<CharT> tmp;
            if (spec.type == 0 || spec.type == 's')
                _Detail::FormatStringTo(tmp, _Detail::ToBasicString<CharT>(v ? "true" : "false"), spec);
            else
                _Detail::FormatIntegerTo(tmp, v ? 1 : 0, spec);
            return std::copy(tmp.begin(), tmp.end(), ctx.out());
        }
        /** @brief 注入已解析的说明符（供 @c FormatToImpl 复用）。
         *  @param[in] s 说明符状态。 */
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };

    /** @brief 单字符标量类型的格式化。 */
    template <typename T, typename CharT>
        requires(_Detail::IsCharTypeV<T>)
    struct Formatter<T, CharT>
    {
        /** @brief 已解析的格式说明符状态。 */
        _Detail::StdFormatSpec<CharT> spec{};
        /** @brief 解析占位符内的格式说明符。
         *  @tparam ParseContext 解析上下文类型。
         *  @param[in,out] ctx 解析上下文。
         *  @return 说明符消费完毕后的迭代器。 */
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            auto s = std::basic_string_view<CharT>(ctx.begin(), ctx.end());
            int a = 0;
            bool ua = false, um = false;
            spec = _Detail::ParseStdFormatSpec(s, a, ua, um);
            return ctx.end();
        }
        /** @brief 将值按 @c spec 格式化写入输出迭代器。
         *  @tparam FormatContext 输出上下文类型。
         *  @param[in] v 待格式化的值。
         *  @param[in,out] ctx 输出上下文。
         *  @return 写入后的输出迭代器。 */
        template <typename FormatContext>
        typename FormatContext::iterator format(const T &v, FormatContext &ctx) const
        {
            std::basic_string<CharT> tmp;
            if (spec.type == 0 || spec.type == 'c' || spec.type == 's')
            {
                auto sp = spec;
                if (sp.type == 'c')
                    sp.type = 's';
                _Detail::FormatStringTo(tmp, _Detail::ValueAsBasicString<CharT>(v), sp);
            }
            else
                _Detail::FormatIntegerTo(tmp, static_cast<std::uint32_t>(static_cast<char32_t>(v)), spec);
            return std::copy(tmp.begin(), tmp.end(), ctx.out());
        }
        /** @brief 注入已解析的说明符（供 @c FormatToImpl 复用）。
         *  @param[in] s 说明符状态。 */
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };

    /** @brief 与格式串同字符类型的 @c basic_string 。 */
    template <typename CharT>
    struct Formatter<std::basic_string<CharT>, CharT>
    {
        /** @brief 已解析的格式说明符状态。 */
        _Detail::StdFormatSpec<CharT> spec{};
        /** @brief 解析占位符内的格式说明符。
         *  @tparam ParseContext 解析上下文类型。
         *  @param[in,out] ctx 解析上下文。
         *  @return 说明符消费完毕后的迭代器。 */
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            auto s = std::basic_string_view<CharT>(ctx.begin(), ctx.end());
            int a = 0;
            bool ua = false, um = false;
            spec = _Detail::ParseStdFormatSpec(s, a, ua, um);
            return ctx.end();
        }
        /** @brief 将字符串格式化写入输出迭代器。
         *  @tparam FormatContext 输出上下文类型。
         *  @param[in] v 字符串值。
         *  @param[in,out] ctx 输出上下文。
         *  @return 写入后的输出迭代器。 */
        template <typename FormatContext>
        typename FormatContext::iterator format(const std::basic_string<CharT> &v, FormatContext &ctx) const
        {
            std::basic_string<CharT> tmp;
            _Detail::FormatStringTo(tmp, v, spec);
            return std::copy(tmp.begin(), tmp.end(), ctx.out());
        }
        /** @brief 注入已解析的说明符（供 @c FormatToImpl 复用）。
         *  @param[in] s 说明符状态。 */
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };

    /** @brief 与格式串同字符类型的 @c basic_string_view 。 */
    template <typename CharT>
    struct Formatter<std::basic_string_view<CharT>, CharT>
    {
        /** @brief 已解析的格式说明符状态。 */
        _Detail::StdFormatSpec<CharT> spec{};
        /** @brief 解析占位符内的格式说明符。
         *  @tparam ParseContext 解析上下文类型。
         *  @param[in,out] ctx 解析上下文。
         *  @return 说明符消费完毕后的迭代器。 */
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            auto s = std::basic_string_view<CharT>(ctx.begin(), ctx.end());
            int a = 0;
            bool ua = false, um = false;
            spec = _Detail::ParseStdFormatSpec(s, a, ua, um);
            return ctx.end();
        }
        /** @brief 将字符串视图格式化写入输出迭代器。
         *  @tparam FormatContext 输出上下文类型。
         *  @param[in] v 字符串视图。
         *  @param[in,out] ctx 输出上下文。
         *  @return 写入后的输出迭代器。 */
        template <typename FormatContext>
        typename FormatContext::iterator format(const std::basic_string_view<CharT> &v, FormatContext &ctx) const
        {
            std::basic_string<CharT> tmp;
            _Detail::FormatStringTo(tmp, std::basic_string<CharT>(v), spec);
            return std::copy(tmp.begin(), tmp.end(), ctx.out());
        }
        /** @brief 注入已解析的说明符（供 @c FormatToImpl 复用）。
         *  @param[in] s 说明符状态。 */
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };

    /** @brief 与格式串同编码的 C 字符串（@c const CharT * ）。 */
    template <typename CharT>
    struct Formatter<const CharT *, CharT>
    {
        /** @brief 已解析的格式说明符状态。 */
        _Detail::StdFormatSpec<CharT> spec{};
        /** @brief 解析占位符内的格式说明符。
         *  @tparam ParseContext 解析上下文类型。
         *  @param[in,out] ctx 解析上下文。
         *  @return 说明符消费完毕后的迭代器。 */
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            auto s = std::basic_string_view<CharT>(ctx.begin(), ctx.end());
            int a = 0;
            bool ua = false, um = false;
            spec = _Detail::ParseStdFormatSpec(s, a, ua, um);
            return ctx.end();
        }
        /** @brief 将 C 字符串格式化写入输出迭代器。
         *  @tparam FormatContext 输出上下文类型。
         *  @param[in] v 以空字符结尾的字符串。
         *  @param[in,out] ctx 输出上下文。
         *  @return 写入后的输出迭代器。 */
        template <typename FormatContext>
        typename FormatContext::iterator format(const CharT *v, FormatContext &ctx) const
        {
            std::basic_string<CharT> tmp;
            if (spec.type == 'p' || spec.type == 'P')
                _Detail::FormatPointerTo(tmp, static_cast<const void *>(v), spec);
            else
                _Detail::FormatStringTo(tmp, v ? std::basic_string<CharT>(v) : std::basic_string<CharT>{}, spec);
            return std::copy(tmp.begin(), tmp.end(), ctx.out());
        }
        /** @brief 注入已解析的说明符（供 @c FormatToImpl 复用）。
         *  @param[in] s 说明符状态。 */
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };

    /** @brief 可修改 C 字符串指针，委托 @c Formatter<const CharT*, CharT> 。 */
    template <typename CharT>
    struct Formatter<CharT *, CharT> : Formatter<const CharT *, CharT>
    {
    };

    /** @brief 异编码 @c basic_string （经 @c ToString 转换后写入格式串编码）。 */
    template <typename OtherChar, typename CharT>
        requires(!std::is_same_v<OtherChar, CharT>)
    struct Formatter<std::basic_string<OtherChar>, CharT>
    {
        /** @brief 已解析的格式说明符状态。 */
        _Detail::StdFormatSpec<CharT> spec{};
        /** @brief 解析占位符内的格式说明符。
         *  @tparam ParseContext 解析上下文类型。
         *  @param[in,out] ctx 解析上下文。
         *  @return 说明符消费完毕后的迭代器。 */
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            auto s = std::basic_string_view<CharT>(ctx.begin(), ctx.end());
            int a = 0;
            bool ua = false, um = false;
            spec = _Detail::ParseStdFormatSpec(s, a, ua, um);
            return ctx.end();
        }
        /** @brief 将异编码字符串格式化写入输出迭代器。
         *  @tparam FormatContext 输出上下文类型。
         *  @param[in] v 源字符串。
         *  @param[in,out] ctx 输出上下文。
         *  @return 写入后的输出迭代器。 */
        template <typename FormatContext>
        typename FormatContext::iterator format(const std::basic_string<OtherChar> &v, FormatContext &ctx) const
        {
            std::basic_string<CharT> tmp;
            _Detail::FormatStringTo(tmp, _Detail::ValueAsBasicString<CharT>(v), spec);
            return std::copy(tmp.begin(), tmp.end(), ctx.out());
        }
        /** @brief 注入已解析的说明符（供 @c FormatToImpl 复用）。
         *  @param[in] s 说明符状态。 */
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };

    /** @brief 空指针的指针格式化。 */
    template <typename CharT>
    struct Formatter<std::nullptr_t, CharT>
    {
        /** @brief 已解析的格式说明符状态。 */
        _Detail::StdFormatSpec<CharT> spec{};
        /** @brief 解析占位符内的格式说明符。
         *  @tparam ParseContext 解析上下文类型。
         *  @param[in,out] ctx 解析上下文。
         *  @return 说明符消费完毕后的迭代器。 */
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            auto s = std::basic_string_view<CharT>(ctx.begin(), ctx.end());
            int a = 0;
            bool ua = false, um = false;
            spec = _Detail::ParseStdFormatSpec(s, a, ua, um);
            return ctx.end();
        }
        /** @brief 将空指针字面量格式化为 null。
         *  @tparam FormatContext 输出上下文类型。
         *  @param[in,out] ctx 输出上下文。
         *  @return 写入后的输出迭代器。 */
        template <typename FormatContext>
        typename FormatContext::iterator format(std::nullptr_t, FormatContext &ctx) const
        {
            std::basic_string<CharT> tmp;
            _Detail::FormatPointerTo(tmp, nullptr, spec);
            return std::copy(tmp.begin(), tmp.end(), ctx.out());
        }
        /** @brief 注入已解析的说明符（供 @c FormatToImpl 复用）。
         *  @param[in] s 说明符状态。 */
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };

    /** @brief 非字符指针类型的指针格式化。 */
    template <typename T, typename CharT>
        requires(std::is_pointer_v<T> && !std::is_same_v<std::remove_cv_t<std::remove_pointer_t<T>>, CharT> &&
                 !std::is_same_v<std::remove_cv_t<std::remove_pointer_t<T>>, char> &&
                 !std::is_same_v<std::remove_cv_t<std::remove_pointer_t<T>>, wchar_t> &&
                 !std::is_same_v<std::remove_cv_t<std::remove_pointer_t<T>>, char16_t> &&
                 !std::is_same_v<std::remove_cv_t<std::remove_pointer_t<T>>, char32_t>)
    struct Formatter<T, CharT>
    {
        /** @brief 已解析的格式说明符状态。 */
        _Detail::StdFormatSpec<CharT> spec{};
        /** @brief 解析占位符内的格式说明符。
         *  @tparam ParseContext 解析上下文类型。
         *  @param[in,out] ctx 解析上下文。
         *  @return 说明符消费完毕后的迭代器。 */
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            auto s = std::basic_string_view<CharT>(ctx.begin(), ctx.end());
            int a = 0;
            bool ua = false, um = false;
            spec = _Detail::ParseStdFormatSpec(s, a, ua, um);
            return ctx.end();
        }
        /** @brief 按枚举底层整数格式化。
         *  @tparam FormatContext 输出上下文类型。
         *  @param[in] v 枚举值。
         *  @param[in,out] ctx 输出上下文。
         *  @return 写入后的输出迭代器。 */
        template <typename FormatContext>
        typename FormatContext::iterator format(T v, FormatContext &ctx) const
        {
            std::basic_string<CharT> tmp;
            _Detail::FormatPointerTo(tmp, reinterpret_cast<const void *>(v), spec);
            return std::copy(tmp.begin(), tmp.end(), ctx.out());
        }
        /** @brief 注入已解析的说明符（供 @c FormatToImpl 复用）。
         *  @param[in] s 说明符状态。 */
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };

    /** @brief @c char 窄 C 字符串在宽/UTF 格式串下的格式化。 */
    template <typename CharT>
        requires(!std::is_same_v<CharT, char>)
    struct Formatter<const char *, CharT>
    {
        /** @brief 已解析的格式说明符状态。 */
        _Detail::StdFormatSpec<CharT> spec{};
        /** @brief 解析占位符内的格式说明符。
         *  @tparam ParseContext 解析上下文类型。
         *  @param[in,out] ctx 解析上下文。
         *  @return 说明符消费完毕后的迭代器。 */
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            auto s = std::basic_string_view<CharT>(ctx.begin(), ctx.end());
            int a = 0;
            bool ua = false, um = false;
            spec = _Detail::ParseStdFormatSpec(s, a, ua, um);
            return ctx.end();
        }
        /** @brief 将窄 C 字符串按说明符格式化。
         *  @tparam FormatContext 输出上下文类型。
         *  @param[in] v UTF-8 或本机窄字符串。
         *  @param[in,out] ctx 输出上下文。
         *  @return 写入后的输出迭代器。 */
        template <typename FormatContext>
        typename FormatContext::iterator format(const char *v, FormatContext &ctx) const
        {
            std::basic_string<CharT> tmp;
            if (spec.type == 'p' || spec.type == 'P')
                _Detail::FormatPointerTo(tmp, static_cast<const void *>(v), spec);
            else
                _Detail::FormatStringTo(tmp, _Detail::ValueAsBasicString<CharT>(v ? v : ""), spec);
            return std::copy(tmp.begin(), tmp.end(), ctx.out());
        }
        /** @brief 注入已解析的说明符（供 @c FormatToImpl 复用）。
         *  @param[in] s 说明符状态。 */
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };
    /** @brief 可修改 @c char* ，委托 @c Formatter<const char*, CharT> 。 */
    template <typename CharT>
        requires(!std::is_same_v<CharT, char>)
    struct Formatter<char *, CharT> : Formatter<const char *, CharT>
    {
    };

    /** @brief 异编码 C 字符串指针。 */
    template <typename C, typename CharT>
        requires(_Detail::IsCharTypeV<C> && !std::is_same_v<C, CharT>)
    struct Formatter<const C *, CharT>
    {
        /** @brief 已解析的格式说明符状态。 */
        _Detail::StdFormatSpec<CharT> spec{};
        /** @brief 解析占位符内的格式说明符。
         *  @tparam ParseContext 解析上下文类型。
         *  @param[in,out] ctx 解析上下文。
         *  @return 说明符消费完毕后的迭代器。 */
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            auto s = std::basic_string_view<CharT>(ctx.begin(), ctx.end());
            int a = 0;
            bool ua = false, um = false;
            spec = _Detail::ParseStdFormatSpec(s, a, ua, um);
            return ctx.end();
        }
        /** @brief 将字符指针字面量格式化。
         *  @tparam FormatContext 输出上下文类型。
         *  @param[in] v 字符序列。
         *  @param[in,out] ctx 输出上下文。
         *  @return 写入后的输出迭代器。 */
        template <typename FormatContext>
        typename FormatContext::iterator format(const C *v, FormatContext &ctx) const
        {
            std::basic_string<CharT> tmp;
            if (!v)
                _Detail::FormatStringTo(tmp, {}, spec);
            else
                _Detail::FormatStringTo(tmp, _Detail::ValueAsBasicString<CharT>(std::basic_string_view<C>(v)), spec);
            return std::copy(tmp.begin(), tmp.end(), ctx.out());
        }
        /** @brief 注入已解析的说明符（供 @c FormatToImpl 复用）。
         *  @param[in] s 说明符状态。 */
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };


    // ---- chrono ----
    namespace _Detail
    {
        template <typename CharT>
        StdFormatSpec<CharT> ParseChronoFormatSpec(std::basic_string_view<CharT> s, int &autoIndex, bool &usedAuto,
                                                   bool &usedManual)
        {
            StdFormatSpec<CharT> spec{};
            if (s.empty())
                return spec;
            // fill-and-align / width / precision / L then remainder is chrono-specs
            if (s.size() >= 2 && (s[1] == CharT{'<'} || s[1] == CharT{'>'} || s[1] == CharT{'^'}))
            {
                if (s[0] == CharT{'{'} || s[0] == CharT{'}'})
                    FormatError("fill character cannot be '{' or '}'");
                spec.fill = s[0];
                spec.align = ToAscii(s[1]);
                s.remove_prefix(2);
            }
            else if (!s.empty() && (s[0] == CharT{'<'} || s[0] == CharT{'>'} || s[0] == CharT{'^'}))
            {
                spec.align = ToAscii(s[0]);
                s.remove_prefix(1);
            }
            if (!s.empty() && s[0] == CharT{'{'})
                spec.widthArg = ParseNestedArgId(s, autoIndex, usedAuto, usedManual);
            else if (!s.empty() && IsAsciiDigit(s[0]))
            {
                spec.width = ParseNonnegInt(s);
                if (spec.width == 0)
                    FormatError("width must be a positive integer");
            }
            if (!s.empty() && s[0] == CharT{'.'})
            {
                s.remove_prefix(1);
                if (s.empty())
                    FormatError("missing precision");
                if (s[0] == CharT{'{'})
                    spec.precisionArg = ParseNestedArgId(s, autoIndex, usedAuto, usedManual);
                else
                    spec.precision = ParseNonnegInt(s);
            }
            if (!s.empty() && s[0] == CharT{'L'})
            {
                spec.localized = true;
                s.remove_prefix(1);
            }
            spec.chronoSpecs = s;
            if (spec.align != 0)
                spec.zeroPad = false;
            return spec;
        }

        template <typename CharT>
        bool ChronoSpecsContain(std::basic_string_view<CharT> specs, char letter)
        {
            for (std::size_t i = 0; i + 1 < specs.size(); ++i)
            {
                if (specs[i] == CharT{'%'} && ToAscii(specs[i + 1]) == letter)
                    return true;
            }
            return false;
        }

        template <typename CharT>
        std::basic_string<CharT> FormatChronoSpecs(const std::tm &tm, std::basic_string_view<CharT> specs,
                                                   std::string_view subsec = {})
        {
            // Expand common chrono specs via strftime by converting specs to char
            std::string fmt;
            bool appendSubAfterT = false;
            for (std::size_t i = 0; i < specs.size(); ++i)
            {
                if (specs[i] == CharT{'%'} && i + 1 < specs.size())
                {
                    fmt.push_back('%');
                    CharT m = specs[i + 1];
                    if (m == CharT{'E'} || m == CharT{'O'})
                    {
                        fmt.push_back(ToAscii(m));
                        if (i + 2 < specs.size())
                        {
                            fmt.push_back(ToAscii(specs[i + 2]));
                            i += 2;
                        }
                        else
                            ++i;
                        continue;
                    }
                    // %F %T shortcuts
                    if (m == CharT{'F'})
                    {
                        fmt.pop_back(); // drop '%' just pushed
                        fmt += "%Y-%m-%d";
                        ++i;
                        continue;
                    }
                    if (m == CharT{'T'})
                    {
                        fmt.pop_back();
                        fmt += "%H:%M:%S";
                        appendSubAfterT = !subsec.empty();
                        ++i;
                        continue;
                    }
                    fmt.push_back(ToAscii(m));
                    ++i;
                }
                else if (specs[i] == CharT{'{'} || specs[i] == CharT{'}'})
                    FormatError("invalid chrono literal");
                else
                    fmt.push_back(ToAscii(specs[i]));
            }
            char buf[128]{};
            std::string result;
            if (std::strftime(buf, sizeof(buf), fmt.c_str(), &tm) == 0 && !fmt.empty())
            {
                char buf2[256]{};
                if (std::strftime(buf2, sizeof(buf2), fmt.c_str(), &tm) == 0)
                    FormatError("strftime failed");
                result = buf2;
            }
            else
                result = buf;
            if (appendSubAfterT)
                result += subsec;
            return ToBasicString<CharT>(result);
        }

        template <typename CharT>
        StdFormatSpec<CharT> ParseRangeFormatSpec(std::basic_string_view<CharT> s, int &autoIndex, bool &usedAuto,
                                                  bool &usedManual)
        {
            StdFormatSpec<CharT> spec{};
            if (s.empty())
                return spec;
            if (s.size() >= 2 && (s[1] == CharT{'<'} || s[1] == CharT{'>'} || s[1] == CharT{'^'}))
            {
                if (s[0] == CharT{':'} || s[0] == CharT{'{'} || s[0] == CharT{'}'})
                    FormatError("invalid range fill");
                spec.fill = s[0];
                spec.align = ToAscii(s[1]);
                s.remove_prefix(2);
            }
            else if (!s.empty() && (s[0] == CharT{'<'} || s[0] == CharT{'>'} || s[0] == CharT{'^'}))
            {
                spec.align = ToAscii(s[0]);
                s.remove_prefix(1);
            }
            if (!s.empty() && s[0] == CharT{'{'})
                spec.widthArg = ParseNestedArgId(s, autoIndex, usedAuto, usedManual);
            else if (!s.empty() && IsAsciiDigit(s[0]))
            {
                spec.width = ParseNonnegInt(s);
                if (spec.width == 0)
                    FormatError("width must be a positive integer");
            }
            if (!s.empty() && s[0] == CharT{'n'})
            {
                spec.rangeNoBrackets = true;
                s.remove_prefix(1);
            }
            if (!s.empty() && s[0] == CharT{'m'})
            {
                spec.rangeType = 'm';
                s.remove_prefix(1);
            }
            else if (s.size() >= 2 && s[0] == CharT{'?'} && s[1] == CharT{'s'})
            {
                spec.rangeType = 'S';
                s.remove_prefix(2);
            }
            else if (!s.empty() && s[0] == CharT{'s'})
            {
                spec.rangeType = 's';
                s.remove_prefix(1);
            }
            if (!s.empty() && s[0] == CharT{':'})
            {
                s.remove_prefix(1);
                spec.rangeHasUnderlying = true;
                spec.underlyingSpec = s;
                s = {};
            }
            if (!s.empty())
                FormatError("unexpected characters in range-format-spec");
            return spec;
        }

        template <typename CharT>
        StdFormatSpec<CharT> ParseTupleFormatSpec(std::basic_string_view<CharT> s, int &autoIndex, bool &usedAuto,
                                                  bool &usedManual)
        {
            StdFormatSpec<CharT> spec{};
            if (s.empty())
                return spec;
            if (s.size() >= 2 && (s[1] == CharT{'<'} || s[1] == CharT{'>'} || s[1] == CharT{'^'}))
            {
                if (s[0] == CharT{':'} || s[0] == CharT{'{'} || s[0] == CharT{'}'})
                    FormatError("invalid tuple fill");
                spec.fill = s[0];
                spec.align = ToAscii(s[1]);
                s.remove_prefix(2);
            }
            else if (!s.empty() && (s[0] == CharT{'<'} || s[0] == CharT{'>'} || s[0] == CharT{'^'}))
            {
                spec.align = ToAscii(s[0]);
                s.remove_prefix(1);
            }
            if (!s.empty() && s[0] == CharT{'{'})
                spec.widthArg = ParseNestedArgId(s, autoIndex, usedAuto, usedManual);
            else if (!s.empty() && IsAsciiDigit(s[0]))
            {
                spec.width = ParseNonnegInt(s);
                if (spec.width == 0)
                    FormatError("width must be a positive integer");
            }
            if (!s.empty() && (s[0] == CharT{'m'} || s[0] == CharT{'n'}))
            {
                spec.tupleType = ToAscii(s[0]);
                s.remove_prefix(1);
            }
            if (!s.empty())
                FormatError("unexpected characters in tuple-format-spec");
            return spec;
        }

        template <typename CharT>
        StdFormatSpec<CharT> ParsePathFormatSpec(std::basic_string_view<CharT> s, int &autoIndex, bool &usedAuto,
                                                 bool &usedManual)
        {
            // treat like string then optional g/n/d type
            StdFormatSpec<CharT> spec = ParseStdFormatSpec(std::basic_string_view<CharT>{}, autoIndex, usedAuto, usedManual);
            // manual parse similar to std but allow g/n/d
            if (s.empty())
                return spec;
            // reuse std parser but type set includes g n d
            StdFormatSpec<CharT> out{};
            // copy logic lightly: parse as std without final type check, then path type
            auto rest = s;
            // use std parse by temporarily allowing — parse fill/align/width/prec then type g/n/d/?/s
            if (rest.size() >= 2 && (rest[1] == CharT{'<'} || rest[1] == CharT{'>'} || rest[1] == CharT{'^'}))
            {
                out.fill = rest[0];
                out.align = ToAscii(rest[1]);
                rest.remove_prefix(2);
            }
            else if (!rest.empty() && (rest[0] == CharT{'<'} || rest[0] == CharT{'>'} || rest[0] == CharT{'^'}))
            {
                out.align = ToAscii(rest[0]);
                rest.remove_prefix(1);
            }
            if (!rest.empty() && rest[0] == CharT{'{'})
                out.widthArg = ParseNestedArgId(rest, autoIndex, usedAuto, usedManual);
            else if (!rest.empty() && IsAsciiDigit(rest[0]))
            {
                out.width = ParseNonnegInt(rest);
                if (out.width == 0)
                    FormatError("width must be a positive integer");
            }
            if (!rest.empty() && rest[0] == CharT{'.'})
            {
                rest.remove_prefix(1);
                if (rest.empty())
                    FormatError("missing precision");
                if (rest[0] == CharT{'{'})
                    out.precisionArg = ParseNestedArgId(rest, autoIndex, usedAuto, usedManual);
                else
                    out.precision = ParseNonnegInt(rest);
            }
            if (!rest.empty())
            {
                const char t = ToAscii(rest[0]);
                if (t == 'g' || t == 'n' || t == 'd')
                    out.pathType = t;
                else if (t == 's' || t == '?')
                    out.type = t;
                else
                    FormatError("invalid path type");
                rest.remove_prefix(1);
            }
            if (!rest.empty())
                FormatError("unexpected characters in path-format-spec");
            return out;
        }
    } // namespace _Detail

    /** @brief @c std::chrono::duration 的格式化（默认计数+单位后缀，或 chrono 说明符）。 */
    template <typename Rep, typename Period, typename CharT>
    struct Formatter<std::chrono::duration<Rep, Period>, CharT>
    {
        /** @brief 已解析的格式说明符状态。 */
        _Detail::StdFormatSpec<CharT> spec{};
        /** @brief 解析占位符内的格式说明符。
         *  @tparam ParseContext 解析上下文类型。
         *  @param[in,out] ctx 解析上下文。
         *  @return 说明符消费完毕后的迭代器。 */
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            auto s = std::basic_string_view<CharT>(ctx.begin(), ctx.end());
            int a = 0;
            bool ua = false, um = false;
            spec = _Detail::ParseChronoFormatSpec(s, a, ua, um);
            if (spec.precision >= 0 && !std::is_floating_point_v<Rep>)
                FormatError("precision not allowed for this duration");
            return ctx.end();
        }
        /** @brief 将时长格式化写入输出。
         *  @tparam FormatContext 输出上下文类型。
         *  @param[in] d 时长值。
         *  @param[in,out] ctx 输出上下文。
         *  @return 写入后的输出迭代器。 */
        template <typename FormatContext>
        typename FormatContext::iterator format(const std::chrono::duration<Rep, Period> &d, FormatContext &ctx) const
        {
            std::basic_string<CharT> tmp;
            auto sp = spec;
            if (sp.chronoSpecs.empty())
            {
                _Detail::FormatIntegerTo(tmp, static_cast<std::common_type_t<Rep, long long>>(d.count()), sp);
                _Detail::AppendAscii(tmp, _Detail::DurationUnitSuffix<Period>());
            }
            else
            {
                using namespace std::chrono;
                const auto secs = duration_cast<seconds>(d);
                const auto day = seconds{86400};
                auto rem = secs % day;
                if (rem.count() < 0)
                    rem += day;
                std::tm tm{};
                tm.tm_hour = static_cast<int>(rem.count() / 3600);
                tm.tm_min = static_cast<int>((rem.count() % 3600) / 60);
                tm.tm_sec = static_cast<int>(rem.count() % 60);
                auto body = _Detail::FormatChronoSpecs<CharT>(tm, sp.chronoSpecs);
                const auto begin = tmp.size();
                tmp += body;
                if (sp.width > 0 || sp.align != 0)
                    _Detail::ApplyAlign(tmp, sp, begin, '>');
            }
            return std::copy(tmp.begin(), tmp.end(), ctx.out());
        }
        /** @brief 注入已解析的说明符（供 @c FormatToImpl 复用）。
         *  @param[in] s 说明符状态。 */
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };

    /** @brief @c system_clock 时间点的格式化。 */
    template <typename Duration, typename CharT>
    struct Formatter<std::chrono::time_point<std::chrono::system_clock, Duration>, CharT>
    {
        /** @brief 已解析的格式说明符状态。 */
        _Detail::StdFormatSpec<CharT> spec{};
        /** @brief 解析占位符内的格式说明符。
         *  @tparam ParseContext 解析上下文类型。
         *  @param[in,out] ctx 解析上下文。
         *  @return 说明符消费完毕后的迭代器。 */
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            auto s = std::basic_string_view<CharT>(ctx.begin(), ctx.end());
            int a = 0;
            bool ua = false, um = false;
            spec = _Detail::ParseChronoFormatSpec(s, a, ua, um);
            return ctx.end();
        }
        /** @brief 将系统时钟时间点按 chrono 说明符格式化。
         *  @tparam FormatContext 输出上下文类型。
         *  @param[in] tp 时间点。
         *  @param[in,out] ctx 输出上下文。
         *  @return 写入后的输出迭代器。 */
        template <typename FormatContext>
        typename FormatContext::iterator format(const std::chrono::time_point<std::chrono::system_clock, Duration> &tp,
                                               FormatContext &ctx) const
        {
            std::basic_string<CharT> tmp;
            auto sp = spec;
            std::basic_string<CharT> body;
            if (sp.chronoSpecs.empty())
                body = _Detail::ToBasicString<CharT>(_Detail::FormatSystemTimePointDefault(tp));
            else
            {
                const auto tm = _Detail::TimePointToGmtTm(tp);
                const auto sub = _Detail::FormatSubseconds(tp);
                body = _Detail::FormatChronoSpecs<CharT>(tm, sp.chronoSpecs, sub);
            }
            const auto begin = tmp.size();
            tmp += body;
            if (sp.width > 0 || sp.align != 0)
                _Detail::ApplyAlign(tmp, sp, begin, '>');
            return std::copy(tmp.begin(), tmp.end(), ctx.out());
        }
        /** @brief 注入已解析的说明符（供 @c FormatToImpl 复用）。
         *  @param[in] s 说明符状态。 */
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };

    /** @brief @c std::pair 的格式化（支持 tuple 式 @c m 说明）。 */
    template <typename T1, typename T2, typename CharT>
    struct Formatter<std::pair<T1, T2>, CharT>
    {
        /** @brief 已解析的格式说明符状态。 */
        _Detail::StdFormatSpec<CharT> spec{};
        /** @brief 解析占位符内的格式说明符。
         *  @tparam ParseContext 解析上下文类型。
         *  @param[in,out] ctx 解析上下文。
         *  @return 说明符消费完毕后的迭代器。 */
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            auto s = std::basic_string_view<CharT>(ctx.begin(), ctx.end());
            int a = 0;
            bool ua = false, um = false;
            spec = _Detail::ParseTupleFormatSpec(s, a, ua, um);
            if (spec.tupleType == 'm')
            { /* ok for pair */
            }
            return ctx.end();
        }
        /** @brief 将二元组格式化为 @c (a, b) 。
         *  @tparam FormatContext 输出上下文类型。
         *  @param[in] p 键值对。
         *  @param[in,out] ctx 输出上下文。
         *  @return 写入后的输出迭代器。 */
        template <typename FormatContext>
        typename FormatContext::iterator format(const std::pair<T1, T2> &p, FormatContext &ctx) const
        {
            std::basic_string<CharT> tmp;
            auto sp = spec;
            std::basic_string<CharT> body;
            auto fmtElem = [&](const auto &e) { return _Detail::ValueAsBasicString<CharT>(e); };
            if (sp.tupleType == 'm')
            {
                body = fmtElem(p.first);
                _Detail::AppendAscii(body, ": ");
                body += fmtElem(p.second);
            }
            else
            {
                if (sp.tupleType != 'n')
                    body.push_back(CharT{'('});
                body += fmtElem(p.first);
                _Detail::AppendAscii(body, ", ");
                body += fmtElem(p.second);
                if (sp.tupleType != 'n')
                    body.push_back(CharT{')'});
            }
            const auto begin = tmp.size();
            tmp += body;
            _Detail::ApplyAlign(tmp, sp, begin, '>');
            return std::copy(tmp.begin(), tmp.end(), ctx.out());
        }
        /** @brief 注入已解析的说明符（供 @c FormatToImpl 复用）。
         *  @param[in] s 说明符状态。 */
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };

    /** @brief @c std::tuple 的格式化。 */
    template <typename CharT, typename... Ts>
    struct Formatter<std::tuple<Ts...>, CharT>
    {
        /** @brief 已解析的格式说明符状态。 */
        _Detail::StdFormatSpec<CharT> spec{};
        /** @brief 解析占位符内的格式说明符。
         *  @tparam ParseContext 解析上下文类型。
         *  @param[in,out] ctx 解析上下文。
         *  @return 说明符消费完毕后的迭代器。 */
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            auto s = std::basic_string_view<CharT>(ctx.begin(), ctx.end());
            int a = 0;
            bool ua = false, um = false;
            spec = _Detail::ParseTupleFormatSpec(s, a, ua, um);
            if (spec.tupleType == 'm' && sizeof...(Ts) != 2)
                FormatError("tuple type 'm' requires exactly 2 elements");
            return ctx.end();
        }
        /** @brief 将元组格式化为 @c (e0, e1, ...) 。
         *  @tparam FormatContext 输出上下文类型。
         *  @param[in] t 元组值。
         *  @param[in,out] ctx 输出上下文。
         *  @return 写入后的输出迭代器。 */
        template <typename FormatContext>
        typename FormatContext::iterator format(const std::tuple<Ts...> &t, FormatContext &ctx) const
        {
            std::basic_string<CharT> tmp;
            auto sp = spec;
            std::basic_string<CharT> body;
            auto fmtElem = [&](const auto &e) { return _Detail::ValueAsBasicString<CharT>(e); };
            if (sp.tupleType == 'm')
            {
                body = fmtElem(std::get<0>(t));
                _Detail::AppendAscii(body, ": ");
                body += fmtElem(std::get<1>(t));
            }
            else
            {
                if (sp.tupleType != 'n')
                    body.push_back(CharT{'('});
                [&]<std::size_t... I>(std::index_sequence<I...>) {
                    ((body += (I == 0 ? std::basic_string<CharT>{} : _Detail::ToBasicString<CharT>(", ")),
                      body += fmtElem(std::get<I>(t))),
                     ...);
                }(std::index_sequence_for<Ts...>{});
                if (sp.tupleType != 'n')
                    body.push_back(CharT{')'});
            }
            const auto begin = tmp.size();
            tmp += body;
            _Detail::ApplyAlign(tmp, sp, begin, '>');
            return std::copy(tmp.begin(), tmp.end(), ctx.out());
        }
        /** @brief 注入已解析的说明符（供 @c FormatToImpl 复用）。
         *  @param[in] s 说明符状态。 */
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };

#ifdef __cpp_lib_ranges
    /** @brief 输入范围的格式化（集合/映射风格说明符）。 */
    template <typename R, typename CharT>
        requires(std::ranges::input_range<R> && !_Detail::IsStdStringLike<std::remove_cvref_t<R>>::value &&
                 !_Detail::IsCharTypeV<std::remove_cvref_t<R>> &&
                 !std::is_array_v<std::remove_cvref_t<R>> && !std::is_pointer_v<std::remove_cvref_t<R>> &&
                 !std::is_same_v<std::remove_cvref_t<R>, std::filesystem::path>)
    struct Formatter<R, CharT>
    {
        /** @brief 已解析的格式说明符状态。 */
        _Detail::StdFormatSpec<CharT> spec{};
        /** @brief 解析占位符内的格式说明符。
         *  @tparam ParseContext 解析上下文类型。
         *  @param[in,out] ctx 解析上下文。
         *  @return 说明符消费完毕后的迭代器。 */
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            auto s = std::basic_string_view<CharT>(ctx.begin(), ctx.end());
            int a = 0;
            bool ua = false, um = false;
            spec = _Detail::ParseRangeFormatSpec(s, a, ua, um);
            return ctx.end();
        }
        /** @brief 将范围格式化为字符串、括号列表等（见 range 说明符）。
         *  @tparam FormatContext 输出上下文类型。
         *  @param[in] rng 输入范围。
         *  @param[in,out] ctx 输出上下文。
         *  @return 写入后的输出迭代器。 */
        template <typename FormatContext>
        typename FormatContext::iterator format(const R &rng, FormatContext &ctx) const
        {
            using Elem = std::ranges::range_value_t<R>;
            std::basic_string<CharT> tmp;
            auto sp = spec;
            if (sp.rangeType == 's' || sp.rangeType == 'S')
            {
                if constexpr (!std::is_same_v<Elem, CharT>)
                    FormatError("range type s/?s requires character range");
                else
                {
                    std::basic_string<CharT> s(std::ranges::begin(rng), std::ranges::end(rng));
                    auto ssp = sp;
                    ssp.type = (sp.rangeType == 'S') ? '?' : 's';
                    _Detail::FormatStringTo(tmp, std::move(s), ssp);
                    return std::copy(tmp.begin(), tmp.end(), ctx.out());
                }
            }
            using Rng = std::remove_cvref_t<R>;
            constexpr bool isMap = requires {
                typename Rng::key_type;
                typename Rng::mapped_type;
            };
            constexpr bool isSet = requires { typename Rng::key_type; } && !isMap;
            const bool useBraces = sp.rangeType == 'm' || isMap || isSet;
            const bool asMapEntries = sp.rangeType == 'm' || isMap;

            std::basic_string<CharT> body;
            if (!sp.rangeNoBrackets)
                body.push_back(useBraces ? CharT{'{'} : CharT{'['});
            bool first = true;
            for (auto &&e : rng)
            {
                if (!first)
                    _Detail::AppendAscii(body, ", ");
                first = false;
                if constexpr (requires { e.first; e.second; })
                {
                    std::basic_string<CharT> one;
                    if (asMapEntries)
                    {
                        one = _Detail::ValueAsBasicString<CharT>(e.first);
                        _Detail::AppendAscii(one, ": ");
                        one += _Detail::ValueAsBasicString<CharT>(e.second);
                    }
                    else
                    {
                        one.push_back(CharT{'('});
                        one += _Detail::ValueAsBasicString<CharT>(e.first);
                        _Detail::AppendAscii(one, ", ");
                        one += _Detail::ValueAsBasicString<CharT>(e.second);
                        one.push_back(CharT{')'});
                    }
                    body += one;
                }
                else if (sp.rangeType == 'm')
                    FormatError("range type 'm' requires pair-like elements");
                else
                    body += _Detail::ValueAsBasicString<CharT>(e);
                (void)sp.rangeHasUnderlying;
                (void)sp.underlyingSpec;
            }
            if (!sp.rangeNoBrackets)
                body.push_back(useBraces ? CharT{'}'} : CharT{']'});
            const auto begin = tmp.size();
            tmp += body;
            _Detail::ApplyAlign(tmp, sp, begin, '>');
            return std::copy(tmp.begin(), tmp.end(), ctx.out());
        }
        /** @brief 注入已解析的说明符（供 @c FormatToImpl 复用）。
         *  @param[in] s 说明符状态。 */
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };
#endif

    /** @brief @c std::thread::id 的格式化。 */
    template <typename CharT>
    struct Formatter<std::thread::id, CharT>
    {
        /** @brief 已解析的格式说明符状态。 */
        _Detail::StdFormatSpec<CharT> spec{};
        /** @brief 解析占位符内的格式说明符。
         *  @tparam ParseContext 解析上下文类型。
         *  @param[in,out] ctx 解析上下文。
         *  @return 说明符消费完毕后的迭代器。 */
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            auto s = std::basic_string_view<CharT>(ctx.begin(), ctx.end());
            int a = 0;
            bool ua = false, um = false;
            if (!s.empty())
                spec = _Detail::ParseStdFormatSpec(s, a, ua, um);
            return ctx.end();
        }
        /** @brief 将线程 id 格式化为文本。
         *  @tparam FormatContext 输出上下文类型。
         *  @param[in] id 线程标识。
         *  @param[in,out] ctx 输出上下文。
         *  @return 写入后的输出迭代器。 */
        template <typename FormatContext>
        typename FormatContext::iterator format(const std::thread::id &id, FormatContext &ctx) const
        {
            std::basic_string<CharT> tmp;
            _Detail::FormatStringTo(tmp, _Detail::ValueAsBasicString<CharT>(id), spec);
            return std::copy(tmp.begin(), tmp.end(), ctx.out());
        }
        /** @brief 注入已解析的说明符（供 @c FormatToImpl 复用）。
         *  @param[in] s 说明符状态。 */
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };

    /** @brief @c std::filesystem::path 的格式化（本地/@c generic/@c debug 形式）。 */
    template <typename CharT>
    struct Formatter<std::filesystem::path, CharT>
    {
        /** @brief 已解析的格式说明符状态。 */
        _Detail::StdFormatSpec<CharT> spec{};
        /** @brief 解析占位符内的格式说明符。
         *  @tparam ParseContext 解析上下文类型。
         *  @param[in,out] ctx 解析上下文。
         *  @return 说明符消费完毕后的迭代器。 */
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            auto s = std::basic_string_view<CharT>(ctx.begin(), ctx.end());
            int a = 0;
            bool ua = false, um = false;
            spec = _Detail::ParsePathFormatSpec(s, a, ua, um);
            return ctx.end();
        }
        /** @brief 将路径格式化为原生字符串表示。
         *  @tparam FormatContext 输出上下文类型。
         *  @param[in] p 文件路径。
         *  @param[in,out] ctx 输出上下文。
         *  @return 写入后的输出迭代器。 */
        template <typename FormatContext>
        typename FormatContext::iterator format(const std::filesystem::path &p, FormatContext &ctx) const
        {
            std::string raw;
            if (spec.pathType == 'g')
                raw = p.generic_string();
            else if (spec.pathType == 'd')
                raw = "\"" + p.generic_string() + "\"";
            else
                raw = p.string();
            std::basic_string<CharT> tmp;
            auto sp = spec;
            if (sp.type == 0)
                sp.type = 's';
            _Detail::FormatStringTo(tmp, _Detail::ToBasicString<CharT>(raw), sp);
            return std::copy(tmp.begin(), tmp.end(), ctx.out());
        }
        /** @brief 注入已解析的说明符（供 @c FormatToImpl 复用）。
         *  @param[in] s 说明符状态。 */
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };

    /** @brief @c CuUtil::Stacktrace::Stacktrace 的格式化（不接受说明符）。 */
    template <typename CharT>
    struct Formatter<CuUtil::Stacktrace::Stacktrace, CharT>
    {
        /** @brief 解析占位符内的格式说明符。
         *  @tparam ParseContext 解析上下文类型。
         *  @param[in,out] ctx 解析上下文。
         *  @return 说明符消费完毕后的迭代器。 */
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            if (ctx.begin() != ctx.end())
                FormatError("no format-spec allowed for stacktrace");
            return ctx.end();
        }
        /** @brief 将堆栈快照格式化为多行文本。
         *  @tparam FormatContext 输出上下文类型。
         *  @param[in] st 堆栈对象。
         *  @param[in,out] ctx 输出上下文。
         *  @return 写入后的输出迭代器。 */
        template <typename FormatContext>
        typename FormatContext::iterator format(const CuUtil::Stacktrace::Stacktrace &st, FormatContext &ctx) const
        {
            auto s = _Detail::ToBasicString<CharT>(st.ToString());
            return std::copy(s.begin(), s.end(), ctx.out());
        }
    };

#ifdef CU_UTIL_USE_STD_STACKTRACE
    /** @brief @c std::stacktrace_entry 的格式化。 */
    template <typename CharT>
    struct Formatter<std::stacktrace_entry, CharT>
    {
        /** @brief 已解析的格式说明符状态。 */
        _Detail::StdFormatSpec<CharT> spec{};
        /** @brief 解析占位符内的格式说明符。
         *  @tparam ParseContext 解析上下文类型。
         *  @param[in,out] ctx 解析上下文。
         *  @return 说明符消费完毕后的迭代器。 */
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            auto s = std::basic_string_view<CharT>(ctx.begin(), ctx.end());
            int a = 0;
            bool ua = false, um = false;
            if (!s.empty())
                spec = _Detail::ParseStdFormatSpec(s, a, ua, um);
            return ctx.end();
        }
        /** @brief 将单条堆栈帧格式化为文本。
         *  @tparam FormatContext 输出上下文类型。
         *  @param[in] e 堆栈条目。
         *  @param[in,out] ctx 输出上下文。
         *  @return 写入后的输出迭代器。 */
        template <typename FormatContext>
        typename FormatContext::iterator format(const std::stacktrace_entry &e, FormatContext &ctx) const
        {
            std::basic_string<CharT> tmp;
            _Detail::FormatStringTo(tmp, _Detail::ToBasicString<CharT>(std::to_string(e)), spec);
            return std::copy(tmp.begin(), tmp.end(), ctx.out());
        }
    };

    /** @brief @c std::basic_stacktrace 的格式化（不接受说明符）。 */
    template <typename Allocator, typename CharT>
    struct Formatter<std::basic_stacktrace<Allocator>, CharT>
    {
        /** @brief 解析占位符内的格式说明符。
         *  @tparam ParseContext 解析上下文类型。
         *  @param[in,out] ctx 解析上下文。
         *  @return 说明符消费完毕后的迭代器。 */
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            if (ctx.begin() != ctx.end())
                FormatError("no format-spec allowed for basic_stacktrace");
            return ctx.end();
        }
        /** @brief 将 @c std::basic_stacktrace 格式化为多行文本。
         *  @tparam FormatContext 输出上下文类型。
         *  @param[in] st 堆栈对象。
         *  @param[in,out] ctx 输出上下文。
         *  @return 写入后的输出迭代器。 */
        template <typename FormatContext>
        typename FormatContext::iterator format(const std::basic_stacktrace<Allocator> &st, FormatContext &ctx) const
        {
            auto s = _Detail::ToBasicString<CharT>(std::to_string(st));
            return std::copy(s.begin(), s.end(), ctx.out());
        }
    };
#endif

    /** @} */

    namespace _Detail
    {
        template <typename T, typename CharT>
        concept HasFormatter =
            requires(Formatter<std::remove_cvref_t<T>, CharT> f, BasicFormatParseContext<CharT> pc,
                     BasicFormatContext<CharT *, CharT> fc, const T &v) {
                f.parse(pc);
                f.format(v, fc);
            };

        template <typename CharT, typename T, typename Tuple>
        void FormatValueWithSpec(std::basic_string<CharT> &out, const T &value, std::basic_string_view<CharT> specView,
                                 int &autoIndex, bool &usedAuto, bool &usedManual, const Tuple &args)
        {
            using V = std::remove_cvref_t<T>;
            if constexpr (IsFormatArg<V>::value)
                FormatError("FormatArg cannot be formatted as a value");
            else if constexpr (HasFormatter<V, CharT>)
            {
                Formatter<V, CharT> f;
                // Prefer set_spec when we already parsed at FormatToImpl level
                StdFormatSpec<CharT> sp{};
                // Detect chrono/range/tuple/path by attempting — unified: parse via formatter.parse
                BasicFormatParseContext<CharT> pc(specView);
                // sync auto indices: re-parse capturing nested arg ids into sp via formatter
                f.parse(pc);
                // For dynamic width stored inside formatter.spec — need ResolveDynamic on formatter.spec
                if constexpr (requires { f.spec; })
                {
                    ResolveDynamic(f.spec, args);
                }
                else if constexpr (requires { f.set_spec(sp); })
                {
                    // already parsed inside f
                }
                auto it = std::back_inserter(out);
                BasicFormatContext<decltype(it), CharT> fc(it);
                f.format(value, fc);
                (void)autoIndex;
                (void)usedAuto;
                (void)usedManual;
            }
            else
            {
                // fallback ToString as string
                StdFormatSpec<CharT> sp = ParseStdFormatSpec(specView, autoIndex, usedAuto, usedManual);
                ResolveDynamic(sp, args);
                FormatStringTo(out, ValueAsBasicString<CharT>(value), sp);
            }
        }

        template <typename T>
        struct IsDuration : std::false_type
        {
        };
        template <typename Rep, typename Period>
        struct IsDuration<std::chrono::duration<Rep, Period>> : std::true_type
        {
        };

        template <typename T>
        struct IsSystemTimePoint : std::false_type
        {
        };
        template <typename Duration>
        struct IsSystemTimePoint<std::chrono::time_point<std::chrono::system_clock, Duration>> : std::true_type
        {
        };

        template <typename T>
        struct IsPair : std::false_type
        {
        };
        template <typename A, typename B>
        struct IsPair<std::pair<A, B>> : std::true_type
        {
        };

        template <typename T>
        struct IsTuple : std::false_type
        {
        };
        template <typename... Ts>
        struct IsTuple<std::tuple<Ts...>> : std::true_type
        {
        };

        template <typename CharT, typename T, typename Tuple>
        void FormatValueWithSpecSynced(std::basic_string<CharT> &out, const T &value,
                                       std::basic_string_view<CharT> specView, int &autoIndex, bool &usedAuto,
                                       bool &usedManual, const Tuple &args)
        {
            using V = std::remove_cvref_t<T>;
            // Character arrays (string literals) → pointer/string Formatter, not range
            if constexpr (std::is_array_v<V> && IsCharTypeV<std::remove_cv_t<std::remove_extent_t<V>>>)
            {
                using C = std::remove_cv_t<std::remove_extent_t<V>>;
                FormatValueWithSpecSynced(out, static_cast<const C *>(value), specView, autoIndex, usedAuto, usedManual,
                                          args);
                return;
            }
            else if constexpr (HasFormatter<V, CharT> && requires(Formatter<V, CharT> f) { f.set_spec(StdFormatSpec<CharT>{}); })
            {
                Formatter<V, CharT> f;
                StdFormatSpec<CharT> sp{};
                if constexpr (IsSystemTimePoint<V>::value || IsDuration<V>::value)
                    sp = ParseChronoFormatSpec(specView, autoIndex, usedAuto, usedManual);
                else if constexpr (IsPair<V>::value || IsTuple<V>::value)
                    sp = ParseTupleFormatSpec(specView, autoIndex, usedAuto, usedManual);
                else if constexpr (std::is_same_v<V, std::filesystem::path>)
                    sp = ParsePathFormatSpec(specView, autoIndex, usedAuto, usedManual);
#ifdef __cpp_lib_ranges
                else if constexpr (std::ranges::input_range<V> && !IsStdStringLike<V>::value && !IsCharTypeV<V>)
                    sp = ParseRangeFormatSpec(specView, autoIndex, usedAuto, usedManual);
#endif
                else
                    sp = ParseStdFormatSpec(specView, autoIndex, usedAuto, usedManual);

                ResolveDynamic(sp, args);
                f.set_spec(std::move(sp));
                auto it = std::back_inserter(out);
                BasicFormatContext<decltype(it), CharT> fc(it);
                f.format(value, fc);
            }
            else
                FormatValueWithSpec(out, value, specView, autoIndex, usedAuto, usedManual, args);
        }

        template <typename CharT, typename Tuple>
        void FormatOneByIndex(std::basic_string<CharT> &out, const Tuple &args, int positionalIndex,
                              std::basic_string_view<CharT> name, std::basic_string_view<CharT> specView, int &autoIndex,
                              bool &usedAuto, bool &usedManual)
        {
            bool found = false;
            auto handle = [&]<std::size_t I>() {
                const auto &slot = std::get<I>(args);
                using S = std::decay_t<decltype(slot)>;
                if constexpr (IsFormatArg<S>::value)
                {
                    const auto slotName = FormatArgNameAs<CharT>(slot.name);
                    if (!name.empty() && NameEquals(name, std::basic_string_view<CharT>(slotName)))
                    {
                        if (found)
                            FormatError("duplicate FormatArg name");
                        found = true;
                        FormatValueWithSpecSynced(out, slot.value, specView, autoIndex, usedAuto, usedManual, args);
                    }
                }
                else
                {
                    // positional: count non-FormatArg before I
                }
            };
            // positional path
            if (name.empty())
            {
                int pos = 0;
                auto byPos = [&]<std::size_t I>() {
                    const auto &slot = std::get<I>(args);
                    using S = std::decay_t<decltype(slot)>;
                    if constexpr (!IsFormatArg<S>::value)
                    {
                        if (pos == positionalIndex)
                        {
                            found = true;
                            FormatValueWithSpecSynced(out, slot, specView, autoIndex, usedAuto, usedManual, args);
                        }
                        ++pos;
                    }
                };
                [&]<std::size_t... I>(std::index_sequence<I...>) {
                    (byPos.template operator()<I>(), ...);
                }(std::make_index_sequence<std::tuple_size_v<std::decay_t<Tuple>>>{});
                if (!found)
                    FormatError("argument index out of range");
                return;
            }
            [&]<std::size_t... I>(std::index_sequence<I...>) {
                (handle.template operator()<I>(), ...);
            }(std::make_index_sequence<std::tuple_size_v<std::decay_t<Tuple>>>{});
            if (!found)
                FormatError("named argument not found");
        }

        template <typename Str, typename Tuple>
        void FormatToImpl(Str &str, std::basic_string_view<typename Str::value_type> fmt, Tuple &&argsTuple)
        {
            using CharT = typename Str::value_type;
            const auto &args = argsTuple;
            int autoIndex = 0;
            bool usedAuto = false;
            bool usedManual = false;

            // duplicate FormatArg names (normalized to FmtChar)
            {
                std::vector<std::basic_string<CharT>> names;
                auto check = [&]<std::size_t I>() {
                    const auto &slot = std::get<I>(args);
                    using S = std::decay_t<decltype(slot)>;
                    if constexpr (IsFormatArg<S>::value)
                    {
                        auto n = FormatArgNameAs<CharT>(slot.name);
                        for (const auto &existing : names)
                            if (existing == n)
                                FormatError("duplicate FormatArg name");
                        names.push_back(std::move(n));
                    }
                };
                [&]<std::size_t... I>(std::index_sequence<I...>) {
                    (check.template operator()<I>(), ...);
                }(std::make_index_sequence<std::tuple_size_v<std::decay_t<Tuple>>>{});
            }

            std::size_t i = 0;
            while (i < fmt.size())
            {
                if (fmt[i] == CharT{'{'})
                {
                    if (i + 1 < fmt.size() && fmt[i + 1] == CharT{'{'})
                    {
                        str.push_back(CharT{'{'});
                        i += 2;
                        continue;
                    }
                    ++i;
                    int argId = -1;
                    std::basic_string_view<CharT> name{};
                    if (i < fmt.size() && IsAsciiDigit(fmt[i]))
                    {
                        auto rest = fmt.substr(i);
                        argId = ParseNonnegInt(rest);
                        i = fmt.size() - rest.size();
                        usedManual = true;
                        if (usedAuto)
                            FormatError("cannot mix automatic and manual argument indexing");
                    }
                    else if (i < fmt.size() && IsIdentStart(fmt[i]))
                    {
                        const auto start = i;
                        ++i;
                        while (i < fmt.size() && IsIdentCont(fmt[i]))
                            ++i;
                        name = fmt.substr(start, i - start);
                        usedManual = true;
                        if (usedAuto)
                            FormatError("cannot mix automatic and manual argument indexing");
                    }
                    else
                    {
                        usedAuto = true;
                        if (usedManual)
                            FormatError("cannot mix automatic and manual argument indexing");
                        argId = autoIndex++;
                    }

                    std::basic_string_view<CharT> specView{};
                    if (i < fmt.size() && fmt[i] == CharT{':'})
                    {
                        ++i;
                        const auto specBegin = i;
                        while (i < fmt.size() && fmt[i] != CharT{'}'})
                        {
                            if (fmt[i] == CharT{'{'})
                            {
                                ++i;
                                while (i < fmt.size() && fmt[i] != CharT{'}'})
                                    ++i;
                                if (i >= fmt.size())
                                    FormatError("unclosed replacement field");
                                ++i;
                                continue;
                            }
                            ++i;
                        }
                        specView = fmt.substr(specBegin, i - specBegin);
                    }
                    if (i >= fmt.size() || fmt[i] != CharT{'}'})
                        FormatError("unclosed replacement field");
                    ++i;

                    std::basic_string<CharT> piece;
                    // Nested dynamic fields in spec consume autoIndex via Parse* inside FormatValueWithSpecSynced
                    FormatOneByIndex(piece, args, argId, name, specView, autoIndex, usedAuto, usedManual);
                    str.append(piece);
                }
                else if (fmt[i] == CharT{'}'})
                {
                    if (i + 1 < fmt.size() && fmt[i + 1] == CharT{'}'})
                    {
                        str.push_back(CharT{'}'});
                        i += 2;
                        continue;
                    }
                    FormatError("unmatched '}' in format string");
                }
                else
                {
                    const auto start = i;
                    while (i < fmt.size() && fmt[i] != CharT{'{'} && fmt[i] != CharT{'}'})
                        ++i;
                    str.append(fmt.substr(start, i - start));
                }
            }
        }
    } // namespace _Detail

    /**
     * @brief 按格式串就地追加格式化结果。
     * @tparam Str 输出字符串类型（决定结果编码）。
     * @tparam FmtStr 格式串类型（可转为 @c Str ）。
     * @tparam Args 参数包：位置参数或 @c FormatArg 具名参数。
     * @param[inout] str 输出目标；在尾部追加格式化内容。
     * @param[in] fmtStr 格式串（支持 @c {{ 、@c }} 转义）。
     * @param[in] args 替换字段对应的参数。
     */
    template <typename Str, typename FmtStr, typename... Args>
    void FormatTo(Str &str, const FmtStr &fmtStr, Args &&...args)
    {
        const Str fmt = ToStringAs<Str>(fmtStr);
        _Detail::FormatToImpl(str, std::basic_string_view<typename Str::value_type>(fmt),
                              std::forward_as_tuple(std::forward<Args>(args)...));
    }

    /**
     * @brief 格式化并返回新字符串（核心实现；@c Format 系列与之等价）。
     * @tparam Ret 返回字符串类型。
     * @tparam FmtStr 格式串类型。
     * @tparam Args 位置参数或 @c FormatArg 。
     * @param[in] fmtStr 格式串。
     * @param[in] args 参数。
     * @return 格式化结果。
     *
     * @par Usage
     * 位置参数（自动索引 @c {} ）与手动索引 @c {0} 、具名参数 @c FormatArg 可组合使用（同一格式串内不可混用自动与手动索引）。
     * @code
     * using namespace CuStr;
     * auto a = Format("answer={}", 42);                    // "answer=42"
     * auto b = Format("{0} + {1} = {2}", 1, 2, 3);       // 手动索引
     * auto c = Format("user={name}, id={id}",
     *                 FormatArg("name", "alice"),
     *                 FormatArg("id", 7));                  // 具名参数
     * @endcode
     *
     * @note 另有 @c Format 、@c FormatW 、@c FormatU8 等按编码命名的返回类型重载。
     */
    template <typename Ret, typename FmtStr, typename... Args>
    [[nodiscard]] Ret FormatAs(const FmtStr &fmtStr, Args &&...args)
    {
        Ret buf{};
        FormatTo(buf, fmtStr, std::forward<Args>(args)...);
        return buf;
    }

    /**
     * @brief 格式化并返回结果（@c Format / @c FormatW / @c FormatU8 等由宏展开，均委托 @c FormatAs ）。
     * @details 占位符、具名参数与示例用法见 @ref FormatAs 。
     *
     * @par Usage
     * @code
     * using CuStr::Format;
     * using CuStr::FormatArg;
     * auto s = Format("x={}", 1);
     * auto t = Format("id={id}", FormatArg("id", 100));
     * @endcode
     */
#define CuStr__FormatImpl(type, func)                                  \
    template <typename FmtStr, typename... Args>                       \
    [[nodiscard]] type func(const FmtStr &fmtStr, Args &&...args)      \
    {                                                                  \
        return FormatAs<type>(fmtStr, std::forward<Args>(args)...);    \
    }

    CuStr__Suit2(CuStr__FormatImpl, Format);
#pragma endregion Format


#pragma region Utf8

    /**
     * @brief 将任意路径可接受的字符串转为 UTF-8 存储（@c path::u8string() ）。
     * @tparam Str 源字符串类型。
     * @param[in] str 源字符串。
     * @return UTF-8 字节序列（类型随编译选项为 @c std::u8string 或 @c std::string 等）。
     */
    template <typename Str>
    [[nodiscard]] auto ToUtf8(const Str &str)
    {
        return std::filesystem::path(str).u8string();
    }

    /**
     * @brief 从 UTF-8 字节串解码为 @c Str 编码的字符串。
     * @tparam Str 目标字符串类型。
     * @param[in] utf8 UTF-8 编码的字节串（语义为窄 @c std::string ）。
     * @return 目标编码字符串。
     * @note 另有 @c FromUtf8 、@c FromUtf8W 、@c FromUtf8U8 等重载。
     */
    template <typename Str>
    [[nodiscard]] Str FromUtf8As(const std::string &utf8)
    {
        return _Detail::GetStrFunc<Str>{}(
#ifdef CU_STR_USE_CHAR8
            std::filesystem::path
#else
            std::filesystem::u8path
#endif
            (utf8));
    }

#define CuStr__FromUtf8Impl(type, func)                          \
    [[nodiscard]] inline type func(const std::string &utf8) \
    {                                                       \
        return FromUtf8As<type>(utf8);                      \
    }

    CuStr__Suit2(CuStr__FromUtf8Impl, FromUtf8);

    /**
     * @brief 将“脏”UTF-8 字节视图转为 @c U8StringViewType （无校验，按字节 reinterpret）。
     * @param[in] str 原始 UTF-8 字节视图。
     * @return UTF-8 视图。
     */
    [[nodiscard]] inline U8StringViewType FromDirtyUtf8String(const std::string_view &str)
    {
        return {reinterpret_cast<const U8StringViewType::value_type *>(str.data()), str.length()};
    }

    /**
     * @brief 将 @c U8StringViewType 转为可存入 @c std::string 的脏 UTF-8 字节。
     * @param[in] str UTF-8 视图。
     * @return 字节等价的 @c std::string 。
     */
    [[nodiscard]] inline std::string ToDirtyUtf8String(const U8StringViewType &str)
    {
        return {reinterpret_cast<const char *>(str.data()), str.length()};
    }

#ifndef CU_STR_USE_CHAR8
    // With -fno-char8_t, path::u8string() returns std::string.
    /**
     * @brief 无 @c char8_t 时对已是脏 UTF-8 的 @c std::string 的恒等转换。
     * @param[in] str UTF-8 字节串。
     */
    [[nodiscard]] inline std::string ToDirtyUtf8String(const std::string &str)
    {
        return str;
    }

    /**
     * @brief 无 @c char8_t 时从 @c string_view 拷贝脏 UTF-8 字节。
     * @param[in] str UTF-8 字节视图。
     */
    [[nodiscard]] inline std::string ToDirtyUtf8String(const std::string_view &str)
    {
        return std::string{str};
    }
#endif

    /**
     * @brief 将 @c U8StringViewType 转为 @c std::string_view （脏 UTF-8 字节视图）。
     * @param[in] str UTF-8 视图。
     * @return 脏 UTF-8 的 @c std::string_view 。
     */
    [[nodiscard]] inline std::string_view ToDirtyUtf8StringView(const U8StringViewType &str)
    {
        return {reinterpret_cast<const char *>(str.data()), str.length()};
    }

#pragma endregion Utf8

#pragma region Replace
    /**
     * @brief 将子串全部替换为另一子串（就地修改，非重叠从左到右扫描）。
     * @tparam Str 被修改字符串类型。
     * @tparam OldStr 待查找子串类型。
     * @tparam NewStr 替换内容类型。
     * @param[inout] str 目标字符串。
     * @param[in] oldStr 要查找的子串。
     * @param[in] newStr 替换为的内容。
     */
    template <typename Str, typename OldStr, typename NewStr>
    void ReplaceTo(Str &str, const OldStr &oldStr, const NewStr &newStr)
    {
        size_t i = 0;
        while (true)
        {
            i = str.find(oldStr, i);
            if (i == Str::npos)
                break;

            str.replace(i, oldStr.length(), newStr);
            i += oldStr.length();
        }
    }

    /**
     * @brief 全子串替换后返回新字符串。
     * @tparam Ret 返回字符串类型。
     * @tparam Str 源字符串类型。
     * @tparam OldStr 查找子串类型。
     * @tparam NewStr 替换子串类型。
     * @param[in] str 源字符串。
     * @param[in] oldStr 待替换子串。
     * @param[in] newStr 新子串。
     * @return 替换后的副本。
     * @note 另有 @c Replace 、@c ReplaceW 、@c ReplaceU8 等重载。
     */
    template <typename Ret, typename Str, typename OldStr, typename NewStr>
    [[nodiscard]] Ret ReplaceAs(const Str &str, const OldStr &oldStr, const NewStr &newStr)
    {
        Ret buf = str;
        ReplaceTo(buf, oldStr, newStr);
        return buf;
    }

#define CuStr__ReplaceImpl(type, func)                                                       \
    template <typename Str, typename OldStr, typename NewStr>                           \
    [[nodiscard]] type func(const Str &str, const OldStr &oldStr, const NewStr &newStr) \
    {                                                                                   \
        return ReplaceAs<type>(str, oldStr, newStr);                                    \
    }

    CuStr__Suit2(CuStr__ReplaceImpl, Replace);
#pragma endregion Replace
} // namespace CuStr

#undef NewStringImpl
#undef NewString
