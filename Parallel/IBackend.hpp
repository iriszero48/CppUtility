#pragma once

/**
 * @file IBackend.hpp
 * @brief 并行后端 CRTP 接口（ForEach/Map/Copy/…）。
 */

#include <cstddef>
#include <iterator>

/**
 * @namespace CuParallel
 * @brief 并行算法后端接口（CRTP）。
 */
namespace CuParallel
{
	/** @brief 并行后端接口；各具体后端提供静态实现。 */
	template <typename T>
	class IBackend
	{
	public:
		/**
		 * @brief 后端 @c ForEach 转发。
		 * @param[in] beg 区间起点
		 * @param[in] end 区间终点
		 * @param[in] func 对每个元素调用的函数
		 */
		template <typename Iter, typename Func>
		static void ForEach(Iter beg, Iter end, Func func)
		{
			T::ForEach(beg, end, func);
		}

		/**
		 * @brief 后端 @c Map 转发。
		 * @param[in] beg 源区间起点
		 * @param[in] end 源区间终点
		 * @param[out] dst 输出起点
		 * @param[in] func 映射函数
		 */
		template <typename Iter1, typename Iter2, typename Func>
		static void Map(Iter1 beg, Iter1 end, Iter2 dst, Func func)
		{
			T::Map(beg, end, dst, func);
		}

		/**
		 * @brief 后端 @c Copy 转发。
		 * @param[in] beg 源区间起点
		 * @param[in] end 源区间终点
		 * @param[out] dst 输出起点
		 */
		template <typename Iter1, typename Iter2>
		static void Copy(Iter1 beg, Iter1 end, Iter2 dst)
		{
			T::Copy(beg, end, dst);
		}

		/**
		 * @brief 后端 @c CopyN 转发。
		 * @param[in] beg 源起点
		 * @param[in] size 元素个数
		 * @param[out] dst 输出起点
		 */
		template <typename Iter1, typename Iter2>
		static void CopyN(Iter1 beg, const std::size_t size, Iter2 dst)
		{
			T::CopyN(beg, size, dst);
		}

		/**
		 * @brief 后端 @c CopyIf 转发。
		 * @tparam Iter1 输入迭代器
		 * @tparam Iter2 输出迭代器
		 * @tparam Func 谓词
		 * @param[in] beg 源区间起始
		 * @param[in] end 源区间末尾
		 * @param[out] dst 输出起始
		 * @param[in] func 复制条件
		 * @return 最后一个被写入元素之后的迭代器
		 */
		template <typename Iter1, typename Iter2, typename Func>
		static Iter2 CopyIf(Iter1 beg, Iter1 end, Iter2 dst, Func func)
		{
			return T::CopyIf(beg, end, dst, func);
		}

		/**
		 * @brief 后端 @c MaxElement 转发。
		 * @tparam Iter 输入迭代器
		 * @tparam Func 投影或比较函数
		 * @param[in] beg 区间起始
		 * @param[in] end 区间末尾
		 * @param[in] func 比较所用函数
		 * @return 最大元素位置
		 */
		template <typename Iter, typename Func>
		static Iter MaxElement(Iter beg, Iter end, Func func)
		{
			return T::MaxElement(beg, end, func);
		}

		/**
		 * @brief 后端默认比较 @c Sort 转发。
		 * @tparam Iter 随机访问迭代器
		 * @param[in] beg 区间起始
		 * @param[in] end 区间末尾
		 */
		template <typename Iter>
		static void Sort(Iter beg, Iter end)
		{
			T::Sort(beg, end);
		}

		/**
		 * @brief 后端自定义比较 @c Sort 转发。
		 * @tparam Iter 随机访问迭代器
		 * @tparam Func 严格弱序比较
		 * @param[in] beg 区间起始
		 * @param[in] end 区间末尾
		 * @param[in] func 比较函数
		 */
		template <typename Iter, typename Func>
		static void Sort(Iter beg, Iter end, Func func)
		{
			T::Sort(beg, end, func);
		}

		/**
		 * @brief 后端 @c Unique 转发（自定义相等）。
		 * @tparam Iter 前向迭代器
		 * @tparam Func 等价谓词
		 * @param[in] beg 区间起始
		 * @param[in] end 区间末尾
		 * @param[in] func 相邻元素是否等价
		 * @return 去重后逻辑末尾
		 */
		template <typename Iter, typename Func>
		static Iter Unique(Iter beg, Iter end, Func func)
		{
			return T::Unique(beg, end, func);
		}

		/**
		 * @brief 后端 @c Unique 转发（默认可比）。
		 * @tparam Iter 前向迭代器
		 * @param[in] beg 区间起始
		 * @param[in] end 区间末尾
		 * @return 去重后逻辑末尾
		 */
		template <typename Iter>
		static Iter Unique(Iter beg, Iter end)
		{
			return T::Unique(beg, end);
		}

		/**
		 * @brief 后端 @c CountIf 转发。
		 * @tparam Iter 输入迭代器
		 * @tparam Func 谓词
		 * @param[in] beg 区间起始
		 * @param[in] end 区间末尾
		 * @param[in] func 计数条件
		 * @return 满足谓词的元素个数
		 */
		template <typename Iter, typename Func>
		static typename std::iterator_traits<Iter>::difference_type CountIf(Iter beg, Iter end, Func func)
		{
			return T::CountIf(beg, end, func);
		}

		/**
		 * @brief 后端 @c Reduce 转发。
		 * @tparam Iter 输入迭代器（@c value_type 可相加）
		 * @param[in] beg 区间起始
		 * @param[in] end 区间末尾
		 * @return 元素总和
		 */
		template <typename Iter>
		static typename std::iterator_traits<Iter>::value_type Reduce(Iter beg, Iter end)
		{
			return T::Reduce(beg, end);
		}

		/**
		 * @brief 后端 @c Reverse 转发。
		 * @tparam Iter 可双向迭代器
		 * @param[in] beg 区间起始
		 * @param[in] end 区间末尾
		 */
		template <typename Iter>
		static void Reverse(Iter beg, Iter end)
		{
			T::Reverse(beg, end);
		}
	};
}

