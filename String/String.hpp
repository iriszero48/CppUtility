#pragma once

/**
 * @file String.hpp
 * @brief 字符串工具与 UTF-8 封装（@c CuStr::U8String / @c Format / 编码转换等）。
 * @note 有 @c __cpp_lib_char8_t 时定义 @c CU_STR_USE_CHAR8 ，底层用 @c std::u8string 。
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
    constexpr int Version[]{1, 0, 0, 0};

    class U8String;
    class U8StringView;

    using U8StringType =
#ifdef CU_STR_USE_CHAR8
            std::u8string;
#else
            U8String;
#endif

    using U8StringViewType =
#ifdef CU_STR_USE_CHAR8
            std::u8string_view;
#else
            U8StringView;
#endif

    class U8String : public std::basic_string<char>
    {
    public:
        using std::basic_string<char>::basic_string;

        U8String(const std::string& dirtyU8) : std::basic_string<char>::basic_string(dirtyU8.c_str(), dirtyU8.length())
        {

        }

        U8String(U8StringView);

#ifndef CU_STR_USE_CHAR8
        operator std::filesystem::path() const
        {
            return std::filesystem::u8path(std::string_view{data(), size()});
        }
#endif
    };

    class U8StringView : public std::basic_string_view<char>
    {
    public:
        using std::basic_string_view<char>::basic_string_view;

        U8StringView(const U8String& str) : std::basic_string_view<char>(str.c_str(), str.length())
        {

        }

#ifndef CU_STR_USE_CHAR8
        operator std::filesystem::path() const
        {
            return std::filesystem::u8path(std::string_view{data(), size()});
        }
#endif
    };

    inline U8String::U8String(U8StringView str) : U8String(std::string(str.data(), str.length())) {}

    template <typename T>
    struct IsChar : std::integral_constant<bool, std::is_same_v<T, std::string::value_type> || std::is_same_v<
	                                           T, std::wstring::value_type> ||
                                           std::is_same_v<T, decltype(std::filesystem::path{}.u8string())::value_type>
                                           ||
                                           std::is_same_v<T, std::u16string::value_type> || std::is_same_v<
	                                           T, std::u32string::value_type>>
    {
    };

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

    template <typename T>
    [[nodiscard]] constexpr bool IsCharString() { return _Detail::IsTypeString<char, T>(); }
    template <typename T>
    [[nodiscard]] constexpr bool IsWCharString() { return _Detail::IsTypeString<wchar_t, T>(); }
    template <typename T>
    [[nodiscard]] constexpr bool IsChar16String() { return _Detail::IsTypeString<char16_t, T>(); }
    template <typename T>
    [[nodiscard]] constexpr bool IsChar32String() { return _Detail::IsTypeString<char32_t, T>(); }
#ifdef CU_STR_USE_CHAR8
    template <typename T>
    [[nodiscard]] constexpr bool IsChar8String()
    {
        return _Detail::IsTypeString<char8_t, T>();
    }
#endif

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

    template <typename Str>
    void Upper(Str &string)
    {
        std::transform(string.begin(), string.end(), string.begin(), static_cast<int (*)(int)>(std::toupper));
    }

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

    template <typename Str>
    void Lower(Str &string)
    {
        std::transform(string.begin(), string.end(), string.begin(), static_cast<int (*)(int)>(std::tolower));
    }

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

    CuStr__Suit3(CuStr__Args1, ToLowerAs, ToLower)
#pragma endregion UpperLower

#pragma region Pad
#define CuStr__PadImpl(src, type, funcName)                                                                         \
    template <typename Str>                                                                                    \
    [[nodiscard]] type funcName(const Str &str, const std::uint32_t width, const typename Str::value_type pad) \
    {                                                                                                          \
        return src<type>(str, width, pad);                                                                     \
    };

        template <typename Str>
        void PadLeftTo(Str &str, const std::uint32_t width, const typename Str::value_type pad)
    {
        std::int64_t n = width - str.length();
        if (n <= 0)
            return;
        str.insert(str.begin(), n, pad);
    }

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

    template <typename Str>
    void PadRightTo(Str &str, const std::uint32_t width, const typename Str::value_type pad)
    {
        std::int64_t n = width - str.length();
        if (n <= 0)
            return;
        str.append(n, pad);
    }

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
    template <typename Str, typename... Args>
    void AppendsTo(Str &str, Args &&...args)
    {
        (str.append(args), ...);
    }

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

    CuStr__CombineImpl(std::string, Combine);
    CuStr__CombineImpl(std::wstring, CombineW);
#pragma endregion Combine

#pragma region ToString

    template <typename Str, typename T>
    [[nodiscard]] Str ToStringAs(const T &t)
    {
        return _Detail::GetStrFunc<Str>()(_Detail::ToStringImpl(t));
    }

    template <typename T>
    [[nodiscard]] std::filesystem::path ToPath(const T &t)
    {
        return _Detail::ToStringImpl(t);
    }

    template <typename T>
    [[nodiscard]] std::string ToString(const T &t)
    {
        return ToStringAs<std::string>(t);
    }

    template <typename T>
    [[nodiscard]] std::wstring ToWString(const T &t)
    {
        return ToStringAs<std::wstring>(t);
    }

    template <typename T>
    [[nodiscard]] U8StringType ToU8String(const T &t)
    {
        return ToStringAs<U8StringType>(t);
    }

    template <typename T>
    [[nodiscard]] std::u16string ToU16String(const T &t)
    {
        return ToStringAs<std::u16string>(t);
    }

    template <typename T>
    [[nodiscard]] std::u32string ToU32String(const T &t)
    {
        return ToStringAs<std::u32string>(t);
    }

#pragma endregion ToString

#pragma region Join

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

    namespace Views
    {

#define CuStr__JoinViewsImpl(type, func)                              \
    template <std::ranges::range Rng, typename Str>                       \
    [[nodiscard]] type func(Rng rng, const Str &seq) \
    {                                                       \
        return JoinAs<std::basic_string<char>>(rng.begin(), rng.end(), seq);                 \
    }

#ifdef __cpp_lib_ranges
        CuStr__Suit2(CuStr__JoinViewsImpl, Join);
#endif
    }
#pragma endregion Join

#pragma region Split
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

    template <typename Str, typename SplitCh>
    auto Split(const Str& str, const SplitCh& ch)
    {
        std::vector<std::basic_string<typename Str::value_type>> res{};
        Split(str, ch, [&](const auto& v) { res.emplace_back(v); });
        return res;
    }
#pragma endregion Split


#pragma region Format

    [[noreturn]] inline void FormatError(const char *msg)
    {
        throw std::runtime_error(std::string("CuStr::Format error: ") + msg);
    }

    template <typename T, typename NameChar>
    struct FormatArg
    {
        std::basic_string_view<NameChar> name;
        const T &value;

        FormatArg(std::basic_string_view<NameChar> n, const T &v) : name(n), value(v) {}
    };

    template <typename NameChar, typename T>
    FormatArg(const NameChar *, const T &) -> FormatArg<T, NameChar>;

    template <typename NameChar, typename T>
    FormatArg(std::basic_string_view<NameChar>, const T &) -> FormatArg<T, NameChar>;

    template <typename NameChar, typename Traits, typename Alloc, typename T>
    FormatArg(const std::basic_string<NameChar, Traits, Alloc> &, const T &) -> FormatArg<T, NameChar>;

    template <typename T>
    struct IsFormatArg : std::false_type
    {
    };
    template <typename T, typename NameChar>
    struct IsFormatArg<FormatArg<T, NameChar>> : std::true_type
    {
    };

    template <typename CharT>
    class BasicFormatParseContext
    {
    public:
        using char_type = CharT;
        using iterator = typename std::basic_string_view<CharT>::iterator;

        explicit BasicFormatParseContext(std::basic_string_view<CharT> fmt) : fmt_(fmt), it_(fmt.begin()) {}

        iterator begin() const noexcept { return it_; }
        iterator end() const noexcept { return fmt_.end(); }
        void advance_to(iterator it) { it_ = it; }

        std::size_t next_arg_id()
        {
            if (manual_)
                FormatError("cannot mix automatic and manual argument indexing");
            automatic_ = true;
            return auto_id_++;
        }
        void check_arg_id(std::size_t)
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

    template <typename OutIt, typename CharT>
    class BasicFormatContext
    {
    public:
        using char_type = CharT;
        using iterator = OutIt;
        explicit BasicFormatContext(OutIt out) : out_(out) {}
        iterator out() { return out_; }
        void advance_to(iterator it) { out_ = it; }

    private:
        OutIt out_;
    };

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

    // ---- built-in Formatter specializations ----

    template <typename T, typename CharT>
        requires(std::is_integral_v<T> && !std::is_same_v<T, bool> && !_Detail::IsCharTypeV<T>)
    struct Formatter<T, CharT>
    {
        _Detail::StdFormatSpec<CharT> spec{};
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
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };

    template <typename T, typename CharT>
        requires std::is_floating_point_v<T>
    struct Formatter<T, CharT>
    {
        _Detail::StdFormatSpec<CharT> spec{};
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            auto s = std::basic_string_view<CharT>(ctx.begin(), ctx.end());
            int a = 0;
            bool ua = false, um = false;
            spec = _Detail::ParseStdFormatSpec(s, a, ua, um);
            return ctx.end();
        }
        template <typename FormatContext>
        typename FormatContext::iterator format(const T &v, FormatContext &ctx) const
        {
            std::basic_string<CharT> tmp;
            _Detail::FormatFloatTo(tmp, static_cast<long double>(v), spec);
            return std::copy(tmp.begin(), tmp.end(), ctx.out());
        }
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };

    template <typename CharT>
    struct Formatter<bool, CharT>
    {
        _Detail::StdFormatSpec<CharT> spec{};
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            auto s = std::basic_string_view<CharT>(ctx.begin(), ctx.end());
            int a = 0;
            bool ua = false, um = false;
            spec = _Detail::ParseStdFormatSpec(s, a, ua, um);
            return ctx.end();
        }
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
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };

    template <typename T, typename CharT>
        requires(_Detail::IsCharTypeV<T>)
    struct Formatter<T, CharT>
    {
        _Detail::StdFormatSpec<CharT> spec{};
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            auto s = std::basic_string_view<CharT>(ctx.begin(), ctx.end());
            int a = 0;
            bool ua = false, um = false;
            spec = _Detail::ParseStdFormatSpec(s, a, ua, um);
            return ctx.end();
        }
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
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };

    template <typename CharT>
    struct Formatter<std::basic_string<CharT>, CharT>
    {
        _Detail::StdFormatSpec<CharT> spec{};
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            auto s = std::basic_string_view<CharT>(ctx.begin(), ctx.end());
            int a = 0;
            bool ua = false, um = false;
            spec = _Detail::ParseStdFormatSpec(s, a, ua, um);
            return ctx.end();
        }
        template <typename FormatContext>
        typename FormatContext::iterator format(const std::basic_string<CharT> &v, FormatContext &ctx) const
        {
            std::basic_string<CharT> tmp;
            _Detail::FormatStringTo(tmp, v, spec);
            return std::copy(tmp.begin(), tmp.end(), ctx.out());
        }
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };

    template <typename CharT>
    struct Formatter<std::basic_string_view<CharT>, CharT>
    {
        _Detail::StdFormatSpec<CharT> spec{};
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            auto s = std::basic_string_view<CharT>(ctx.begin(), ctx.end());
            int a = 0;
            bool ua = false, um = false;
            spec = _Detail::ParseStdFormatSpec(s, a, ua, um);
            return ctx.end();
        }
        template <typename FormatContext>
        typename FormatContext::iterator format(const std::basic_string_view<CharT> &v, FormatContext &ctx) const
        {
            std::basic_string<CharT> tmp;
            _Detail::FormatStringTo(tmp, std::basic_string<CharT>(v), spec);
            return std::copy(tmp.begin(), tmp.end(), ctx.out());
        }
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };

    template <typename CharT>
    struct Formatter<const CharT *, CharT>
    {
        _Detail::StdFormatSpec<CharT> spec{};
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            auto s = std::basic_string_view<CharT>(ctx.begin(), ctx.end());
            int a = 0;
            bool ua = false, um = false;
            spec = _Detail::ParseStdFormatSpec(s, a, ua, um);
            return ctx.end();
        }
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
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };

    template <typename CharT>
    struct Formatter<CharT *, CharT> : Formatter<const CharT *, CharT>
    {
    };

    // Cross-encoding string: e.g. Format char with u16string arg via ToString
    template <typename OtherChar, typename CharT>
        requires(!std::is_same_v<OtherChar, CharT>)
    struct Formatter<std::basic_string<OtherChar>, CharT>
    {
        _Detail::StdFormatSpec<CharT> spec{};
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            auto s = std::basic_string_view<CharT>(ctx.begin(), ctx.end());
            int a = 0;
            bool ua = false, um = false;
            spec = _Detail::ParseStdFormatSpec(s, a, ua, um);
            return ctx.end();
        }
        template <typename FormatContext>
        typename FormatContext::iterator format(const std::basic_string<OtherChar> &v, FormatContext &ctx) const
        {
            std::basic_string<CharT> tmp;
            _Detail::FormatStringTo(tmp, _Detail::ValueAsBasicString<CharT>(v), spec);
            return std::copy(tmp.begin(), tmp.end(), ctx.out());
        }
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };

    template <typename CharT>
    struct Formatter<std::nullptr_t, CharT>
    {
        _Detail::StdFormatSpec<CharT> spec{};
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            auto s = std::basic_string_view<CharT>(ctx.begin(), ctx.end());
            int a = 0;
            bool ua = false, um = false;
            spec = _Detail::ParseStdFormatSpec(s, a, ua, um);
            return ctx.end();
        }
        template <typename FormatContext>
        typename FormatContext::iterator format(std::nullptr_t, FormatContext &ctx) const
        {
            std::basic_string<CharT> tmp;
            _Detail::FormatPointerTo(tmp, nullptr, spec);
            return std::copy(tmp.begin(), tmp.end(), ctx.out());
        }
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };

    template <typename T, typename CharT>
        requires(std::is_pointer_v<T> && !std::is_same_v<std::remove_cv_t<std::remove_pointer_t<T>>, CharT> &&
                 !std::is_same_v<std::remove_cv_t<std::remove_pointer_t<T>>, char> &&
                 !std::is_same_v<std::remove_cv_t<std::remove_pointer_t<T>>, wchar_t> &&
                 !std::is_same_v<std::remove_cv_t<std::remove_pointer_t<T>>, char16_t> &&
                 !std::is_same_v<std::remove_cv_t<std::remove_pointer_t<T>>, char32_t>)
    struct Formatter<T, CharT>
    {
        _Detail::StdFormatSpec<CharT> spec{};
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            auto s = std::basic_string_view<CharT>(ctx.begin(), ctx.end());
            int a = 0;
            bool ua = false, um = false;
            spec = _Detail::ParseStdFormatSpec(s, a, ua, um);
            return ctx.end();
        }
        template <typename FormatContext>
        typename FormatContext::iterator format(T v, FormatContext &ctx) const
        {
            std::basic_string<CharT> tmp;
            _Detail::FormatPointerTo(tmp, reinterpret_cast<const void *>(v), spec);
            return std::copy(tmp.begin(), tmp.end(), ctx.out());
        }
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };

    // C-string of other encoding / char*
    template <typename CharT>
        requires(!std::is_same_v<CharT, char>)
    struct Formatter<const char *, CharT>
    {
        _Detail::StdFormatSpec<CharT> spec{};
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            auto s = std::basic_string_view<CharT>(ctx.begin(), ctx.end());
            int a = 0;
            bool ua = false, um = false;
            spec = _Detail::ParseStdFormatSpec(s, a, ua, um);
            return ctx.end();
        }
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
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };
    template <typename CharT>
        requires(!std::is_same_v<CharT, char>)
    struct Formatter<char *, CharT> : Formatter<const char *, CharT>
    {
    };

    template <typename C, typename CharT>
        requires(_Detail::IsCharTypeV<C> && !std::is_same_v<C, CharT>)
    struct Formatter<const C *, CharT>
    {
        _Detail::StdFormatSpec<CharT> spec{};
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            auto s = std::basic_string_view<CharT>(ctx.begin(), ctx.end());
            int a = 0;
            bool ua = false, um = false;
            spec = _Detail::ParseStdFormatSpec(s, a, ua, um);
            return ctx.end();
        }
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

    template <typename Rep, typename Period, typename CharT>
    struct Formatter<std::chrono::duration<Rep, Period>, CharT>
    {
        _Detail::StdFormatSpec<CharT> spec{};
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
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };

    template <typename Duration, typename CharT>
    struct Formatter<std::chrono::time_point<std::chrono::system_clock, Duration>, CharT>
    {
        _Detail::StdFormatSpec<CharT> spec{};
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            auto s = std::basic_string_view<CharT>(ctx.begin(), ctx.end());
            int a = 0;
            bool ua = false, um = false;
            spec = _Detail::ParseChronoFormatSpec(s, a, ua, um);
            return ctx.end();
        }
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
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };

    template <typename T1, typename T2, typename CharT>
    struct Formatter<std::pair<T1, T2>, CharT>
    {
        _Detail::StdFormatSpec<CharT> spec{};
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
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };

    template <typename CharT, typename... Ts>
    struct Formatter<std::tuple<Ts...>, CharT>
    {
        _Detail::StdFormatSpec<CharT> spec{};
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
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };

#ifdef __cpp_lib_ranges
    template <typename R, typename CharT>
        requires(std::ranges::input_range<R> && !_Detail::IsStdStringLike<std::remove_cvref_t<R>>::value &&
                 !_Detail::IsCharTypeV<std::remove_cvref_t<R>> &&
                 !std::is_array_v<std::remove_cvref_t<R>> && !std::is_pointer_v<std::remove_cvref_t<R>> &&
                 !std::is_same_v<std::remove_cvref_t<R>, std::filesystem::path>)
    struct Formatter<R, CharT>
    {
        _Detail::StdFormatSpec<CharT> spec{};
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            auto s = std::basic_string_view<CharT>(ctx.begin(), ctx.end());
            int a = 0;
            bool ua = false, um = false;
            spec = _Detail::ParseRangeFormatSpec(s, a, ua, um);
            return ctx.end();
        }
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
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };
#endif

    template <typename CharT>
    struct Formatter<std::thread::id, CharT>
    {
        _Detail::StdFormatSpec<CharT> spec{};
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
        template <typename FormatContext>
        typename FormatContext::iterator format(const std::thread::id &id, FormatContext &ctx) const
        {
            std::basic_string<CharT> tmp;
            _Detail::FormatStringTo(tmp, _Detail::ValueAsBasicString<CharT>(id), spec);
            return std::copy(tmp.begin(), tmp.end(), ctx.out());
        }
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };

    template <typename CharT>
    struct Formatter<std::filesystem::path, CharT>
    {
        _Detail::StdFormatSpec<CharT> spec{};
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            auto s = std::basic_string_view<CharT>(ctx.begin(), ctx.end());
            int a = 0;
            bool ua = false, um = false;
            spec = _Detail::ParsePathFormatSpec(s, a, ua, um);
            return ctx.end();
        }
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
        void set_spec(_Detail::StdFormatSpec<CharT> s) { spec = std::move(s); }
    };

    template <typename CharT>
    struct Formatter<CuUtil::Stacktrace::Stacktrace, CharT>
    {
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            if (ctx.begin() != ctx.end())
                FormatError("no format-spec allowed for stacktrace");
            return ctx.end();
        }
        template <typename FormatContext>
        typename FormatContext::iterator format(const CuUtil::Stacktrace::Stacktrace &st, FormatContext &ctx) const
        {
            auto s = _Detail::ToBasicString<CharT>(st.ToString());
            return std::copy(s.begin(), s.end(), ctx.out());
        }
    };

#ifdef CU_UTIL_USE_STD_STACKTRACE
    template <typename CharT>
    struct Formatter<std::stacktrace_entry, CharT>
    {
        _Detail::StdFormatSpec<CharT> spec{};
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
        template <typename FormatContext>
        typename FormatContext::iterator format(const std::stacktrace_entry &e, FormatContext &ctx) const
        {
            std::basic_string<CharT> tmp;
            _Detail::FormatStringTo(tmp, _Detail::ToBasicString<CharT>(std::to_string(e)), spec);
            return std::copy(tmp.begin(), tmp.end(), ctx.out());
        }
    };

    template <typename Allocator, typename CharT>
    struct Formatter<std::basic_stacktrace<Allocator>, CharT>
    {
        template <typename ParseContext>
        typename ParseContext::iterator parse(ParseContext &ctx)
        {
            if (ctx.begin() != ctx.end())
                FormatError("no format-spec allowed for basic_stacktrace");
            return ctx.end();
        }
        template <typename FormatContext>
        typename FormatContext::iterator format(const std::basic_stacktrace<Allocator> &st, FormatContext &ctx) const
        {
            auto s = _Detail::ToBasicString<CharT>(std::to_string(st));
            return std::copy(s.begin(), s.end(), ctx.out());
        }
    };
#endif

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

    template <typename Str, typename FmtStr, typename... Args>
    void FormatTo(Str &str, const FmtStr &fmtStr, Args &&...args)
    {
        const Str fmt = ToStringAs<Str>(fmtStr);
        _Detail::FormatToImpl(str, std::basic_string_view<typename Str::value_type>(fmt),
                              std::forward_as_tuple(std::forward<Args>(args)...));
    }

    template <typename Ret, typename FmtStr, typename... Args>
    [[nodiscard]] Ret FormatAs(const FmtStr &fmtStr, Args &&...args)
    {
        Ret buf{};
        FormatTo(buf, fmtStr, std::forward<Args>(args)...);
        return buf;
    }

#define CuStr__FormatImpl(type, func)                                  \
    template <typename FmtStr, typename... Args>                       \
    [[nodiscard]] type func(const FmtStr &fmtStr, Args &&...args)      \
    {                                                                  \
        return FormatAs<type>(fmtStr, std::forward<Args>(args)...);    \
    }

    CuStr__Suit2(CuStr__FormatImpl, Format);
#pragma endregion Format


#pragma region Utf8

    template <typename Str>
    [[nodiscard]] auto ToUtf8(const Str &str)
    {
        return std::filesystem::path(str).u8string();
    }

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

    [[nodiscard]] inline U8StringViewType FromDirtyUtf8String(const std::string_view &str)
    {
        return {reinterpret_cast<const U8StringViewType::value_type *>(str.data()), str.length()};
    }

    [[nodiscard]] inline std::string ToDirtyUtf8String(const U8StringViewType &str)
    {
        return {reinterpret_cast<const char *>(str.data()), str.length()};
    }

#ifndef CU_STR_USE_CHAR8
    // With -fno-char8_t, path::u8string() returns std::string.
    [[nodiscard]] inline std::string ToDirtyUtf8String(const std::string &str)
    {
        return str;
    }

    [[nodiscard]] inline std::string ToDirtyUtf8String(const std::string_view &str)
    {
        return std::string{str};
    }
#endif

    [[nodiscard]] inline std::string_view ToDirtyUtf8StringView(const U8StringViewType &str)
    {
        return {reinterpret_cast<const char *>(str.data()), str.length()};
    }

#pragma endregion Utf8

#pragma region Replace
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
} // namespace String

#undef NewStringImpl
#undef NewString
