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
	/** @brief 并行后端：Std 实现。 */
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

		/**
		 * @brief 对 @p [beg,end) 内每个元素调用 @p func 。
		 * @tparam Iter 输入迭代器
		 * @tparam Func 可调用对象
		 * @param[in] beg 区间起始
		 * @param[in] end 区间末尾（不含）
		 * @param[in] func 元素处理函数 
		 */
		template <typename Iter, typename Func>
		static void ForEach(Iter beg, Iter end, Func func)
		{
			Detail::ForEach(beg, end, func);
		}

		/**
		 * @brief 将 @p [beg,end) 映射写入从 @p dst 起的输出序列。
		 * @tparam Iter1 输入迭代器
		 * @tparam Iter2 输出迭代器
		 * @tparam Func 映射函数
		 * @param[in] beg 源区间起始
		 * @param[in] end 源区间末尾
		 * @param[out] dst 输出起始
		 * @param[in] func 映射函数 
		 */
		template <typename Iter1, typename Iter2, typename Func>
		static void Map(Iter1 beg, Iter1 end, Iter2 dst, Func func)
		{
			Detail::Map(beg, end, dst, func);
		}

		/**
		 * @brief 并行拷贝 @p [beg,end) 到 @p dst 。
		 * @tparam Iter1 输入迭代器
		 * @tparam Iter2 输出迭代器
		 * @param[in] beg 源起始
		 * @param[in] end 源末尾
		 * @param[out] dst 目标写入位置 
		 */
		template <typename Iter1, typename Iter2>
		static void Copy(Iter1 beg, Iter1 end, Iter2 dst)
		{
			Detail::Copy(beg, end, dst);
		}

		/**
		 * @brief 拷贝前 @p size 个元素到 @p dst 。
		 * @tparam Iter1 输入迭代器
		 * @tparam Iter2 输出迭代器
		 * @param[in] beg 源起始
		 * @param[in] size 元素个数
		 * @param[out] dst 目标写入位置 
		 */
		template <typename Iter1, typename Iter2>
		static void CopyN(Iter1 beg, const std::size_t size, Iter2 dst)
		{
			Detail::Copy(beg, beg + size, dst);
		}

		/**
		 * @brief 条件拷贝；返回输出序列中最后一个写入元素之后的位置。
		 * @tparam Iter1 输入迭代器
		 * @tparam Iter2 输出迭代器
		 * @tparam Func 谓词
		 * @param[in] beg 源起始
		 * @param[in] end 源末尾
		 * @param[out] dst 输出起始
		 * @param[in] func 复制条件
		 * @return 输出区间尾后迭代器 
		 */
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

		/**
		 * @brief 查找使 @p func 最大的元素。
		 * @tparam Iter 输入迭代器
		 * @tparam Func 投影或比较函数
		 * @param[in] beg 区间起始
		 * @param[in] end 区间末尾
		 * @param[in] func 比较函数
		 * @return 最大元素迭代器 
		 */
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

		/**
		 * @brief 并行排序（默认升序）。
		 * @tparam Iter 随机访问迭代器
		 * @param[in] beg 区间起始
		 * @param[in] end 区间末尾 
		 */
		template <typename Iter>
		static void Sort(Iter beg, Iter end)
		{
			Detail::Sort(beg, end, std::less<>{});
		}

		/**
		 * @brief 并行排序（自定义 @p func ）。
		 * @tparam Iter 随机访问迭代器
		 * @tparam Func 严格弱序比较
		 * @param[in] beg 区间起始
		 * @param[in] end 区间末尾
		 * @param[in] func 比较函数 
		 */
		template <typename Iter, typename Func>
		static void Sort(Iter beg, Iter end, Func func)
		{
			Detail::Sort(beg, end, func);
		}

		/**
		 * @brief 并行去重（由 @p func 定义相等）。
		 * @tparam Iter 前向迭代器
		 * @tparam Func 等价谓词
		 * @param[in] beg 区间起始
		 * @param[in] end 区间末尾
		 * @param[in] func 相邻等价判断
		 * @return 去重后逻辑末尾 
		 */
		template <typename Iter, typename Func>
		static Iter Unique(Iter beg, Iter end, Func func)
		{
			return std::unique(beg, end, func);
		}

		/**
		 * @brief 并行去重（相邻 @c operator== ）。
		 * @tparam Iter 前向迭代器
		 * @param[in] beg 区间起始
		 * @param[in] end 区间末尾
		 * @return 去重后逻辑末尾 
		 */
		template <typename Iter>
		static Iter Unique(Iter beg, Iter end)
		{
			return std::unique(beg, end);
		}

		/**
		 * @brief 统计满足 @p func 的元素个数。
		 * @tparam Iter 输入迭代器
		 * @tparam Func 谓词
		 * @param[in] beg 区间起始
		 * @param[in] end 区间末尾
		 * @param[in] func 计数条件
		 * @return 满足条件的个数 
		 */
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

		/**
		 * @brief 对元素类型求和。
		 * @tparam Iter 输入迭代器
		 * @param[in] beg 区间起始
		 * @param[in] end 区间末尾
		 * @return 累加结果 
		 */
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

		/**
		 * @brief 反转区间内元素顺序。
		 * @tparam Iter 双向迭代器
		 * @param[in] beg 区间起始
		 * @param[in] end 区间末尾 
		 */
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
