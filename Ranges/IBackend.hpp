#pragma once

/**
 * @file IBackend.hpp
 * @brief Ranges 后端 CRTP 接口（StableSort/Generate/FindIf 等）。
 */

#include <utility>

namespace CuRanges
{
	/** @brief Ranges 后端接口。 */
	template <typename T>
	class IBackend
	{
	public:
		template <typename Cont>
		static void StableSort(Cont &cont)
		{
			T::StableSort(cont);
		}

		template <typename Cont, typename F>
		static void Generate(Cont &cont, F &&func)
		{
			T::Generate(cont, std::forward<F>(func));
		}

		template <typename Cont, typename F>
		static decltype(auto) FindIf(const Cont &cont, F &&func)
		{
			return T::FindIf(cont, std::forward<F>(func));
		}
	};
}
