#pragma once

/**
 * @file Parallel.hpp
 * @brief 并行算法入口与默认后端选择（命名空间 @c CuParallel ）。
 *
 * @par 功能宏（@c CU_PARALLEL_*）
 * - 自动：@c CU_PARALLEL_HAS_STD_MT （需 @c __cpp_lib_execution ）/ @c CU_PARALLEL_HAS_STD / @c CU_PARALLEL_HAS_STD_ST
 * - 可选启用：@c CU_PARALLEL_HAS_TBB / @c CU_PARALLEL_HAS_OPENMP / @c CU_PARALLEL_HAS_ONEDPL （CMake 分别注入）
 * - 禁用（仅此两项）：@c CU_PARALLEL_DISABLE_STD_MT / @c CU_PARALLEL_DISABLE_STD
 * - 默认后端：@c CU_PARALLEL_USE_DEFAULT_* ，须对应 HAS_* 已启用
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
/** @def CU_PARALLEL_HAS_STD_MT
 *  @brief 已启用 @c std::execution 并行后端（需 @c __cpp_lib_execution ）。
 */
#define CU_PARALLEL_HAS_STD_MT 1
#endif
#endif

#if !defined(CU_PARALLEL_DISABLE_STD)
/** @def CU_PARALLEL_HAS_STD
 *  @brief 已启用标准库顺序算法“并行”占位后端（同单线程语义）。
 */
#define CU_PARALLEL_HAS_STD 1
#endif

/** @def CU_PARALLEL_HAS_STD_ST
 *  @brief 已启用单线程串行后端（始终可用）。
 */
#define CU_PARALLEL_HAS_STD_ST 1

#if defined(CU_PARALLEL_HAS_OPENMP) && !defined(_OPENMP)
#error CU_PARALLEL_HAS_OPENMP requires OpenMP (_OPENMP)
#endif

// Resolve default backend if user did not pick one.
#if !defined(CU_PARALLEL_USE_DEFAULT_STD_MT) && !defined(CU_PARALLEL_USE_DEFAULT_STD) && !defined(CU_PARALLEL_USE_DEFAULT_STD_ST) \
	&& !defined(CU_PARALLEL_USE_DEFAULT_TBB) && !defined(CU_PARALLEL_USE_DEFAULT_OPENMP) && !defined(CU_PARALLEL_USE_DEFAULT_ONEDPL)
#if defined(CU_PARALLEL_HAS_STD_MT)
#define CU_PARALLEL_USE_DEFAULT_STD_MT 1
#elif defined(CU_PARALLEL_HAS_TBB)
#define CU_PARALLEL_USE_DEFAULT_TBB 1
#elif defined(CU_PARALLEL_HAS_ONEDPL)
#define CU_PARALLEL_USE_DEFAULT_ONEDPL 1
#elif defined(CU_PARALLEL_HAS_OPENMP)
#define CU_PARALLEL_USE_DEFAULT_OPENMP 1
#elif defined(CU_PARALLEL_HAS_STD)
#define CU_PARALLEL_USE_DEFAULT_STD 1
#elif defined(CU_PARALLEL_HAS_STD_ST)
#define CU_PARALLEL_USE_DEFAULT_STD_ST 1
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

/**
 * @namespace CuParallel
 * @brief 并行标准算法；通过编译宏选择具体后端并以 @c Backend 转发调用。
 */
namespace CuParallel
{
	/** @brief 默认并行后端；由 @c CU_PARALLEL_USE_DEFAULT_* 与可用 @c CU_PARALLEL_HAS_* 解析。 */
#if defined(CU_PARALLEL_USE_DEFAULT_STD_MT)
#ifndef CU_PARALLEL_HAS_STD_MT
#error CU_PARALLEL_USE_DEFAULT_STD_MT requires CU_PARALLEL_HAS_STD_MT (__cpp_lib_execution)
#endif
	using Backend = StdMt;
#elif defined(CU_PARALLEL_USE_DEFAULT_TBB)
#ifndef CU_PARALLEL_HAS_TBB
#error CU_PARALLEL_USE_DEFAULT_TBB requires CU_PARALLEL_HAS_TBB
#endif
	using Backend = Tbb;
#elif defined(CU_PARALLEL_USE_DEFAULT_ONEDPL)
#ifndef CU_PARALLEL_HAS_ONEDPL
#error CU_PARALLEL_USE_DEFAULT_ONEDPL requires CU_PARALLEL_HAS_ONEDPL
#endif
	using Backend = OneDpl;
#elif defined(CU_PARALLEL_USE_DEFAULT_OPENMP)
#ifndef CU_PARALLEL_HAS_OPENMP
#error CU_PARALLEL_USE_DEFAULT_OPENMP requires CU_PARALLEL_HAS_OPENMP (_OPENMP)
#endif
	using Backend = OpenMP;
#elif defined(CU_PARALLEL_USE_DEFAULT_STD)
#ifndef CU_PARALLEL_HAS_STD
#error CU_PARALLEL_USE_DEFAULT_STD requires CU_PARALLEL_HAS_STD
#endif
	using Backend = Std;
#elif defined(CU_PARALLEL_USE_DEFAULT_STD_ST)
#ifndef CU_PARALLEL_HAS_STD_ST
#error CU_PARALLEL_USE_DEFAULT_STD_ST requires CU_PARALLEL_HAS_STD_ST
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

	/**
	 * @brief 对区间 @p [beg, end) 内每个元素并行调用 @p func 。
	 * @tparam Iter 输入迭代器
	 * @tparam Func 可调用对象，签名为 @c void(value_type) 或等价
	 * @param[in] beg 区间起始
	 * @param[in] end 区间末尾（不含）
	 * @param[in] func 对每个元素执行的操作
	 *
	 * @par Usage
	 * @code
	 * std::vector<int> v{1, 2, 3};
	 * CuParallel::ForEach(v.begin(), v.end(), [](int& x) { x *= 2; });
	 * @endcode
	 */
	template <typename Iter, typename Func>
	void ForEach(Iter beg, Iter end, Func func)
	{
		Backend::ForEach(beg, end, func);
	}

	/**
	 * @brief 并行 @c transform ：将 @p [beg,end) 经 @p func 映射写入从 @p dst 起的输出序列。
	 * @tparam Iter1 输入迭代器
	 * @tparam Iter2 输出迭代器
	 * @tparam Func 映射函数
	 * @param[in] beg 源区间起始
	 * @param[in] end 源区间末尾
	 * @param[out] dst 输出起始
	 * @param[in] func 映射函数
	 */
	template <typename Iter1, typename Iter2, typename Func>
	void Map(Iter1 beg, Iter1 end, Iter2 dst, Func func)
	{
		Backend::Map(beg, end, dst, func);
	}

	/**
	 * @brief 并行拷贝元素到输出迭代器。
	 * @param[in] beg 源起始
	 * @param[in] end 源末尾
	 * @param[out] dst 目标写入位置
	 *
	 * @par Usage
	 * @code
	 * std::vector<int> src{1, 2, 3}, dst(3);
	 * CuParallel::Copy(src.begin(), src.end(), dst.begin());
	 * @endcode
	 */
	template <typename Iter1, typename Iter2>
	void Copy(Iter1 beg, Iter1 end, Iter2 dst)
	{
		Backend::Copy(beg, end, dst);
	}

	/**
	 * @brief 并行拷贝前 @p size 个元素到 @p dst 。
	 * @tparam Iter1 输入迭代器
	 * @tparam Iter2 输出迭代器
	 * @param[in] beg 源起始
	 * @param[in] size 元素个数
	 * @param[out] dst 目标写入位置
	 */
	template <typename Iter1, typename Iter2>
	void CopyN(Iter1 beg, const std::size_t size, Iter2 dst)
	{
		Backend::CopyN(beg, size, dst);
	}

	/**
	 * @brief 并行条件拷贝；返回输出序列中最后一个被写入元素之后的位置。
	 * @tparam Iter1 输入迭代器
	 * @tparam Iter2 输出迭代器
	 * @tparam Func 谓词
	 * @param[in] beg 源起始
	 * @param[in] end 源末尾
	 * @param[out] dst 输出起始
	 * @param[in] func 复制条件
	 * @return 输出区间尾后迭代器
	 */
	template <typename Iter1, typename Iter2, typename Func>
	Iter2 CopyIf(Iter1 beg, Iter1 end, Iter2 dst, Func func)
	{
		return Backend::CopyIf(beg, end, dst, func);
	}

	/**
	 * @brief 并行查找使 @p func 最大的元素迭代器。
	 * @tparam Iter 输入迭代器
	 * @tparam Func 投影或比较函数
	 * @param[in] beg 区间起始
	 * @param[in] end 区间末尾
	 * @param[in] func 比较函数
	 * @return 最大元素迭代器
	 */
	template <typename Iter, typename Func>
	Iter MaxElement(Iter beg, Iter end, Func func)
	{
		return Backend::MaxElement(beg, end, func);
	}

	/**
	 * @brief 并行排序（默认 @c operator< ）。
	 * @tparam Iter 随机访问迭代器
	 * @param[in] beg 区间起始
	 * @param[in] end 区间末尾
	 */
	template <typename Iter>
	void Sort(Iter beg, Iter end)
	{
		Backend::Sort(beg, end);
	}

	/**
	 * @brief 并行排序（自定义比较 @p func ）。
	 * @tparam Iter 随机访问迭代器
	 * @tparam Func 严格弱序比较
	 * @param[in] beg 区间起始
	 * @param[in] end 区间末尾
	 * @param[in] func 比较函数
	 */
	template <typename Iter, typename Func>
	void Sort(Iter beg, Iter end, Func func)
	{
		Backend::Sort(beg, end, func);
	}

	/**
	 * @brief 并行去重（相等性由 @p func 定义）；返回新逻辑末尾。
	 * @tparam Iter 前向迭代器
	 * @tparam Func 等价谓词
	 * @param[in] beg 区间起始
	 * @param[in] end 区间末尾
	 * @param[in] func 相邻等价判断
	 * @return 去重后逻辑末尾
	 */
	template <typename Iter, typename Func>
	Iter Unique(Iter beg, Iter end, Func func)
	{
		return Backend::Unique(beg, end, func);
	}

	/**
	 * @brief 并行去重（相邻元素 @c operator== ）；返回新逻辑末尾。
	 * @tparam Iter 前向迭代器
	 * @param[in] beg 区间起始
	 * @param[in] end 区间末尾
	 * @return 去重后逻辑末尾
	 */
	template <typename Iter>
	Iter Unique(Iter beg, Iter end)
	{
		return Backend::Unique(beg, end);
	}

	/**
	 * @brief 并行统计满足 @p func 的元素个数。
	 * @tparam Iter 输入迭代器
	 * @tparam Func 谓词
	 * @param[in] beg 区间起始
	 * @param[in] end 区间末尾
	 * @param[in] func 计数条件
	 * @return 满足条件的个数
	 */
	template <typename Iter, typename Func>
	typename std::iterator_traits<Iter>::difference_type CountIf(Iter beg, Iter end, Func func)
	{
		return Backend::CountIf(beg, end, func);
	}

	/**
	 * @brief 并行对元素类型求和（要求可加）。
	 * @tparam Iter 输入迭代器
	 * @param[in] beg 区间起始
	 * @param[in] end 区间末尾
	 * @return 累加结果
	 */
	template <typename Iter>
	typename std::iterator_traits<Iter>::value_type Reduce(Iter beg, Iter end)
	{
		return Backend::Reduce(beg, end);
	}

	/**
	 * @brief 并行反转区间内元素顺序。
	 * @tparam Iter 双向迭代器
	 * @param[in] beg 区间起始
	 * @param[in] end 区间末尾
	 */
	template <typename Iter>
	void Reverse(Iter beg, Iter end)
	{
		Backend::Reverse(beg, end);
	}
}
