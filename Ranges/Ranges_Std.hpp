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
	/** @brief Ranges 后端：Std 。 */
	struct Std : IBackend<Std>
	{
		/**
		 * @brief 稳定排序容器 @p cont 。
		 * @tparam Cont 容器类型
		 * @param[inout] cont 待排序容器 
		 */
		template <typename Cont>
		static void StableSort(Cont &cont)
		{
			std::ranges::stable_sort(cont);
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
			std::ranges::generate(cont, std::forward<F>(func));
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
			return std::ranges::find_if(cont, std::forward<F>(func));
		}
	};
}
#endif
