#pragma once

/**
 * @file Ranges.hpp
 * @brief Ranges 算法入口与默认后端（命名空间 @c CuRanges ）。
 *
 * @par 功能宏（@c CU_RANGES_*）
 * - 自动：@c CU_RANGES_HAS_STD （需 @c __cpp_lib_ranges ）/ @c CU_RANGES_HAS_STL （始终开）
 * - 可选启用：@c CU_RANGES_HAS_RANGE_V3 （由 CMake 注入）
 * - 禁用（仅此项）：@c CU_RANGES_DISABLE_STD
 * - 默认后端：@c CU_RANGES_DEFAULT_* ，须对应 Has* 已启用
 *
 * @par 未指定 Default* 时的优先级
 * Std > RangeV3 > Stl
 */

#include <utility>
#include <version>

#if !defined(CU_RANGES_DISABLE_STD)
#if defined(__cpp_lib_ranges)
#define CU_RANGES_HAS_STD 1
#endif
#endif

#define CU_RANGES_HAS_STL 1

#if !defined(CU_RANGES_DEFAULT_STD) && !defined(CU_RANGES_DEFAULT_RANGE_V3) && !defined(CU_RANGES_DEFAULT_STL)
#if defined(CU_RANGES_HAS_STD)
#define CU_RANGES_DEFAULT_STD 1
#elif defined(CU_RANGES_HAS_RANGE_V3)
#define CU_RANGES_DEFAULT_RANGE_V3 1
#elif defined(CU_RANGES_HAS_STL)
#define CU_RANGES_DEFAULT_STL 1
#endif
#endif

#ifdef CU_RANGES_HAS_STD
#include "Ranges_Std.hpp"
#endif
#ifdef CU_RANGES_HAS_RANGE_V3
#include "Ranges_RangeV3.hpp"
#endif
#ifdef CU_RANGES_HAS_STL
#include "Ranges_Stl.hpp"
#endif

namespace CuRanges
{
#if defined(CU_RANGES_DEFAULT_STD)
#ifndef CU_RANGES_HAS_STD
#error CU_RANGES_DEFAULT_STD requires CU_RANGES_HAS_STD (__cpp_lib_ranges)
#endif
	using Backend = Std;
#elif defined(CU_RANGES_DEFAULT_RANGE_V3)
#ifndef CU_RANGES_HAS_RANGE_V3
#error CU_RANGES_DEFAULT_RANGE_V3 requires CU_RANGES_HAS_RANGE_V3
#endif
	using Backend = RangeV3;
#elif defined(CU_RANGES_DEFAULT_STL)
#ifndef CU_RANGES_HAS_STL
#error CU_RANGES_DEFAULT_STL requires CU_RANGES_HAS_STL
#endif
	using Backend = Stl;
#elif defined(CU_RANGES_HAS_STD)
	using Backend = Std;
#elif defined(CU_RANGES_HAS_RANGE_V3)
	using Backend = RangeV3;
#elif defined(CU_RANGES_HAS_STL)
	using Backend = Stl;
#else
#error CuRanges: no backend enabled
#endif

	template <typename Cont>
	void StableSort(Cont &cont)
	{
		Backend::StableSort(cont);
	}

	template <typename Cont, typename F>
	void Generate(Cont &cont, F &&func)
	{
		Backend::Generate(cont, std::forward<F>(func));
	}

	template <typename Cont, typename F>
	decltype(auto) FindIf(const Cont &cont, F &&func)
	{
		return Backend::FindIf(cont, std::forward<F>(func));
	}
}
