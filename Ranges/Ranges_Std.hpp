#pragma once

/**
 * @file Ranges_Std.hpp
 * @brief std::ranges 后端（CU_RANGES_HAS_STD）。
 * @par 启用宏
 * - @c CU_RANGES_HAS_STD
 */

#include "IBackend.hpp"

#include <ranges>
#include <utility>

#ifdef CU_RANGES_HAS_STD
namespace CuRanges
{
	struct Std : IBackend<Std>
	{
		template <typename Cont>
		static void StableSort(Cont &cont)
		{
			std::ranges::stable_sort(cont);
		}

		template <typename Cont, typename F>
		static void Generate(Cont &cont, F &&func)
		{
			std::ranges::generate(cont, std::forward<F>(func));
		}

		template <typename Cont, typename F>
		static decltype(auto) FindIf(const Cont &cont, F &&func)
		{
			return std::ranges::find_if(cont, std::forward<F>(func));
		}
	};
}
#endif
