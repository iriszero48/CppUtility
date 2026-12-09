#pragma once

/**
 * @file Parallel_OneDpl.hpp
 * @brief oneDPL 并行后端（CU_PARALLEL_HAS_ONEDPL），宿主策略默认走 oneTBB。
 * @par 启用宏
 * - @c CU_PARALLEL_HAS_ONEDPL
 */

#include "IBackend.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <numeric>
#include <utility>

#ifdef CU_PARALLEL_HAS_ONEDPL
#include <oneapi/dpl/algorithm>
#include <oneapi/dpl/execution>
#include <oneapi/dpl/numeric>

namespace CuParallel
{
	struct OneDpl : IBackend<OneDpl>
	{
		static constexpr auto Policy = oneapi::dpl::execution::par_unseq;

		template <typename Iter, typename Func>
		static void ForEach(Iter beg, Iter end, Func func)
		{
			std::for_each(Policy, beg, end, func);
		}

		template <typename Iter1, typename Iter2, typename Func>
		static void Map(Iter1 beg, Iter1 end, Iter2 dst, Func func)
		{
			std::transform(Policy, beg, end, dst, func);
		}

		template <typename Iter1, typename Iter2>
		static void Copy(Iter1 beg, Iter1 end, Iter2 dst)
		{
			std::copy(Policy, beg, end, dst);
		}

		template <typename Iter1, typename Iter2>
		static void CopyN(Iter1 beg, const std::size_t size, Iter2 dst)
		{
			std::copy_n(Policy, beg, size, dst);
		}

		template <typename Iter1, typename Iter2, typename Func>
		static Iter2 CopyIf(Iter1 beg, Iter1 end, Iter2 dst, Func func)
		{
			return std::copy_if(Policy, beg, end, dst, func);
		}

		template <typename Iter, typename Func>
		static Iter MaxElement(Iter beg, Iter end, Func func)
		{
			return std::max_element(Policy, beg, end, func);
		}

		template <typename Iter>
		static void Sort(Iter beg, Iter end)
		{
			std::sort(Policy, beg, end);
		}

		template <typename Iter, typename Func>
		static void Sort(Iter beg, Iter end, Func func)
		{
			std::sort(Policy, beg, end, func);
		}

		template <typename Iter, typename Func>
		static Iter Unique(Iter beg, Iter end, Func func)
		{
			// C++17 Parallel STL 无 parallel unique；与 Tbb 一样回退串行。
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
			return std::count_if(Policy, beg, end, func);
		}

		template <typename Iter>
		static typename std::iterator_traits<Iter>::value_type Reduce(Iter beg, Iter end)
		{
			return std::reduce(Policy, beg, end);
		}

		template <typename Iter>
		static void Reverse(Iter beg, Iter end)
		{
			std::reverse(beg, end);
		}
	};
}
#endif // CU_PARALLEL_HAS_ONEDPL
