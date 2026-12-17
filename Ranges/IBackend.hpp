#pragma once

/**
 * @file IBackend.hpp
 * @brief Ranges 后端 CRTP 接口（StableSort/Generate/FindIf 等）。
 */

#include <utility>

/**
 * @namespace CuRanges
 * @brief Ranges 风格算法后端接口。
 */
namespace CuRanges
{
	/** @brief Ranges 后端接口。 */
	template <typename T>
	class IBackend
	{
	public:
		/**
		 * @brief 稳定排序 @p cont 。
		 * @tparam Cont 容器类型
		 * @param[inout] cont 待排序容器
		 */
		template <typename Cont>
		static void StableSort(Cont &cont)
		{
			T::StableSort(cont);
		}

		/**
		 * @brief 用生成器填充容器。
		 * @param[inout] cont 目标容器
		 * @param[in] func 生成函数
		 */
		template <typename Cont, typename F>
		static void Generate(Cont &cont, F &&func)
		{
			T::Generate(cont, std::forward<F>(func));
		}

		/**
		 * @brief 查找首个满足谓词的元素。
		 * @param[in] cont 容器
		 * @param[in] func 谓词
		 * @return 指向首个匹配元素的迭代器或位置；无匹配时返回末尾
		 */
		template <typename Cont, typename F>
		static decltype(auto) FindIf(const Cont &cont, F &&func)
		{
			return T::FindIf(cont, std::forward<F>(func));
		}
	};
}

