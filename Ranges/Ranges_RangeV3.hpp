#pragma once

/**
 * @file Ranges_RangeV3.hpp
 * @brief range-v3 后端（CU_RANGES_HAS_RANGE_V3）。
 * @par 启用宏
 * - @c CU_RANGES_HAS_RANGE_V3
 */

#include "IBackend.hpp"

#include <utility>

#ifdef CU_RANGES_HAS_RANGE_V3
#include <range/v3/algorithm/find_if.hpp>
#include <range/v3/algorithm/generate.hpp>
#include <range/v3/algorithm/stable_sort.hpp>

namespace CuRanges
{
	struct RangeV3 : IBackend<RangeV3>
	{
		template <typename Cont>
		static void StableSort(Cont &cont)
		{
			ranges::stable_sort(cont);
		}

		template <typename Cont, typename F>
		static void Generate(Cont &cont, F &&func)
		{
			ranges::generate(cont, std::forward<F>(func));
		}

		template <typename Cont, typename F>
		static decltype(auto) FindIf(const Cont &cont, F &&func)
		{
			return ranges::find_if(cont, std::forward<F>(func));
		}
	};
}
#endif
