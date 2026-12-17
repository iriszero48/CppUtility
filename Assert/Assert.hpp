#pragma once

/**
 * @file Assert.hpp
 * @brief 断言宏：失败时抛出 @c CuAssert::AssertError 。
 * @note @c CuAssert(expr) / @c CuAssert_What(expr, what) 。
 */

#include "../Utility/Utility.hpp"
#include "../Exception/Except.hpp"

/**
 * @namespace CuAssert
 * @brief 失败时抛出异常的断言宏。
 */
namespace CuAssert
{
	/** @brief 断言失败时抛出的异常类型。 */
	CuExcept_MakeException(AssertError, CuExcept, Exception);

	/** @brief 条件为假时抛出 @c AssertError ，消息为 @p what 。 */
#define CuAssert_What(expr, what) if (!(expr)) throw CuAssert::AssertError(what)
	/** @brief 条件为假时抛出含表达式文本的 @c AssertError 。 */
#define CuAssert(expr) CuAssert_What(expr, (CuUtil::String::Combine("CuAssert(" #expr ") failed.").data()))
}
