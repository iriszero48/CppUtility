#pragma once

/**
 * @file Parallel_Std.hpp
 * @brief 基于线程池的并行后端（CU_PARALLEL_HAS_STD）。
 * @par 启用宏
 * - @c CU_PARALLEL_HAS_STD
 */

#include "IBackend.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <future>
#include <iterator>
#include <numeric>
#include <optional>
#include <thread>
#include <utility>
#include <vector>

#ifdef CU_PARALLEL_HAS_STD
namespace CuParallel
{
	struct Std : IBackend<Std>
	{
		struct Detail
		{
			static std::size_t ThreadCount(const std::size_t size)
			{
				const auto hw = std::max<std::size_t>(1, std::thread::hardware_concurrency());
				return std::min(hw, size);
			}

			template <typename Iter, typename Func>
			static void ForEach(Iter beg, Iter end, Func func)
			{
				const auto size = end - beg;
				if (size <= 0)
					return;
				const auto threadCount = ThreadCount(static_cast<std::size_t>(size));
				const auto chunkSize = size / threadCount;
				std::vector<std::future<void>> futures;
				futures.reserve(threadCount);
				for (std::size_t i = 0; i < threadCount; ++i)
				{
					futures.emplace_back(std::async(std::launch::async,
													[=]()
													{
														const auto sb = beg + i * chunkSize;
														const auto se = beg + ((i == threadCount - 1) ? size : (i + 1) * chunkSize);
														std::for_each(sb, se, func);
													}));
				}
				for (auto &future : futures)
					future.get();
			}

			template <typename Iter1, typename Iter2, typename Func>
			static void Map(Iter1 beg, Iter1 end, Iter2 dst, Func func)
			{
				const auto size = end - beg;
				if (size == 0)
					return;
				const auto threadCount = ThreadCount(static_cast<std::size_t>(size));
				const auto chunkSize = size / threadCount;
				std::vector<std::future<void>> futures{};
				for (std::size_t i = 0; i < threadCount; ++i)
				{
					futures.emplace_back(std::async(std::launch::async,
													[=]()
													{
														const auto sb = beg + i * chunkSize;
														const auto se = beg + ((i == threadCount - 1) ? size : (i + 1) * chunkSize);
														const auto offset = sb - beg;
														std::transform(sb, se, dst + offset, func);
													}));
				}
				for (auto &f : futures)
					f.get();
			}

			template <typename Iter1, typename Iter2>
			static void Copy(Iter1 beg, Iter1 end, Iter2 dst)
			{
				const auto size = end - beg;
				if (size <= 0)
					return;
				const auto threadCount = ThreadCount(static_cast<std::size_t>(size));
				const auto chunkSize = size / threadCount;
				std::vector<std::future<void>> futures;
				futures.reserve(threadCount);
				for (std::size_t i = 0; i < threadCount; ++i)
				{
					futures.emplace_back(std::async(std::launch::async,
													[=]()
													{
														const auto sb = beg + i * chunkSize;
														const auto se = beg + ((i == threadCount - 1) ? size : (i + 1) * chunkSize);
														const auto offset = sb - beg;
														std::copy(sb, se, dst + offset);
													}));
				}
				for (auto &f : futures)
					f.get();
			}

			template <typename Iter, typename Func>
			static void Sort(Iter beg, Iter end, Func func)
			{
				const auto size = end - beg;
				if (size <= 1)
					return;
				const auto threadCount = ThreadCount(static_cast<std::size_t>(size));
				const auto chunkSize = size / threadCount;
				std::vector<Iter> begVec{};
				for (std::size_t i = 0; i < threadCount; ++i)
					begVec.emplace_back(beg + i * chunkSize);
				begVec.emplace_back(end);
				std::vector<std::future<void>> futures{};
				for (std::size_t i = 0; i < threadCount; ++i)
				{
					futures.push_back(std::async(std::launch::async, [=]()
												 { std::sort(begVec[i], begVec[i + 1], func); }));
				}
				for (auto &f : futures)
					f.get();
				futures.clear();
				while (begVec.size() > 2)
				{
					for (std::size_t i = 0; i + 2 < begVec.size(); i += 2)
					{
						futures.emplace_back(std::async(std::launch::async,
														[=]()
														{
															std::inplace_merge(begVec[i], begVec[i + 1], begVec[i + 2], func);
														}));
					}
					for (auto &f : futures)
						f.get();
					std::vector<Iter> newBegVec{};
					for (std::size_t i = 0; i < begVec.size(); i += 2)
						newBegVec.emplace_back(begVec[i]);
					if ((begVec.size() & 1) == 0)
						newBegVec.emplace_back(end);
					begVec = newBegVec;
					futures.clear();
				}
			}
		};

		template <typename Iter, typename Func>
		static void ForEach(Iter beg, Iter end, Func func)
		{
			Detail::ForEach(beg, end, func);
		}

		template <typename Iter1, typename Iter2, typename Func>
		static void Map(Iter1 beg, Iter1 end, Iter2 dst, Func func)
		{
			Detail::Map(beg, end, dst, func);
		}

		template <typename Iter1, typename Iter2>
		static void Copy(Iter1 beg, Iter1 end, Iter2 dst)
		{
			Detail::Copy(beg, end, dst);
		}

		template <typename Iter1, typename Iter2>
		static void CopyN(Iter1 beg, const std::size_t size, Iter2 dst)
		{
			Detail::Copy(beg, beg + size, dst);
		}

		template <typename Iter1, typename Iter2, typename Func>
		static Iter2 CopyIf(Iter1 beg, Iter1 end, Iter2 dst, Func func)
		{
			using T = typename std::iterator_traits<Iter2>::value_type;
			std::vector<std::optional<T>> masks(end - beg);
			Detail::Map(beg, end, masks.begin(),
						[&](const auto &v) -> std::optional<T>
						{
							if (func(v))
							{
								T res = v;
								return std::move(res);
							}
							return std::nullopt;
						});
			std::for_each(masks.begin(), masks.end(),
						  [&](auto &v)
						  {
							  if (v.has_value())
							  {
								  *dst = std::move(*v);
								  ++dst;
							  }
						  });
			return dst;
		}

		template <typename Iter, typename Func>
		static Iter MaxElement(Iter beg, Iter end, Func func)
		{
			const auto size = end - beg;
			if (size <= 0)
				return end;
			const auto threadCount = Detail::ThreadCount(static_cast<std::size_t>(size));
			const auto chunkSize = size / threadCount;
			std::vector<std::future<Iter>> futures;
			futures.reserve(threadCount);
			for (std::size_t i = 0; i < threadCount; ++i)
			{
				futures.emplace_back(std::async(std::launch::async,
												[=]()
												{
													const auto sb = beg + i * chunkSize;
													const auto se = beg + ((i == threadCount - 1) ? size : (i + 1) * chunkSize);
													return std::max_element(sb, se, func);
												}));
			}
			std::vector<Iter> maxValues{};
			for (auto &f : futures)
				maxValues.emplace_back(f.get());
			return *std::max_element(maxValues.begin(), maxValues.end(),
									 [&](auto &l, auto &r)
									 { return func(*l, *r); });
		}

		template <typename Iter>
		static void Sort(Iter beg, Iter end)
		{
			Detail::Sort(beg, end, std::less<>{});
		}

		template <typename Iter, typename Func>
		static void Sort(Iter beg, Iter end, Func func)
		{
			Detail::Sort(beg, end, func);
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
			const auto threadCount = Detail::ThreadCount(static_cast<std::size_t>(size));
			const auto chunkSize = size / threadCount;
			std::vector<std::future<T>> futures;
			for (std::size_t i = 0; i < threadCount; ++i)
			{
				futures.emplace_back(std::async(std::launch::async,
												[=]()
												{
													const auto sb = beg + i * chunkSize;
													const auto se = beg + ((i == threadCount - 1) ? size : (i + 1) * chunkSize);
													return std::count_if(sb, se, func);
												}));
			}
			std::vector<T> countValues{};
			for (auto &f : futures)
				countValues.emplace_back(f.get());
			return std::accumulate(countValues.begin(), countValues.end(), static_cast<T>(0));
		}

		template <typename Iter>
		static typename std::iterator_traits<Iter>::value_type Reduce(Iter beg, Iter end)
		{
			using T = typename std::iterator_traits<Iter>::value_type;
			const auto size = end - beg;
			if (size <= 0)
				return T{};
			const auto threadCount = Detail::ThreadCount(static_cast<std::size_t>(size));
			const auto chunkSize = size / threadCount;
			std::vector<std::future<T>> futures;
			for (std::size_t i = 0; i < threadCount; ++i)
			{
				futures.emplace_back(std::async(std::launch::async,
												[=]()
												{
													const auto sb = beg + i * chunkSize;
													const auto se = beg + ((i == threadCount - 1) ? size : (i + 1) * chunkSize);
													return std::reduce(sb, se);
												}));
			}
			std::vector<T> resValues{};
			for (auto &f : futures)
				resValues.emplace_back(f.get());
			return std::reduce(resValues.begin(), resValues.end());
		}

		template <typename Iter>
		static void Reverse(Iter beg, Iter end)
		{
			const auto size = end - beg;
			if (size <= 1)
				return;
			const auto count = static_cast<std::size_t>(size) / 2;
			const auto threadCount = Detail::ThreadCount(count);
			const auto chunkSize = count / threadCount;
			std::vector<std::future<void>> futures{};
			for (std::size_t i = 0; i < threadCount; ++i)
			{
				futures.emplace_back(std::async(std::launch::async,
												[=]()
												{
													const auto sb = i * chunkSize;
													const auto se = ((i == threadCount - 1) ? count : (i + 1) * chunkSize);
													for (std::size_t j = sb; j < se; ++j)
													{
														using std::swap;
														swap(*(beg + j), *(beg + (size - 1 - j)));
													}
												}));
			}
			for (auto &f : futures)
				f.get();
		}
	};
}
#endif // CU_PARALLEL_HAS_STD
