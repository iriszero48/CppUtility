#pragma once

/**
 * @file Convert.hpp
 * @brief 数值/字符串转换（@c ToString / @c FromString 等，命名空间 @c CuConv ）。
 */

#include <charconv>
#include <optional>
#include <string>

#include "../Utility/Utility.hpp"

#ifndef CU_UTIL_COMPILER_MSVC
#include <sstream>
#endif

/**
 * @namespace CuConv
 * @brief 基于 @c std::to_chars / @c from_chars 的类型转换。
 */
namespace CuConv
{
	namespace Detail
	{
#ifndef CU_UTIL_COMPILER_MSVC
		template <typename T>
		[[nodiscard]] std::optional<std::string> ToStringStmImpl(const T &value) noexcept
		{
			try
			{
				std::ostringstream ss;
				ss << value;
				return ss.str();
			}
			catch (...)
			{
				return std::nullopt;
			}
		}

		template <typename T>
		[[nodiscard]] std::optional<T> FromStringStmImpl(const std::string &value) noexcept
		{
			try
			{
				T val;
				std::stringstream ss(value);
				ss >> val;
				return val;
			}
			catch (...)
			{
				return std::nullopt;
			}
		}
#endif

		template <typename T, typename Args>
		[[nodiscard]] std::optional<T> FromStringImpl(const std::string_view &value, const Args args) noexcept
		{
			T res{};
			const auto begin = value.data();
			const auto end = begin + value.length();
			if (auto [p, e] = std::from_chars(begin, end, res, args); e != std::errc{})
				return {};
			return res;
		}

		template <typename T, typename... Args>
		[[nodiscard]] std::optional<std::string> ToStringImpl(const T &value, Args &&...args) noexcept
		{
			char res[sizeof(T) * 8 + 1] = {0};
			if (auto [p, e] = std::to_chars(res, res + 65, value, std::forward<Args>(args)...); e != std::errc{})
				return {};
			return res;
		}
	}

	/**
	 * @brief 整数转字符串（@c std::to_chars ，可选进制）。
	 * @tparam T 整数类型。
	 * @param[in] value 待转换的整数。
	 * @param[in] base 进制，默认 10。
	 * @return 成功时为字符串，否则 @c std::nullopt 。
	 */
	template <typename T, std::enable_if_t<std::is_integral_v<T>, int> = 0>
	[[nodiscard]] decltype(auto) ToString(const T value, const int base = 10) noexcept
	{
		return Detail::ToStringImpl<T>(value, base);
	}

#ifdef CU_UTIL_COMPILER_MSVC
	/**
	 * @brief 浮点转字符串（@c std::to_chars ）。
	 * @tparam T 浮点类型。
	 * @param[in] value 待转换的值。
	 * @return 成功时为字符串，否则 @c std::nullopt 。
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, int> = 0>
	[[nodiscard]] decltype(auto) ToString(const T value) noexcept
	{
		return Detail::ToStringImpl<T>(value);
	}

	/**
	 * @brief 浮点转字符串（指定 @c std::chars_format ）。
	 * @tparam T 浮点类型。
	 * @param[in] value 待转换的值。
	 * @param[in] fmt 格式（general/fixed/scientific/hex ）。
	 * @return 成功时为字符串，否则 @c std::nullopt 。
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, int> = 0>
	[[nodiscard]] decltype(auto) ToString(const T value, const std::chars_format &fmt) noexcept
	{
		return Detail::ToStringImpl<T>(value, fmt);
	}

	/**
	 * @brief 浮点转字符串（格式与精度）。
	 * @tparam T 浮点类型。
	 * @param[in] value 待转换的值。
	 * @param[in] fmt 输出格式。
	 * @param[in] precision 有效位数或小数位数（取决于 @p fmt ）。
	 * @return 成功时为字符串，否则 @c std::nullopt 。
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, int> = 0>
	[[nodiscard]] decltype(auto) ToString(const T value, const std::chars_format &fmt, const int precision) noexcept
	{
		return Detail::ToStringImpl<T>(value, fmt, precision);
	}
#else
	/**
	 * @brief 浮点转字符串（非 MSVC 走字符串流回退）。
	 * @tparam T 浮点类型。
	 * @param[in] value 待转换的值。
	 * @return 成功时为字符串，否则 @c std::nullopt 。
	 */
	template <typename T, std::enable_if_t<std::is_floating_point_v<T>, int> = 0>
	[[nodiscard]] decltype(auto) ToString(const T value) noexcept
	{
		return Detail::ToStringStmImpl<T>(value);
	}
#endif

	/**
	 * @brief 从字符串解析整数。
	 * @tparam T 整数类型。
	 * @tparam Str 可转为 @c std::string_view 的字符串类型。
	 * @param[in] value 输入文本。
	 * @param[in] base 进制，默认 10。
	 * @return 解析成功为值，否则 @c std::nullopt 。
	 */
	template <typename T, typename Str, std::enable_if_t<std::is_integral_v<T>, int> = 0>
	[[nodiscard]] decltype(auto) FromString(const Str value, const int base = 10) noexcept
	{
		return Detail::FromStringImpl<T>(value, base);
	}

#ifdef CU_UTIL_COMPILER_MSVC
	/**
	 * @brief 从字符串解析浮点数（@c std::from_chars ）。
	 * @tparam T 浮点类型。
	 * @tparam Str 字符串类型。
	 * @param[in] value 输入文本。
	 * @param[in] fmt 解析格式，默认 general。
	 * @return 解析成功为值，否则 @c std::nullopt 。
	 */
	template <typename T, typename Str, std::enable_if_t<std::is_floating_point_v<T>, int> = 0>
	[[nodiscard]] decltype(auto) FromString(const Str value,
											const std::chars_format &fmt = std::chars_format::general) noexcept
	{
		return Detail::FromStringImpl<T>(value, fmt);
	}
#else
    /**
	 * @brief 从字符串解析浮点数（@c std::from_chars ）。
	 * @tparam T 浮点类型。
	 * @tparam Str 字符串类型。
	 * @param[in] value 输入文本。
	 * @param[in] fmt 解析格式，默认 general。
	 * @return 解析成功为值，否则 @c std::nullopt 。
	 */
	template <typename T, typename Str, std::enable_if_t<std::is_floating_point_v<T>, int> = 0>
	[[nodiscard]] decltype(auto) FromString(const Str &value) noexcept
	{
		return Detail::FromStringStmImpl<T>(std::string(value));
	}
#endif
}