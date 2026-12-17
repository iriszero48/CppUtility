#pragma once

/**
 * @file LogLevel.hpp
 * @brief 日志级别枚举 @c LogLevel 。
 */

#include "../Enum/Enum.hpp"

/**
 * @namespace CuLog
 * @brief 异步分级日志写入与输出线程。
 */
namespace CuLog
{
	/** @brief 日志级别：@c None 为哨兵（用于退出日志线程），其余从 Error 到 Debug 逐级更详细。 */
    CuEnum_MakeEnumDef(LogLevel, None, Error, Warn, Info, Verb, Debug);
};

/** @brief 为 @c CuLog::LogLevel 特化 @c CuEnum::ToString / @c FromString / @c Values / @c Strings 。 */
CuEnum_MakeEnumSpec(CuLog, LogLevel);
