#pragma once

/**
 * @file Exception.hpp
 * @brief 密码学模块异常类型。
 */

#include "../Exception/Except.hpp"
#include "../Utility/Utility.hpp"
#include "../String/String.hpp"

namespace CuCrypto
{
	CuExcept_MakeException(Exception, CuExcept, Exception);

#define CuCrypto__MakeExceptImpl(ex, ...) ex(CuUtil::String::Combine(__VA_ARGS__).data())
#define CuCrypto_MakeExcept(...) CuCrypto__MakeExceptImpl(Exception, __VA_ARGS__)
#define CuCrypto__MakeDynExceptImpl(ex, ...) ex(CuStr::Combine(__VA_ARGS__))
}