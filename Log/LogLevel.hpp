#pragma once

/**
 * @file LogLevel.hpp
 * @brief 日志级别枚举 @c LogLevel 。
 */

#include "../Enum/Enum.hpp"

namespace CuLog
{
    CuEnum_MakeEnumDef(LogLevel, None, Error, Warn, Info, Verb, Debug);
};

CuEnum_MakeEnumSpec(CuLog, LogLevel);
