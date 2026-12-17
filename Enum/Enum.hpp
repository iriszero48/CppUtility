#pragma once

/**
 * @file Enum.hpp
 * @brief 枚举反射宏（@c CuEnum_MakeEnumDef / @c CuEnum_MakeEnumSpec ）与字符串互转。
 */

#include <sstream>
#include <stdexcept>
#include <string>
#include <map>
#include <unordered_map>
#include <array>
#include <optional>

#include <stdio.h>

#include "../Utility/Utility.hpp"
#include "../Exception/Except.hpp"

/**
 * @namespace CuEnum
 * @brief 编译期枚举元数据与字符串互转。
 */
namespace CuEnum
{
    namespace Detail
    {
        template <typename... Args>
        std::string Combine(Args &&...args)
        {
            std::string buf{};
            (buf.append(args), ...);
            return buf;
        }

        template <typename T, size_t S>
        constexpr const char *GetFilename(const T (&str)[S], size_t i = S - 1)
        {
            for (; i > 0; --i)
                if (str[i] == '/' || str[i] == '\\')
                    return &str[i + 1];
            return str;
        }

        template <size_t S>
        constexpr std::size_t GetItemCount(const char (&str)[S])
        {
            std::size_t count = 0;
            for (std::size_t i = 0; i < S; ++i)
                if (str[i] == ',')
                    ++count;
            return count + 1;
        }
    }

    namespace Impl
    {
        template <typename EnumType>
        struct EnumValues
        {
        };

        template <typename EnumType>
        struct EnumStrings
        {
        };

        template <typename EnumType>
        struct EnumFromString
        {
        };

        template <typename EnumType>
        struct EnumToString
        {
        };
    }

    /** @brief 枚举解析失败时抛出。 */
        class Exception : public std::runtime_error
    {
    public:
        using std::runtime_error::runtime_error;
    };

    /**
     * @brief 枚举值转字符串视图。
     * @tparam T 已注册反射的枚举类型。
     * @param[in] in 枚举常量。
     * @return 对应名称；无匹配时为空视图。
     */
    template <typename T>
        constexpr std::string_view ToString(const T in)
    {
        return Impl::EnumToString<T>{}(in);
    }

    /**
     * @brief 字符串转枚举。
     * @tparam T 枚举类型。
     * @param[in] str 枚举名（大小写敏感）。
     * @return 成功为枚举值，否则 @c std::nullopt 。
     */
    template <typename T>
        constexpr std::optional<T> FromString(const std::string_view &str)
    {
        return Impl::EnumFromString<T>{}(str);
    }

    /**
     * @brief @c FromString 的失败抛异常版本。
     * @tparam T 枚举类型。
     * @param[in] str 枚举名。
     * @return 解析得到的枚举值。
     * @throws Exception 名称不在元表中时。
     */
    template <typename T>
        T TryFromString(const std::string_view &str)
    {
        const auto v = FromString<T>(str);
        if (!v)
        {
            throw Exception("value is not one of the named constants defined for the enumeration");
        }

        return *v;
    }

    /**
     * @brief 所有枚举常量数组。
     * @tparam T 枚举类型。
     * @return 编译期 @c std::array 。
     */
    template <typename T>
        constexpr decltype(auto) Values()
    {
        return Impl::EnumValues<T>{}();
    }

    /**
     * @brief 与 @c Values 对应的名称数组。
     * @tparam T 枚举类型。
     * @return @c string_view 名称数组。
     */
    template <typename T>
        constexpr decltype(auto) Strings()
    {
        return Impl::EnumStrings<T>{}();
    }

    /**
     * @brief 由逗号分隔元字符串计算项数。
     * @tparam T 字符类型。
     * @tparam S 缓冲区长度。
     * @param[in] str 元字符串数组。
     * @return 枚举项个数。
     */
    template <typename T, size_t S>
        constexpr size_t GetMetaTableSize(const std::array<T, S> &str)
    {
        size_t count = 0;
        for (size_t i = 0; i != S - 1; ++i)
        {
            if (str[i] == ',')
                count++;
        }
        if (str[S - 1 - 1] == ',')
            count--;
        return count + 1;
    }

    template <typename T>
    /** @brief 元表中的一行：值与名称切片偏移。 */
        struct MetaRecord
    {
        T Value;      /**< 枚举底层数值。 */
        size_t Begin; /**< 名称在元字符串中的起始偏移。 */
        size_t End;   /**< 名称在元字符串中的尾后偏移。 */
    };

    /**
     * @brief 由逗号分隔的枚举元字符串构建元数据表。
     * @tparam Count 枚举项数量（与 @c GetMetaTableSize 一致）。
     * @tparam EnumT 枚举类型。
     * @tparam T 元字符串字符类型。
     * @tparam S 元字符串数组长度。
     * @param[in] str 修剪后的元字符串数组。
     * @return 每项含底层值与名称在 @p str 中的偏移区间。
     */
    template <size_t Count, typename EnumT, typename T, size_t S>
    constexpr auto GetMetaTable(const std::array<T, S> &str)
    {
        constexpr int64_t strBeg = 0;
        constexpr int64_t strEnd = S - 1;

        using ValueType = std::underlying_type_t<EnumT>;

        ValueType nextVal = 0;
        size_t resultIdx = 0;

        std::array<MetaRecord<ValueType>, Count> result{};

        int64_t rawItemBeg = strBeg;
        int64_t rawItemEnd = strBeg - 1;
        for (int64_t i = strBeg; i != S; ++i)
        {
            if (str[i] == ',' || i == strEnd)
            {
                rawItemBeg = rawItemEnd + 1;
                rawItemEnd = i;

                size_t itemBeg = rawItemBeg;
                size_t itemEnd = rawItemEnd;
                const auto itemRng = CuUtil::String::Trim(str, itemBeg, itemEnd, ' ');
                itemBeg = itemRng.Begin;
                itemEnd = itemRng.End;

                int64_t eqPos = -1;
                for (size_t j = itemBeg; j != itemEnd; ++j)
                {
                    if (str[j] == '=')
                    {
                        eqPos = static_cast<int64_t>(j);
                        break;
                    }
                }

                if (eqPos != -1)
                {
                    const auto kBegin = itemBeg;
                    const auto kEnd = CuUtil::String::TrimEnd(str, itemBeg, eqPos, ' ');

                    const auto vBegin = CuUtil::String::TrimBegin(str, eqPos + 1, itemEnd, ' ');
                    const auto vEnd = itemEnd;
                    if (vEnd - vBegin > 2 && str[vBegin] == '0' && (str[vBegin + 1] == 'x' || str[vBegin + 1] == 'X'))
                    {
                        nextVal = CuUtil::Convert::ToIntegral<ValueType>(str, vBegin, vEnd, 16);
                    }
                    else
                    {
                        nextVal = CuUtil::Convert::ToIntegral<ValueType>(str, vBegin, vEnd);
                    }
                    result[resultIdx++] = MetaRecord<ValueType>{nextVal++, (size_t)kBegin, (size_t)kEnd};
                }
                else
                {
                    result[resultIdx++] = MetaRecord<ValueType>{nextVal++, (size_t)itemBeg, (size_t)itemEnd};
                }
            }
        }

        return result;
    }
}

/**
 * @brief 定义枚举并生成反射元数据（底层类型 @p type ）。
 */
#define CuEnum_MakeEnumDefWithType(enumName, type, ...)                                                              \
    enum class enumName : type                                                                                       \
    {                                                                                                                \
        __VA_ARGS__                                                                                                  \
    };                                                                                                               \
    static constexpr auto CuEnum_##enumName##_RawString = CuUtil::String::ToBuffer(#__VA_ARGS__);                    \
    static constexpr auto CuEnum_##enumName##_TrimStringLength =                                                     \
        CuUtil::String::TrimLength(CuEnum_##enumName##_RawString, 0, CuEnum_##enumName##_RawString.size() - 1, ' '); \
    static constexpr auto CuEnum_##enumName##_TrimString =                                                           \
        CuUtil::String::Trim<CuEnum_##enumName##_TrimStringLength>(                                                  \
            CuEnum_##enumName##_RawString,                                                                           \
            0, CuEnum_##enumName##_RawString.size() - 1, ' ');                                                       \
    static constexpr auto CuEnum_##enumName##_MetaTableSize =                                                        \
        CuEnum::GetMetaTableSize(CuEnum_##enumName##_TrimString);                                                    \
    static constexpr auto CuEnum_##enumName##_MetaTable =                                                            \
        CuEnum::GetMetaTable<CuEnum_##enumName##_MetaTableSize, enumName>(CuEnum_##enumName##_TrimString)

/** @brief 以 @c int 为底层的 @c CuEnum_MakeEnumDefWithType 。 */
#define CuEnum_MakeEnumDef(enumName, ...) CuEnum_MakeEnumDefWithType(enumName, int, __VA_ARGS__)

/** @brief 为已定义枚举特化 @c ToString/FromString/Values/Strings 。 */
#define CuEnum_MakeEnumSpec(namespaceName, enumName)                                                                       \
    template <>                                                                                                            \
    struct CuEnum::Impl::EnumToString<namespaceName::enumName>                                                             \
    {                                                                                                                      \
        constexpr std::string_view operator()(const namespaceName::enumName val) const                                     \
        {                                                                                                                  \
            for (const auto &[value, begin, end] : namespaceName::CuEnum_##enumName##_MetaTable)                           \
            {                                                                                                              \
                if (value == static_cast<std::underlying_type_t<namespaceName::enumName>>(val))                            \
                {                                                                                                          \
                    return {namespaceName::CuEnum_##enumName##_TrimString.data() + begin, end - begin};                    \
                }                                                                                                          \
            }                                                                                                              \
                                                                                                                           \
            return {};                                                                                                     \
        }                                                                                                                  \
    };                                                                                                                     \
                                                                                                                           \
    template <>                                                                                                            \
    struct CuEnum::Impl::EnumFromString<namespaceName::enumName>                                                           \
    {                                                                                                                      \
        constexpr std::optional<namespaceName::enumName> operator()(const std::string_view &str) const                     \
        {                                                                                                                  \
            for (const auto &[value, begin, end] : namespaceName::CuEnum_##enumName##_MetaTable)                           \
            {                                                                                                              \
                if (const std::string_view sv{namespaceName::CuEnum_##enumName##_TrimString.data() + begin, end - begin};  \
                    sv == str)                                                                                             \
                {                                                                                                          \
                    return static_cast<namespaceName::enumName>(value);                                                    \
                }                                                                                                          \
            }                                                                                                              \
                                                                                                                           \
            return {};                                                                                                     \
        }                                                                                                                  \
    };                                                                                                                     \
                                                                                                                           \
    template <>                                                                                                            \
    struct CuEnum::Impl::EnumValues<namespaceName::enumName>                                                               \
    {                                                                                                                      \
        constexpr std::array<namespaceName::enumName, namespaceName::CuEnum_##enumName##_MetaTableSize> operator()() const \
        {                                                                                                                  \
            std::array<namespaceName::enumName, namespaceName::CuEnum_##enumName##_MetaTableSize> buf{};                   \
            for (size_t i = 0; i < namespaceName::CuEnum_##enumName##_MetaTableSize; ++i)                                  \
            {                                                                                                              \
                buf[i] = static_cast<namespaceName::enumName>(namespaceName::CuEnum_##enumName##_MetaTable[i].Value);      \
            }                                                                                                              \
            return buf;                                                                                                    \
        }                                                                                                                  \
    };                                                                                                                     \
                                                                                                                           \
    template <>                                                                                                            \
    struct CuEnum::Impl::EnumStrings<namespaceName::enumName>                                                              \
    {                                                                                                                      \
        constexpr std::array<std::string_view, namespaceName::CuEnum_##enumName##_MetaTableSize> operator()() const        \
        {                                                                                                                  \
            std::array<std::string_view, namespaceName::CuEnum_##enumName##_MetaTableSize> buf{};                          \
            for (size_t i = 0; i < namespaceName::CuEnum_##enumName##_MetaTableSize; ++i)                                  \
            {                                                                                                              \
                const auto &[_, begin, end] = namespaceName::CuEnum_##enumName##_MetaTable[i];                             \
                buf[i] = std::string_view(namespaceName::CuEnum_##enumName##_TrimString.data() + begin, end - begin);      \
            }                                                                                                              \
            return buf;                                                                                                    \
        }                                                                                                                  \
    }

/**
 * @brief 定义枚举并注册反射（同命名空间内使用 @c CuEnum_MakeEnumSpec(, name) ）。
 * @par Usage
 * @code
 * CuEnum_MakeEnum(Color, Red, Green, Blue);
 * CuEnum_MakeEnumSpec(, Color);
 * auto s = CuEnum::ToString(Color::Red);
 * @endcode
 */
#define CuEnum_MakeEnumWithType(enumName, type, ...)         \
    CuEnum_MakeEnumDefWithType(enumName, type, __VA_ARGS__); \
    CuEnum_MakeEnumSpec(, enumName)

/** @brief @c int 底层版 @c CuEnum_MakeEnumWithType 。 */
#define CuEnum_MakeEnum(enumName, ...) CuEnum_MakeEnumWithType(enumName, int, __VA_ARGS__)
