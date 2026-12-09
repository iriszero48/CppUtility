#pragma once

/**
 * @file Assert.hpp
 * @brief 断言宏：失败时抛出 @c CuAssert::AssertError 。
 * @note @c CuAssert(expr) / @c CuAssert_What(expr, what) 。
 */

#include "../Utility/Utility.hpp"
#include "../Exception/Except.hpp"

namespace CuAssert
{
	CuExcept_MakeException(AssertError, CuExcept, Exception);

#define CuAssert_What(expr, what) if (!(expr)) throw CuAssert::AssertError(what)
#define CuAssert(expr) CuAssert_What(expr, (CuUtil::String::Combine("CuAssert(" #expr ") failed.").data()))
}
