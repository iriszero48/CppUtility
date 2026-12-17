#pragma once

/**
 * @file Time.hpp
 * @brief 跨平台 @c gmtime / @c localtime 封装（命名空间 @c CuTime ）。
 */

#include "../Utility/Utility.hpp"

#include <ctime>

/**
 * @namespace CuTime
 * @brief 线程安全的 @c gmtime / @c localtime 包装。
 */
namespace CuTime
{
	/**
	 * @brief 将 @p time 转为 UTC 并写入 @p gmt 。
	 * @param[out] gmt UTC broken-down 时间
	 * @param[in] time 输入日历时间
	 */
	inline void Gmt(tm *gmt, const time_t *time)
	{
#ifdef CU_UTIL_PLATFORM_WINDOWS
		gmtime_s(gmt, time);
#else
		gmtime_r(time, gmt);
#endif
	}

	/**
	 * @brief 将 @p time 转为本地时间并写入 @p local 。
	 * @param[out] local 本地 broken-down 时间
	 * @param[in] time 输入日历时间
	 */
	inline void Local(tm *local, const time_t *time)
	{
#ifdef CU_UTIL_PLATFORM_WINDOWS
		localtime_s(local, time);
#else
		localtime_r(time, local);
#endif
	}
}
