#pragma once

/**
 * @file Parallel_StdMt.hpp
 * @brief std::execution 并行后端（CU_PARALLEL_HAS_STD_MT）。
 * @par 启用宏
 * - @c CU_PARALLEL_HAS_STD_MT
 */

#include "IBackend.hpp"

#include <algorithm>
#include <execution>
#include <iterator>
#include <numeric>
#include <type_traits>

#ifdef CU_PARALLEL_HAS_STD_MT
namespace CuParallel
{
	namespace Detail
	{
		template <typename>
		inline constexpr bool AlwaysFalse = false;
	}

	/** @brief 并行后端：StdMt 实现。 */
	struct StdMt : IBackend<StdMt>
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
			std::for_each(std::execution::par_unseq, beg, end, func);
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
			std::transform(std::execution::par_unseq, beg, end, dst, func);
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
			std::copy(std::execution::par_unseq, beg, end, dst);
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
			std::copy_n(std::execution::par_unseq, beg, size, dst);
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
			return std::copy_if(std::execution::par_unseq, beg, end, dst, func);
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
			return std::max_element(std::execution::par_unseq, beg, end, func);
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
			std::sort(std::execution::par_unseq, beg, end);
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
			std::sort(std::execution::par_unseq, beg, end, func);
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
			static_assert(Detail::AlwaysFalse<Iter>, "CuParallel::StdMt does not support Unique");
			return {};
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
			static_assert(Detail::AlwaysFalse<Iter>, "CuParallel::StdMt does not support Unique");
			return {};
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
			return std::count_if(std::execution::par_unseq, beg, end, func);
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
			return std::reduce(std::execution::par_unseq, beg, end);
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
			static_assert(Detail::AlwaysFalse<Iter>, "CuParallel::StdMt does not support Reverse");
		}
	};
}
#endif // CU_PARALLEL_HAS_STD_MT
