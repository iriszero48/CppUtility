#pragma once

/**
 * @file StdIO.hpp
 * @brief 控制台彩色输出（命名空间 @c CuConsole ）。
 * @note Windows 下使用控制台 API；其它平台退化为纯文本。
 */

#include <iostream>
#include <string_view>
#include <unordered_map>

#include "../Utility/Utility.hpp"

#ifdef CU_UTIL_PLATFORM_WINDOWS
#include <Windows.h>
#endif

/**
 * @namespace CuConsole
 * @brief 控制台彩色文本输出。
 */
namespace CuConsole
{
	/** @brief 控制台前景色。 */
	
	enum class Color
	{
		Red,
		Yellow,
		White,
		Blue,
		Gray
	};

	namespace Detail
	{
		static Color ForegroundColor = Color::White;

		template <bool Line, typename Stream, typename... Args>
		void StreamCombine(Stream &stream, Args &&...args)
		{
			if constexpr (!Line)
				(stream << ... << args);
			if constexpr (Line)
				(stream << ... << args) << std::endl;
		}

		template <bool Line, typename Stream, typename... Args>
		void WriteImpl(Stream &stream, Args &&...args)
		{
#ifdef CU_UTIL_PLATFORM_WINDOWS
			static std::unordered_map<Color, WORD> ColorMap{
				{Color::Red, FOREGROUND_RED},
				{Color::Yellow, FOREGROUND_RED | FOREGROUND_GREEN},
				{Color::White, FOREGROUND_RED | FOREGROUND_BLUE | FOREGROUND_GREEN},
				{Color::Blue, FOREGROUND_BLUE},
				{Color::Gray, 0},
			};

			auto *const console = GetStdHandle(STD_OUTPUT_HANDLE);
			SetConsoleTextAttribute(console, ColorMap.at(ForegroundColor) | FOREGROUND_INTENSITY);
			StreamCombine<Line>(stream, std::forward<Args>(args)...);
#else
			if (ForegroundColor == Color::White)
			{
				StreamCombine<Line>(stream, std::forward<Args>(args)...);
				return;
			}

			static std::unordered_map<Color, std::string_view> colorMap{
				{Color::Red, "91"},
				{Color::Yellow, "93"},
				{Color::Blue, "94"},
				{Color::Gray, "90"},
			};

			StreamCombine<Line>(stream, "\x1B[", colorMap.at(ForegroundColor), "m", std::forward<Args>(args)..., "\033[0m");
#endif
		}
	}

	/**
	 * @brief 设置后续 @c Write / @c WriteLine 使用的前景颜色。
	 * @param[in] color 控制台前景色。
	 */
	inline void SetForegroundColor(const Color &color)
	{
		Detail::ForegroundColor = color;
	}

	/**
	 * @brief 向标准输出彩色打印（无换行）。
	 * @tparam Args 可流式输出类型。
	 * @param[in] args 待打印片段。
	 */
	template <typename... Args>
	void Write(Args &&...args)
	{
		Detail::WriteImpl<false>(std::cout, std::forward<Args>(args)...);
	}

	/**
	 * @brief 向标准输出彩色打印并换行。
	 * @tparam Args 可流式输出类型。
	 * @param[in] args 待打印片段。
	 */
	template <typename... Args>
	void WriteLine(Args &&...args)
	{
		Detail::WriteImpl<true>(std::cout, std::forward<Args>(args)...);
	}

	namespace Error
	{
		/**
		 * @brief 向标准错误彩色打印（无换行）。
		 * @tparam Args 可流式输出的类型。
		 * @param[in] args 待打印片段。
		 */
		template <typename... Args>
		void Write(Args &&...args)
		{
			Detail::WriteImpl<false>(std::cerr, std::forward<Args>(args)...);
		}

		/**
		 * @brief 向标准错误彩色打印并换行。
		 * @tparam Args 可流式输出的类型。
		 * @param[in] args 待打印片段。
		 */
		template <typename... Args>
		void WriteLine(Args &&...args)
		{
			Detail::WriteImpl<true>(std::cerr, std::forward<Args>(args)...);
		}
	}
}
