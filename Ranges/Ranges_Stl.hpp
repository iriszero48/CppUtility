#pragma once

/**
 * @file Ranges_Stl.hpp
 * @brief 经典 STL 算法后端（CU_RANGES_HAS_STL）。
 * @par 启用宏
 * - @c CU_RANGES_HAS_STL
 */

#include "IBackend.hpp"

#include <algorithm>
#include <utility>

#ifdef CU_RANGES_HAS_STL
namespace CuRanges
{
	struct Stl : IBackend<Stl>
	{
		template <typename Cont>
		static void StableSort(Cont &cont)
		{
			std::stable_sort(cont.begin(), cont.end());
		}

		template <typename Cont, typename F>
		static void Generate(Cont &cont, F &&func)
		{
			std::generate(cont.begin(), cont.end(), std::forward<F>(func));
		}

		template <typename Cont, typename F>
		static decltype(auto) FindIf(const Cont &cont, F &&func)
		{
			return std::find_if(cont.begin(), cont.end(), std::forward<F>(func));
		}
	};
}
#endif
