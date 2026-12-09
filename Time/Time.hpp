#pragma once

/**
 * @file Time.hpp
 * @brief 跨平台 @c gmtime / @c localtime 封装（命名空间 @c CuTime ）。
 */

#include "../Utility/Utility.hpp"

#include <ctime>

namespace CuTime
{
	inline void Gmt(tm *gmt, const time_t *time)
	{
#ifdef CU_UTIL_PLATFORM_WINDOWS
		gmtime_s(gmt, time);
#else
		gmtime_r(time, gmt);
#endif
	}

	inline void Local(tm *local, const time_t *time)
	{
#ifdef CU_UTIL_PLATFORM_WINDOWS
		localtime_s(local, time);
#else
		localtime_r(time, local);
#endif
	}
}
