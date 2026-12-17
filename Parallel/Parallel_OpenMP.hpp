#pragma once

/**
 * @file Parallel_OpenMP.hpp
 * @brief OpenMP 并行后端（CU_PARALLEL_HAS_OPENMP）。
 * @par 启用宏
 * - @c CU_PARALLEL_HAS_OPENMP
 */

#include "IBackend.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <iterator>
#include <utility>
#include <vector>

#ifdef CU_PARALLEL_HAS_OPENMP
#include <omp.h>

namespace CuParallel
{
	/** @brief 并行后端：OpenMP 实现。 */
	struct OpenMP : IBackend<OpenMP>
	{
		/**
		 * @brief 对 @p [beg,end) 内每个元素调用 @p func 。
		 * @tparam Iter 输入迭代器
		 * @tparam Func 可调用对象
		 * @param[in] beg 区间起始
		 * @param[in] end 区间末尾（不含）
		 * @param[in] func 元素处理函数 
		 */
		template <typename Iter, typename Func>
		static void ForEach(Iter beg, Iter end, Func func)
		{
			const auto size = end - beg;
			if (size <= 0)
				return;
#pragma omp parallel for
			for (long long i = 0; i < size; ++i)
			{
				func(*(beg + i));
			}
		}

		/**
		 * @brief 将 @p [beg,end) 映射写入从 @p dst 起的输出序列。
		 * @tparam Iter1 输入迭代器
		 * @tparam Iter2 输出迭代器
		 * @tparam Func 映射函数
		 * @param[in] beg 源区间起始
		 * @param[in] end 源区间末尾
		 * @param[out] dst 输出起始
		 * @param[in] func 映射函数 
		 */
		template <typename Iter1, typename Iter2, typename Func>
		static void Map(Iter1 beg, Iter1 end, Iter2 dst, Func func)
		{
			const auto size = end - beg;
			if (size <= 0)
				return;
#pragma omp parallel for
			for (long long i = 0; i < size; ++i)
			{
				*(dst + i) = func(*(beg + i));
			}
		}

		/**
		 * @brief 并行拷贝 @p [beg,end) 到 @p dst 。
		 * @tparam Iter1 输入迭代器
		 * @tparam Iter2 输出迭代器
		 * @param[in] beg 源起始
		 * @param[in] end 源末尾
		 * @param[out] dst 目标写入位置 
		 */
		template <typename Iter1, typename Iter2>
		static void Copy(Iter1 beg, Iter1 end, Iter2 dst)
		{
			using T = typename std::iterator_traits<Iter2>::value_type;
			const auto size = end - beg;
			if (size <= 0)
				return;
#pragma omp parallel for
			for (long long i = 0; i < size; ++i)
			{
				T val = *(beg + i);
				*(dst + i) = std::move(val);
			}
		}

		/**
		 * @brief 拷贝前 @p size 个元素到 @p dst 。
		 * @tparam Iter1 输入迭代器
		 * @tparam Iter2 输出迭代器
		 * @param[in] beg 源起始
		 * @param[in] size 元素个数
		 * @param[out] dst 目标写入位置 
		 */
		template <typename Iter1, typename Iter2>
		static void CopyN(Iter1 beg, const std::size_t size, Iter2 dst)
		{
			using T = typename std::iterator_traits<Iter2>::value_type;
			if (size == 0)
				return;
#pragma omp parallel for
			for (long long i = 0; i < static_cast<long long>(size); ++i)
			{
				T val = *(beg + i);
				*(dst + i) = std::move(val);
			}
		}

		/**
		 * @brief 条件拷贝；返回输出序列中最后一个写入元素之后的位置。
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
		static Iter2 CopyIf(Iter1 beg, Iter1 end, Iter2 dst, Func func)
		{
			const auto size = static_cast<std::size_t>(end - beg);
			if (size == 0)
				return dst;
			std::vector<char> keep(size);
#pragma omp parallel for
			for (long long i = 0; i < static_cast<long long>(size); ++i)
			{
				keep[i] = func(*(beg + i)) ? 1 : 0;
			}
			for (std::size_t i = 0; i < size; ++i)
			{
				if (keep[i])
				{
					*dst = *(beg + i);
					++dst;
				}
			}
			return dst;
		}

		/**
		 * @brief 查找使 @p func 最大的元素。
		 * @tparam Iter 输入迭代器
		 * @tparam Func 投影或比较函数
		 * @param[in] beg 区间起始
		 * @param[in] end 区间末尾
		 * @param[in] func 比较函数
		 * @return 最大元素迭代器 
		 */
		template <typename Iter, typename Func>
		static Iter MaxElement(Iter beg, Iter end, Func func)
		{
			const auto size = end - beg;
			if (size <= 0)
				return end;
			const auto thxNum = omp_get_max_threads();
			auto maxValues = std::vector<Iter>(thxNum, beg);
#pragma omp parallel shared(maxValues)
			{
				const auto id = omp_get_thread_num();
#pragma omp for
				for (long long i = 0; i < size; ++i)
				{
					if (auto &maxVal = maxValues[id]; !func(*(beg + i), *maxVal))
						maxVal = beg + i;
				}
			}
			return *std::max_element(maxValues.begin(), maxValues.end(),
									 [&](auto &l, auto &r)
									 { return func(*l, *r); });
		}

		/**
		 * @brief 并行排序（自定义 @p func ）。
		 * @tparam Iter 随机访问迭代器
		 * @tparam Func 严格弱序比较
		 * @param[in] beg 区间起始
		 * @param[in] end 区间末尾
		 * @param[in] func 比较函数 
		 */
		template <typename Iter, typename Func>
		static void Sort(Iter beg, Iter end, Func func)
		{
			const auto size = end - beg;
			if (size <= 1)
				return;
			const auto thxNum = static_cast<std::size_t>(std::max(1, omp_get_max_threads()));
			const auto threadCount = std::min(thxNum, static_cast<std::size_t>(size));
			const auto chunkSize = size / static_cast<decltype(size)>(threadCount);
			std::vector<Iter> begVec{};
			for (std::size_t i = 0; i < threadCount; ++i)
				begVec.emplace_back(beg + i * chunkSize);
			begVec.emplace_back(end);
#pragma omp parallel for shared(begVec)
			for (long long i = 0; i < static_cast<long long>(threadCount); ++i)
			{
				std::sort(begVec[i], begVec[i + 1], func);
			}
			while (begVec.size() > 2)
			{
#pragma omp parallel for
				for (long long i = 0; i < static_cast<long long>(begVec.size()) - 2; i += 2)
				{
					std::inplace_merge(begVec[i], begVec[i + 1], begVec[i + 2], func);
				}
				std::vector<Iter> newBegVec{};
				for (std::size_t i = 0; i < begVec.size(); i += 2)
					newBegVec.emplace_back(begVec[i]);
				if ((begVec.size() & 1) == 0)
					newBegVec.emplace_back(end);
				begVec = newBegVec;
			}
		}

		/**
		 * @brief 并行排序（默认升序）。
		 * @tparam Iter 随机访问迭代器
		 * @param[in] beg 区间起始
		 * @param[in] end 区间末尾 
		 */
		template <typename Iter>
		static void Sort(Iter beg, Iter end)
		{
			Sort(beg, end, std::less<>{});
		}

		/**
		 * @brief 并行去重（由 @p func 定义相等）。
		 * @tparam Iter 前向迭代器
		 * @tparam Func 等价谓词
		 * @param[in] beg 区间起始
		 * @param[in] end 区间末尾
		 * @param[in] func 相邻等价判断
		 * @return 去重后逻辑末尾 
		 */
		template <typename Iter, typename Func>
		static Iter Unique(Iter beg, Iter end, Func func)
		{
			return std::unique(beg, end, func);
		}

		/**
		 * @brief 并行去重（相邻 @c operator== ）。
		 * @tparam Iter 前向迭代器
		 * @param[in] beg 区间起始
		 * @param[in] end 区间末尾
		 * @return 去重后逻辑末尾 
		 */
		template <typename Iter>
		static Iter Unique(Iter beg, Iter end)
		{
			return std::unique(beg, end);
		}

		/**
		 * @brief 统计满足 @p func 的元素个数。
		 * @tparam Iter 输入迭代器
		 * @tparam Func 谓词
		 * @param[in] beg 区间起始
		 * @param[in] end 区间末尾
		 * @param[in] func 计数条件
		 * @return 满足条件的个数 
		 */
		template <typename Iter, typename Func>
		static typename std::iterator_traits<Iter>::difference_type CountIf(Iter beg, Iter end, Func func)
		{
			using T = typename std::iterator_traits<Iter>::difference_type;
			const auto size = end - beg;
			if (size <= 0)
				return T(0);
			T count = 0;
#pragma omp parallel for reduction(+ : count)
			for (long long i = 0; i < size; ++i)
			{
				count += func(*(beg + i)) ? 1 : 0;
			}
			return count;
		}

		/**
		 * @brief 对元素类型求和。
		 * @tparam Iter 输入迭代器
		 * @param[in] beg 区间起始
		 * @param[in] end 区间末尾
		 * @return 累加结果 
		 */
		template <typename Iter>
		static typename std::iterator_traits<Iter>::value_type Reduce(Iter beg, Iter end)
		{
			using T = typename std::iterator_traits<Iter>::value_type;
			const auto size = end - beg;
			if (size <= 0)
				return T{};
			T res = T{};
#pragma omp parallel for reduction(+ : res)
			for (long long i = 0; i < size; ++i)
			{
				res += *(beg + i);
			}
			return res;
		}

		/**
		 * @brief 反转区间内元素顺序。
		 * @tparam Iter 双向迭代器
		 * @param[in] beg 区间起始
		 * @param[in] end 区间末尾 
		 */
		template <typename Iter>
		static void Reverse(Iter beg, Iter end)
		{
			const auto size = end - beg;
			if (size <= 1)
				return;
			const auto count = static_cast<std::size_t>(size) / 2;
#pragma omp parallel for
			for (long long i = 0; i < static_cast<long long>(count); ++i)
			{
				using std::swap;
				swap(*(beg + i), *(beg + (size - 1 - i)));
			}
		}
	};
}
#endif // CU_PARALLEL_HAS_OPENMP
