#pragma once

/**
 * @file Ranges.hpp
 * @brief Ranges 算法入口与默认后端（命名空间 @c CuRanges ）。
 *
 * @par 功能宏（@c CU_RANGES_*）
 * - 自动：@c CU_RANGES_HAS_STD （需 @c __cpp_lib_ranges ）/ @c CU_RANGES_HAS_STL （始终开）
 * - 可选启用：@c CU_RANGES_HAS_RANGE_V3 （由 CMake 注入）
 * - 禁用（仅此项）：@c CU_RANGES_DISABLE_STD
 * - 默认后端：@c CU_RANGES_USE_DEFAULT_* ，须对应 HAS_* 已启用
 *
 * @par 未指定 Default* 时的优先级
 * Std > RangeV3 > Stl
 */

#include <utility>
#include <version>

#if !defined(CU_RANGES_DISABLE_STD)
#if defined(__cpp_lib_ranges)
/** @def CU_RANGES_HAS_STD
 *  @brief 已启用 C++20 @c std::ranges 后端（需 @c __cpp_lib_ranges ）。
 */
#define CU_RANGES_HAS_STD 1
#endif
#endif

/** @def CU_RANGES_HAS_STL
 *  @brief 已启用基于经典 STL 算法的兼容后端（始终可用）。
 */
#define CU_RANGES_HAS_STL 1

#if !defined(CU_RANGES_USE_DEFAULT_STD) && !defined(CU_RANGES_USE_DEFAULT_RANGE_V3) && !defined(CU_RANGES_USE_DEFAULT_STL)
#if defined(CU_RANGES_HAS_STD)
#define CU_RANGES_USE_DEFAULT_STD 1
#elif defined(CU_RANGES_HAS_RANGE_V3)
#define CU_RANGES_USE_DEFAULT_RANGE_V3 1
#elif defined(CU_RANGES_HAS_STL)
#define CU_RANGES_USE_DEFAULT_STL 1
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

/**
 * @namespace CuRanges
 * @brief Ranges 算法统一入口与默认后端转发。
 */
namespace CuRanges
{
	/** @brief 默认 Ranges 后端（@c CU_RANGES_USE_DEFAULT_* ）。 */
#if defined(CU_RANGES_USE_DEFAULT_STD)
#ifndef CU_RANGES_HAS_STD
#error CU_RANGES_USE_DEFAULT_STD requires CU_RANGES_HAS_STD (__cpp_lib_ranges)
#endif
	using Backend = Std;
#elif defined(CU_RANGES_USE_DEFAULT_RANGE_V3)
#ifndef CU_RANGES_HAS_RANGE_V3
#error CU_RANGES_USE_DEFAULT_RANGE_V3 requires CU_RANGES_HAS_RANGE_V3
#endif
	using Backend = RangeV3;
#elif defined(CU_RANGES_USE_DEFAULT_STL)
#ifndef CU_RANGES_HAS_STL
#error CU_RANGES_USE_DEFAULT_STL requires CU_RANGES_HAS_STL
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

	/**
	 * @brief 稳定排序容器（委托 @c Backend ）。
	 * @tparam Cont 容器类型
	 * @param[inout] cont 待排序容器
	 */
	template <typename Cont>
	void StableSort(Cont &cont)
	{
		Backend::StableSort(cont);
	}

	/**
	 * @brief 用生成器 @p func 填充容器每个元素。
	 * @tparam Cont 容器类型
	 * @tparam F 生成函数类型
	 * @param[inout] cont 目标容器
	 * @param[in] func 元素生成函数
	 */
	template <typename Cont, typename F>
	void Generate(Cont &cont, F &&func)
	{
		Backend::Generate(cont, std::forward<F>(func));
	}

	/**
	 * @brief 返回首个使 @p func 为真的迭代器/位置（后端语义）。
	 * @tparam Cont 容器类型
	 * @tparam F 谓词类型
	 * @param[in] cont 输入容器
	 * @param[in] func 谓词
	 * @return 首个匹配位置；无匹配时为末尾
	 */
	template <typename Cont, typename F>
	decltype(auto) FindIf(const Cont &cont, F &&func)
	{
		return Backend::FindIf(cont, std::forward<F>(func));
	}
}
