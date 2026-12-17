#pragma once

/**
 * @file Parallel_Tbb.hpp
 * @brief oneTBB 并行后端（CU_PARALLEL_HAS_TBB）。
 * @par 启用宏
 * - @c CU_PARALLEL_HAS_TBB
 */

#include "IBackend.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <iterator>
#include <numeric>
#include <optional>
#include <utility>
#include <vector>

#include <tbb/parallel_for.h>
#include <tbb/parallel_reduce.h>
#include <tbb/parallel_sort.h>

#ifdef CU_PARALLEL_HAS_TBB
namespace CuParallel
{
	/** @brief 并行后端：Tbb 实现。 */
	struct Tbb : IBackend<Tbb>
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
			tbb::parallel_for(tbb::blocked_range(beg, end),
							  [=](tbb::blocked_range<Iter> &rng)
							  {
								  std::for_each(rng.begin(), rng.end(), func);
							  });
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
			tbb::parallel_for(tbb::blocked_range(beg, end),
							  [=](tbb::blocked_range<Iter1> &rng)
							  {
								  const auto b = rng.begin();
								  const auto e = rng.end();
								  const auto offset = b - beg;
								  std::transform(b, e, dst + offset, func);
							  });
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
			tbb::parallel_for(tbb::blocked_range(beg, end),
							  [=](tbb::blocked_range<Iter1> &rng)
							  {
								  const auto b = rng.begin();
								  const auto e = rng.end();
								  const auto offset = b - beg;
								  std::copy(b, e, dst + offset);
							  });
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
			tbb::parallel_for(tbb::blocked_range(beg, beg + size),
							  [=](tbb::blocked_range<Iter1> &rng)
							  {
								  const auto b = rng.begin();
								  const auto e = rng.end();
								  const auto offset = b - beg;
								  std::copy(b, e, dst + offset);
							  });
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
			using T = typename std::iterator_traits<Iter2>::value_type;
			std::vector<std::optional<T>> masks(end - beg);
			const auto masksBeg = masks.begin();
			tbb::parallel_for(tbb::blocked_range(beg, end),
							  [=](tbb::blocked_range<Iter1> &rng)
							  {
								  const auto b = rng.begin();
								  const auto e = rng.end();
								  const auto offset = b - beg;
								  const auto size = e - b;
								  for (std::size_t i = 0; i < static_cast<std::size_t>(size); ++i)
								  {
									  if (func(*(b + i)))
									  {
										  T res = *(b + i);
										  *(masksBeg + offset + i) = std::move(res);
									  }
								  }
							  });
			std::for_each(masks.begin(), masks.end(),
						  [&](auto &v)
						  {
							  if (v.has_value())
							  {
								  *dst = std::move(*v);
								  ++dst;
							  }
						  });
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
			if (beg == end)
				return end;
			using Diff = typename std::iterator_traits<Iter>::difference_type;
			const auto n = static_cast<std::size_t>(end - beg);
			const auto idx = tbb::parallel_reduce(
				tbb::blocked_range<std::size_t>(0, n),
				std::size_t{0},
				[=](const tbb::blocked_range<std::size_t> &r, std::size_t best)
				{
					for (auto i = r.begin(); i != r.end(); ++i)
					{
						if (func(*(beg + static_cast<Diff>(best)), *(beg + static_cast<Diff>(i))))
							best = i;
					}
					return best;
				},
				[=](std::size_t a, std::size_t b)
				{
					return func(*(beg + static_cast<Diff>(a)), *(beg + static_cast<Diff>(b))) ? b : a;
				});
			return beg + static_cast<Diff>(idx);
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
			tbb::parallel_sort(beg, end);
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
			tbb::parallel_sort(beg, end, func);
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
			using Diff = typename std::iterator_traits<Iter>::difference_type;
			const auto n = static_cast<std::size_t>(end - beg);
			return tbb::parallel_reduce(
				tbb::blocked_range<std::size_t>(0, n), static_cast<T>(0),
				[=](const tbb::blocked_range<std::size_t> &rng, T acc)
				{
					return std::count_if(beg + static_cast<Diff>(rng.begin()),
										 beg + static_cast<Diff>(rng.end()),
										 func) +
						   acc;
				},
				std::plus<>{});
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
			const auto n = static_cast<std::size_t>(end - beg);
			return tbb::parallel_reduce(
				tbb::blocked_range<std::size_t>(0, n),
				T{},
				[=](const tbb::blocked_range<std::size_t> &r, T init)
				{
					return std::reduce(beg + static_cast<typename std::iterator_traits<Iter>::difference_type>(r.begin()),
									   beg + static_cast<typename std::iterator_traits<Iter>::difference_type>(r.end()),
									   init);
				},
				std::plus<T>{});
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
			tbb::parallel_for(tbb::blocked_range<std::size_t>(0, count),
							  [=](tbb::blocked_range<std::size_t> &rng)
							  {
								  for (auto i = rng.begin(); i != rng.end(); ++i)
								  {
									  using std::swap;
									  swap(*(beg + i), *(beg + (size - 1 - i)));
								  }
							  });
		}
	};
}
#endif // CU_PARALLEL_HAS_TBB
