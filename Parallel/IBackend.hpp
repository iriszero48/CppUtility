#pragma once

/**
 * @file IBackend.hpp
 * @brief 并行后端 CRTP 接口（ForEach/Map/Copy/…）。
 */

#include <cstddef>
#include <iterator>

namespace CuParallel
{
	/** @brief 并行后端接口；各具体后端提供静态实现。 */
	template <typename T>
	class IBackend
	{
	public:
		template <typename Iter, typename Func>
		static void ForEach(Iter beg, Iter end, Func func)
		{
			T::ForEach(beg, end, func);
		}

		template <typename Iter1, typename Iter2, typename Func>
		static void Map(Iter1 beg, Iter1 end, Iter2 dst, Func func)
		{
			T::Map(beg, end, dst, func);
		}

		template <typename Iter1, typename Iter2>
		static void Copy(Iter1 beg, Iter1 end, Iter2 dst)
		{
			T::Copy(beg, end, dst);
		}

		template <typename Iter1, typename Iter2>
		static void CopyN(Iter1 beg, const std::size_t size, Iter2 dst)
		{
			T::CopyN(beg, size, dst);
		}

		template <typename Iter1, typename Iter2, typename Func>
		static Iter2 CopyIf(Iter1 beg, Iter1 end, Iter2 dst, Func func)
		{
			return T::CopyIf(beg, end, dst, func);
		}

		template <typename Iter, typename Func>
		static Iter MaxElement(Iter beg, Iter end, Func func)
		{
			return T::MaxElement(beg, end, func);
		}

		template <typename Iter>
		static void Sort(Iter beg, Iter end)
		{
			T::Sort(beg, end);
		}

		template <typename Iter, typename Func>
		static void Sort(Iter beg, Iter end, Func func)
		{
			T::Sort(beg, end, func);
		}

		template <typename Iter, typename Func>
		static Iter Unique(Iter beg, Iter end, Func func)
		{
			return T::Unique(beg, end, func);
		}

		template <typename Iter>
		static Iter Unique(Iter beg, Iter end)
		{
			return T::Unique(beg, end);
		}

		template <typename Iter, typename Func>
		static typename std::iterator_traits<Iter>::difference_type CountIf(Iter beg, Iter end, Func func)
		{
			return T::CountIf(beg, end, func);
		}

		template <typename Iter>
		static typename std::iterator_traits<Iter>::value_type Reduce(Iter beg, Iter end)
		{
			return T::Reduce(beg, end);
		}

		template <typename Iter>
		static void Reverse(Iter beg, Iter end)
		{
			T::Reverse(beg, end);
		}
	};
}
