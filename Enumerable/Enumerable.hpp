#pragma once

/**
 * @file Enumerable.hpp
 * @brief 整数区间迭代器 @c Enumerable::Range 。
 */

#include <cstdint>

/**
 * @namespace Enumerable
 * @brief 基于随机访问迭代器的整数区间。
 */
namespace Enumerable
{
	template <typename T>
	/** @brief 半开区间 @c [beg, end) 的整数范围，支持范围 for 。 */
	
	class Range
	{
		T begVal = 0;
		T endVal;

	public:
		/** @brief 随机访问常量迭代器。 */
		class iterator
		{
			T val;

		public:
			/** @brief 随机访问迭代器类别。 */
			using iterator_category = std::random_access_iterator_tag;
			/** @brief 迭代器值类型。 */
			using value_type = T;
			/** @brief 迭代器差值类型。 */
			using difference_type = std::int64_t;
			/** @brief 元素指针类型。 */
			using pointer = const T *;
			/** @brief 元素引用类型。 */
			using reference = const T &;

			/** @brief 默认构造（值为 0）。 */
			iterator() : val(0) {}
			/**
			 * @brief 指向给定值的迭代器。
			 * @param[in] val 当前整数。
			 */
			iterator(T val) : val(val) {}

			/** @brief 前缀自增。 @return 自增后的引用。 */
			iterator &operator++()
			{
				++val;
				return *this;
			}
			/** @brief 后缀自增。 @return 自增前的副本。 */
			iterator operator++(int)
			{
				iterator retVal = *this;
				++(*this);
				return retVal;
			}

			/** @brief 相等比较。 @param[in] other 另一侧。 @return 当前值是否相同。 */
			bool operator==(iterator other) const { return val == other.val; }
			/** @brief 不等比较。 @param[in] other 另一侧。 @return 是否不等。 */
			bool operator!=(iterator other) const { return !(*this == other); }
			/** @brief 小于比较。 @param[in] other 另一侧。 @return 序比较结果。 */
			bool operator<(iterator other) const { return val < other.val; }

			/** @brief 解引用。 @return 当前整数值引用。 */
			reference operator*() const { return val; }
			/** @brief 两迭代器值相加。 @param[in] other 另一迭代器。 @return 值之和。 */
			value_type operator+(iterator other) const { return val + other.val; }
			/** @brief 两迭代器值之差。 @param[in] other 另一迭代器。 @return 间距。 */
			difference_type operator-(iterator other) const { return val - other.val; }
		};

		/**
		 * @brief 构造 @c [0, count) 区间。
		 * @param[in] count 元素个数（上界）。
		 */
		Range(T count) : endVal(count) {}
		/**
		 * @brief 构造 @c [start, start+count) 区间。
		 * @param[in] start 起始值。
		 * @param[in] count 长度。
		 */
		Range(T start, T count) : begVal(start), endVal(start + count) {}

		/** @brief 起始迭代器。 @return 指向 @c begVal 的迭代器。 */
		iterator begin() { return iterator(begVal); }
		/** @brief 末尾迭代器。 @return 指向 @c endVal 的迭代器。 */
		iterator end() { return iterator(endVal); }
	};
}
