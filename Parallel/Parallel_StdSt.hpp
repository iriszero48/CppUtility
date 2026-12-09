#pragma once

/**
 * @file Parallel_StdSt.hpp
 * @brief 单线程串行后端（CU_PARALLEL_HAS_STD_ST）。
 * @par 启用宏
 * - @c CU_PARALLEL_HAS_STD_ST
 */

#include "IBackend.hpp"

#include <algorithm>
#include <iterator>
#include <numeric>

#ifdef CU_PARALLEL_HAS_STD_ST
namespace CuParallel
{
	struct StdSt : IBackend<StdSt>
	{
		template <typename Iter, typename Func>
		static void ForEach(Iter beg, Iter end, Func func)
		{
			std::for_each(beg, end, func);
		}

		template <typename Iter1, typename Iter2, typename Func>
		static void Map(Iter1 beg, Iter1 end, Iter2 dst, Func func)
		{
			std::transform(beg, end, dst, func);
		}

		template <typename Iter1, typename Iter2>
		static void Copy(Iter1 beg, Iter1 end, Iter2 dst)
		{
			std::copy(beg, end, dst);
		}

		template <typename Iter1, typename Iter2>
		static void CopyN(Iter1 beg, const std::size_t size, Iter2 dst)
		{
			std::copy_n(beg, size, dst);
		}

		template <typename Iter1, typename Iter2, typename Func>
		static Iter2 CopyIf(Iter1 beg, Iter1 end, Iter2 dst, Func func)
		{
			return std::copy_if(beg, end, dst, func);
		}

		template <typename Iter, typename Func>
		static Iter MaxElement(Iter beg, Iter end, Func func)
		{
			return std::max_element(beg, end, func);
		}

		template <typename Iter>
		static void Sort(Iter beg, Iter end)
		{
			std::sort(beg, end);
		}

		template <typename Iter, typename Func>
		static void Sort(Iter beg, Iter end, Func func)
		{
			std::sort(beg, end, func);
		}

		template <typename Iter, typename Func>
		static Iter Unique(Iter beg, Iter end, Func func)
		{
			return std::unique(beg, end, func);
		}

		template <typename Iter>
		static Iter Unique(Iter beg, Iter end)
		{
			return std::unique(beg, end);
		}

		template <typename Iter, typename Func>
		static typename std::iterator_traits<Iter>::difference_type CountIf(Iter beg, Iter end, Func func)
		{
			return std::count_if(beg, end, func);
		}

		template <typename Iter>
		static typename std::iterator_traits<Iter>::value_type Reduce(Iter beg, Iter end)
		{
			return std::reduce(beg, end);
		}

		template <typename Iter>
		static void Reverse(Iter beg, Iter end)
		{
			std::reverse(beg, end);
		}
	};
}
#endif // CU_PARALLEL_HAS_STD_ST
