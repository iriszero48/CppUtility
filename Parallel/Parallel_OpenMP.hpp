#pragma once

/**
 * @file Parallel_OpenMP.hpp
 * @brief OpenMP 并行后端（CU_PARALLEL_HAS_OPENMP）。
 * @par 启用宏
 * - @c CU_PARALLEL_HAS_OPENMP
 */

#include "IBackend.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <iterator>
#include <utility>
#include <vector>

#ifdef CU_PARALLEL_HAS_OPENMP
#include <omp.h>

namespace CuParallel
{
	struct OpenMP : IBackend<OpenMP>
	{
		template <typename Iter, typename Func>
		static void ForEach(Iter beg, Iter end, Func func)
		{
			const auto size = end - beg;
			if (size <= 0)
				return;
#pragma omp parallel for
			for (long long i = 0; i < size; ++i)
			{
				func(*(beg + i));
			}
		}

		template <typename Iter1, typename Iter2, typename Func>
		static void Map(Iter1 beg, Iter1 end, Iter2 dst, Func func)
		{
			const auto size = end - beg;
			if (size <= 0)
				return;
#pragma omp parallel for
			for (long long i = 0; i < size; ++i)
			{
				*(dst + i) = func(*(beg + i));
			}
		}

		template <typename Iter1, typename Iter2>
		static void Copy(Iter1 beg, Iter1 end, Iter2 dst)
		{
			using T = typename std::iterator_traits<Iter2>::value_type;
			const auto size = end - beg;
			if (size <= 0)
				return;
#pragma omp parallel for
			for (long long i = 0; i < size; ++i)
			{
				T val = *(beg + i);
				*(dst + i) = std::move(val);
			}
		}

		template <typename Iter1, typename Iter2>
		static void CopyN(Iter1 beg, const std::size_t size, Iter2 dst)
		{
			using T = typename std::iterator_traits<Iter2>::value_type;
			if (size == 0)
				return;
#pragma omp parallel for
			for (long long i = 0; i < static_cast<long long>(size); ++i)
			{
				T val = *(beg + i);
				*(dst + i) = std::move(val);
			}
		}

		template <typename Iter1, typename Iter2, typename Func>
		static Iter2 CopyIf(Iter1 beg, Iter1 end, Iter2 dst, Func func)
		{
			const auto size = static_cast<std::size_t>(end - beg);
			if (size == 0)
				return dst;
			std::vector<char> keep(size);
#pragma omp parallel for
			for (long long i = 0; i < static_cast<long long>(size); ++i)
			{
				keep[i] = func(*(beg + i)) ? 1 : 0;
			}
			for (std::size_t i = 0; i < size; ++i)
			{
				if (keep[i])
				{
					*dst = *(beg + i);
					++dst;
				}
			}
			return dst;
		}

		template <typename Iter, typename Func>
		static Iter MaxElement(Iter beg, Iter end, Func func)
		{
			const auto size = end - beg;
			if (size <= 0)
				return end;
			const auto thxNum = omp_get_max_threads();
			auto maxValues = std::vector<Iter>(thxNum, beg);
#pragma omp parallel shared(maxValues)
			{
				const auto id = omp_get_thread_num();
#pragma omp for
				for (long long i = 0; i < size; ++i)
				{
					if (auto &maxVal = maxValues[id]; !func(*(beg + i), *maxVal))
						maxVal = beg + i;
				}
			}
			return *std::max_element(maxValues.begin(), maxValues.end(),
									 [&](auto &l, auto &r)
									 { return func(*l, *r); });
		}

		template <typename Iter, typename Func>
		static void Sort(Iter beg, Iter end, Func func)
		{
			const auto size = end - beg;
			if (size <= 1)
				return;
			const auto thxNum = static_cast<std::size_t>(std::max(1, omp_get_max_threads()));
			const auto threadCount = std::min(thxNum, static_cast<std::size_t>(size));
			const auto chunkSize = size / static_cast<decltype(size)>(threadCount);
			std::vector<Iter> begVec{};
			for (std::size_t i = 0; i < threadCount; ++i)
				begVec.emplace_back(beg + i * chunkSize);
			begVec.emplace_back(end);
#pragma omp parallel for shared(begVec)
			for (long long i = 0; i < static_cast<long long>(threadCount); ++i)
			{
				std::sort(begVec[i], begVec[i + 1], func);
			}
			while (begVec.size() > 2)
			{
#pragma omp parallel for
				for (long long i = 0; i < static_cast<long long>(begVec.size()) - 2; i += 2)
				{
					std::inplace_merge(begVec[i], begVec[i + 1], begVec[i + 2], func);
				}
				std::vector<Iter> newBegVec{};
				for (std::size_t i = 0; i < begVec.size(); i += 2)
					newBegVec.emplace_back(begVec[i]);
				if ((begVec.size() & 1) == 0)
					newBegVec.emplace_back(end);
				begVec = newBegVec;
			}
		}

		template <typename Iter>
		static void Sort(Iter beg, Iter end)
		{
			Sort(beg, end, std::less<>{});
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
			using T = typename std::iterator_traits<Iter>::difference_type;
			const auto size = end - beg;
			if (size <= 0)
				return T(0);
			T count = 0;
#pragma omp parallel for reduction(+ : count)
			for (long long i = 0; i < size; ++i)
			{
				count += func(*(beg + i)) ? 1 : 0;
			}
			return count;
		}

		template <typename Iter>
		static typename std::iterator_traits<Iter>::value_type Reduce(Iter beg, Iter end)
		{
			using T = typename std::iterator_traits<Iter>::value_type;
			const auto size = end - beg;
			if (size <= 0)
				return T{};
			T res = T{};
#pragma omp parallel for reduction(+ : res)
			for (long long i = 0; i < size; ++i)
			{
				res += *(beg + i);
			}
			return res;
		}

		template <typename Iter>
		static void Reverse(Iter beg, Iter end)
		{
			const auto size = end - beg;
			if (size <= 1)
				return;
			const auto count = static_cast<std::size_t>(size) / 2;
#pragma omp parallel for
			for (long long i = 0; i < static_cast<long long>(count); ++i)
			{
				using std::swap;
				swap(*(beg + i), *(beg + (size - 1 - i)));
			}
		}
	};
}
#endif // CU_PARALLEL_HAS_OPENMP
