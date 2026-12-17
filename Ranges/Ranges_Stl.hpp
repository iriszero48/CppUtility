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
	/** @brief Ranges 后端：Stl 。 */
	struct Stl : IBackend<Stl>
	{
		/**
		 * @brief 稳定排序容器 @p cont 。
		 * @tparam Cont 容器类型
		 * @param[inout] cont 待排序容器 
		 */
		template <typename Cont>
		static void StableSort(Cont &cont)
		{
			std::stable_sort(cont.begin(), cont.end());
		}

		/**
		 * @brief 用生成器 @p func 填充 @p cont 每个元素。
		 * @tparam Cont 容器类型
		 * @tparam F 生成函数
		 * @param[inout] cont 目标容器
		 * @param[in] func 元素生成函数 
		 */
		template <typename Cont, typename F>
		static void Generate(Cont &cont, F &&func)
		{
			std::generate(cont.begin(), cont.end(), std::forward<F>(func));
		}

		/**
		 * @brief 返回首个使 @p func 为真的位置。
		 * @tparam Cont 容器类型
		 * @tparam F 谓词
		 * @param[in] cont 输入容器
		 * @param[in] func 谓词
		 * @return 迭代器或索引位置 
		 */
		template <typename Cont, typename F>
		static decltype(auto) FindIf(const Cont &cont, F &&func)
		{
			return std::find_if(cont.begin(), cont.end(), std::forward<F>(func));
		}
	};
}
#endif
