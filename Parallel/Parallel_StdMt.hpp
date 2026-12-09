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

	struct StdMt : IBackend<StdMt>
	{
		template <typename Iter, typename Func>
		static void ForEach(Iter beg, Iter end, Func func)
		{
			std::for_each(std::execution::par_unseq, beg, end, func);
		}

		template <typename Iter1, typename Iter2, typename Func>
		static void Map(Iter1 beg, Iter1 end, Iter2 dst, Func func)
		{
			std::transform(std::execution::par_unseq, beg, end, dst, func);
		}

		template <typename Iter1, typename Iter2>
		static void Copy(Iter1 beg, Iter1 end, Iter2 dst)
		{
			std::copy(std::execution::par_unseq, beg, end, dst);
		}

		template <typename Iter1, typename Iter2>
		static void CopyN(Iter1 beg, const std::size_t size, Iter2 dst)
		{
			std::copy_n(std::execution::par_unseq, beg, size, dst);
		}

		template <typename Iter1, typename Iter2, typename Func>
		static Iter2 CopyIf(Iter1 beg, Iter1 end, Iter2 dst, Func func)
		{
			return std::copy_if(std::execution::par_unseq, beg, end, dst, func);
		}

		template <typename Iter, typename Func>
		static Iter MaxElement(Iter beg, Iter end, Func func)
		{
			return std::max_element(std::execution::par_unseq, beg, end, func);
		}

		template <typename Iter>
		static void Sort(Iter beg, Iter end)
		{
			std::sort(std::execution::par_unseq, beg, end);
		}

		template <typename Iter, typename Func>
		static void Sort(Iter beg, Iter end, Func func)
		{
			std::sort(std::execution::par_unseq, beg, end, func);
		}

		template <typename Iter, typename Func>
		static Iter Unique(Iter, Iter, Func)
		{
			static_assert(Detail::AlwaysFalse<Iter>, "CuParallel::StdMt does not support Unique");
			return {};
		}

		template <typename Iter>
		static Iter Unique(Iter, Iter)
		{
			static_assert(Detail::AlwaysFalse<Iter>, "CuParallel::StdMt does not support Unique");
			return {};
		}

		template <typename Iter, typename Func>
		static typename std::iterator_traits<Iter>::difference_type CountIf(Iter beg, Iter end, Func func)
		{
			return std::count_if(std::execution::par_unseq, beg, end, func);
		}

		template <typename Iter>
		static typename std::iterator_traits<Iter>::value_type Reduce(Iter beg, Iter end)
		{
			return std::reduce(std::execution::par_unseq, beg, end);
		}

		template <typename Iter>
		static void Reverse(Iter, Iter)
		{
			static_assert(Detail::AlwaysFalse<Iter>, "CuParallel::StdMt does not support Reverse");
		}
	};
}
#endif // CU_PARALLEL_HAS_STD_MT
