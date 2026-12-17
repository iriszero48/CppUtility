#pragma once

/**
 * @file Directory.hpp
 * @brief 目录遍历与枚举（命名空间 @c CuDirectory ）。
 */

#include <filesystem>
#include <vector>

/**
 * @namespace CuDirectory
 * @brief 目录文件枚举与遍历。
 */
namespace CuDirectory
{
	/** @brief @c GetFiles 遍历选项位标志。 */
	enum IteratorOptions
	{
		IteratorOptions_None = 0, /**< 仅当前目录 */
		IteratorOptions_RecurseSubdirectories = 1 << 0, /**< 递归子目录 */
	};

	namespace Detail
	{
		template <bool Rec>
		auto GetIterator(const std::filesystem::path &path)
		{
			if constexpr (Rec)
				return std::filesystem::recursive_directory_iterator(path);
			else
				return std::filesystem::directory_iterator(path);
		}

		template <bool Rec, typename Func>
		void WalkImpl(const std::filesystem::path &path, IteratorOptions options, Func func)
		{
			for (const auto &it : GetIterator<Rec>(path))
				func(it);
		}

		template <typename Func>
		void Walk(const std::filesystem::path &path, IteratorOptions options, Func func)
		{
			if (options & IteratorOptions_RecurseSubdirectories)
				WalkImpl<true>(path, options, func);
			else
				WalkImpl<false>(path, options, func);
		}
	}

	/**
	 * @brief 列出目录下常规文件路径（可按选项递归）。
	 * @param[in] path 目录路径
	 * @param[in] options 遍历选项（如是否递归子目录）
	 * @return 常规文件路径列表
	 */
	inline std::vector<std::filesystem::path> GetFiles(const std::filesystem::path &path, IteratorOptions options = IteratorOptions_None)
	{
		std::vector<std::filesystem::path> files;
		Detail::Walk(path, options, [&](const auto &it)
					 {
				if (it.is_regular_file()) files.emplace_back(it.path()); });
		return files;
	}
}