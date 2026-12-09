#pragma once

/**
 * @file Parallel.hpp
 * @brief 并行算法入口与默认后端选择（命名空间 @c CuParallel ）。
 *
 * @par 功能宏（@c CU_PARALLEL_*）
 * - 自动：@c CU_PARALLEL_HAS_STD_MT （需 @c __cpp_lib_execution ）/ @c CU_PARALLEL_HAS_STD / @c CU_PARALLEL_HAS_STD_ST
 * - 可选启用：@c CU_PARALLEL_HAS_TBB / @c CU_PARALLEL_HAS_OPENMP / @c CU_PARALLEL_HAS_ONEDPL （CMake 分别注入）
 * - 禁用（仅此两项）：@c CU_PARALLEL_DISABLE_STD_MT / @c CU_PARALLEL_DISABLE_STD
 * - 默认后端：@c CU_PARALLEL_DEFAULT_* ，须对应 Has* 已启用
 *
 * @par 未指定 Default* 时的优先级
 * StdMt > Tbb > OneDpl > OpenMP > Std > StdSt
 */

#include "../Utility/Utility.hpp"

#include <cstddef>
#include <iterator>
#include <version>

#if !defined(CU_PARALLEL_DISABLE_STD_MT)
#if defined(__cpp_lib_execution)
#define CU_PARALLEL_HAS_STD_MT 1
#endif
#endif

#if !defined(CU_PARALLEL_DISABLE_STD)
#define CU_PARALLEL_HAS_STD 1
#endif

#define CU_PARALLEL_HAS_STD_ST 1

#if defined(CU_PARALLEL_HAS_OPENMP) && !defined(_OPENMP)
#error CU_PARALLEL_HAS_OPENMP requires OpenMP (_OPENMP)
#endif

// Resolve default backend if user did not pick one.
#if !defined(CU_PARALLEL_DEFAULT_STD_MT) && !defined(CU_PARALLEL_DEFAULT_STD) && !defined(CU_PARALLEL_DEFAULT_STD_ST) \
	&& !defined(CU_PARALLEL_DEFAULT_TBB) && !defined(CU_PARALLEL_DEFAULT_OPENMP) && !defined(CU_PARALLEL_DEFAULT_ONEDPL)
#if defined(CU_PARALLEL_HAS_STD_MT)
#define CU_PARALLEL_DEFAULT_STD_MT 1
#elif defined(CU_PARALLEL_HAS_TBB)
#define CU_PARALLEL_DEFAULT_TBB 1
#elif defined(CU_PARALLEL_HAS_ONEDPL)
#define CU_PARALLEL_DEFAULT_ONEDPL 1
#elif defined(CU_PARALLEL_HAS_OPENMP)
#define CU_PARALLEL_DEFAULT_OPENMP 1
#elif defined(CU_PARALLEL_HAS_STD)
#define CU_PARALLEL_DEFAULT_STD 1
#elif defined(CU_PARALLEL_HAS_STD_ST)
#define CU_PARALLEL_DEFAULT_STD_ST 1
#endif
#endif

#ifdef CU_PARALLEL_HAS_STD_MT
#include "Parallel_StdMt.hpp"
#endif
#ifdef CU_PARALLEL_HAS_STD_ST
#include "Parallel_StdSt.hpp"
#endif
#ifdef CU_PARALLEL_HAS_STD
#include "Parallel_Std.hpp"
#endif
#ifdef CU_PARALLEL_HAS_TBB
#include "Parallel_Tbb.hpp"
#endif
#ifdef CU_PARALLEL_HAS_OPENMP
#include "Parallel_OpenMP.hpp"
#endif
#ifdef CU_PARALLEL_HAS_ONEDPL
#include "Parallel_OneDpl.hpp"
#endif

namespace CuParallel
{
#if defined(CU_PARALLEL_DEFAULT_STD_MT)
#ifndef CU_PARALLEL_HAS_STD_MT
#error CU_PARALLEL_DEFAULT_STD_MT requires CU_PARALLEL_HAS_STD_MT (__cpp_lib_execution)
#endif
	using Backend = StdMt;
#elif defined(CU_PARALLEL_DEFAULT_TBB)
#ifndef CU_PARALLEL_HAS_TBB
#error CU_PARALLEL_DEFAULT_TBB requires CU_PARALLEL_HAS_TBB
#endif
	using Backend = Tbb;
#elif defined(CU_PARALLEL_DEFAULT_ONEDPL)
#ifndef CU_PARALLEL_HAS_ONEDPL
#error CU_PARALLEL_DEFAULT_ONEDPL requires CU_PARALLEL_HAS_ONEDPL
#endif
	using Backend = OneDpl;
#elif defined(CU_PARALLEL_DEFAULT_OPENMP)
#ifndef CU_PARALLEL_HAS_OPENMP
#error CU_PARALLEL_DEFAULT_OPENMP requires CU_PARALLEL_HAS_OPENMP (_OPENMP)
#endif
	using Backend = OpenMP;
#elif defined(CU_PARALLEL_DEFAULT_STD)
#ifndef CU_PARALLEL_HAS_STD
#error CU_PARALLEL_DEFAULT_STD requires CU_PARALLEL_HAS_STD
#endif
	using Backend = Std;
#elif defined(CU_PARALLEL_DEFAULT_STD_ST)
#ifndef CU_PARALLEL_HAS_STD_ST
#error CU_PARALLEL_DEFAULT_STD_ST requires CU_PARALLEL_HAS_STD_ST
#endif
	using Backend = StdSt;
#elif defined(CU_PARALLEL_HAS_STD_MT)
	using Backend = StdMt;
#elif defined(CU_PARALLEL_HAS_TBB)
	using Backend = Tbb;
#elif defined(CU_PARALLEL_HAS_ONEDPL)
	using Backend = OneDpl;
#elif defined(CU_PARALLEL_HAS_OPENMP)
	using Backend = OpenMP;
#elif defined(CU_PARALLEL_HAS_STD)
	using Backend = Std;
#elif defined(CU_PARALLEL_HAS_STD_ST)
	using Backend = StdSt;
#else
#error CuParallel: no backend enabled
#endif

	template <typename Iter, typename Func>
	void ForEach(Iter beg, Iter end, Func func)
	{
		Backend::ForEach(beg, end, func);
	}

	template <typename Iter1, typename Iter2, typename Func>
	void Map(Iter1 beg, Iter1 end, Iter2 dst, Func func)
	{
		Backend::Map(beg, end, dst, func);
	}

	template <typename Iter1, typename Iter2>
	void Copy(Iter1 beg, Iter1 end, Iter2 dst)
	{
		Backend::Copy(beg, end, dst);
	}

	template <typename Iter1, typename Iter2>
	void CopyN(Iter1 beg, const std::size_t size, Iter2 dst)
	{
		Backend::CopyN(beg, size, dst);
	}

	template <typename Iter1, typename Iter2, typename Func>
	Iter2 CopyIf(Iter1 beg, Iter1 end, Iter2 dst, Func func)
	{
		return Backend::CopyIf(beg, end, dst, func);
	}

	template <typename Iter, typename Func>
	Iter MaxElement(Iter beg, Iter end, Func func)
	{
		return Backend::MaxElement(beg, end, func);
	}

	template <typename Iter>
	void Sort(Iter beg, Iter end)
	{
		Backend::Sort(beg, end);
	}

	template <typename Iter, typename Func>
	void Sort(Iter beg, Iter end, Func func)
	{
		Backend::Sort(beg, end, func);
	}

	template <typename Iter, typename Func>
	Iter Unique(Iter beg, Iter end, Func func)
	{
		return Backend::Unique(beg, end, func);
	}

	template <typename Iter>
	Iter Unique(Iter beg, Iter end)
	{
		return Backend::Unique(beg, end);
	}

	template <typename Iter, typename Func>
	typename std::iterator_traits<Iter>::difference_type CountIf(Iter beg, Iter end, Func func)
	{
		return Backend::CountIf(beg, end, func);
	}

	template <typename Iter>
	typename std::iterator_traits<Iter>::value_type Reduce(Iter beg, Iter end)
	{
		return Backend::Reduce(beg, end);
	}

	template <typename Iter>
	void Reverse(Iter beg, Iter end)
	{
		Backend::Reverse(beg, end);
	}
}
