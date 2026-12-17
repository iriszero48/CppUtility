#pragma once

/**
 * @file CSV.hpp
 * @brief 简易 CSV 读写（命名空间 @c CuCSV ）。
 */

#include <fstream>

#include "Exception/Except.hpp"
#include "File/File.hpp"

/**
 * @namespace CuCSV
 * @brief 带引号规则的 CSV 写入。
 */
namespace CuCSV
{
	/** @brief CSV 读写错误。 */
	CuExcept_MakeException(Exception, CuExcept, Exception);

	/** @brief CSV 分隔符、换行与引号转义配置。 */
		struct Setting
	{
		/** @brief [inout] 列分隔符，默认逗号。 */
		std::string Separator = ",";
		/** @brief [inout] 行尾分隔，默认换行。 */
		std::string LineSeparator = "\n";
		/** @brief [inout] @c std::quoted 使用的引号字符。 */
		char Delim = '"';
		/** @brief [inout] 引号内的转义字符。 */
		char Escape = '\\';
	};

	namespace Detail
	{
		template <typename T>
		inline constexpr auto IsStringType = CuUtil::IsAnyOfV<T, std::string, std::string_view, const char*, char*>;
	}

	/** @brief 流式 CSV 写入器。 */
		class Writer
	{
		std::ofstream fs_;
		bool isFirstOfRow_ = true;

	public:
		/** @brief [inout] 写入时使用的 CSV 格式配置。 */
		Setting WriterSetting{};

		Writer() = default;

		/**
		 * @brief 打开文件并可选在新行开始。
		 * @param[in] path 目标路径。
		 * @param[in] append 为 @c true 时追加。
		 * @param[in] startNextLine 为 @c true 时先结束当前逻辑行。
		 */
		Writer(const std::filesystem::path& path, bool append = false, bool startNextLine = false)
		{
			Open(path, append, startNextLine);
		}

		Writer(const Writer& file) = delete;
		/** @brief 移动构造。 */
		Writer(Writer&&) = default;

		Writer& operator=(const Writer& file) = delete;
		/** @brief 移动赋值。 @return @c *this 。 */
		Writer& operator=(Writer&&) = default;

		~Writer() = default;

		/**
		 * @brief 打开或追加目标文件。
		 * @param[in] path 文件路径。
		 * @param[in] append 追加模式。
		 * @param[in] startNewRow 打开后是否先换行。
		 */
				void Open(const std::filesystem::path& path, bool append = false, bool startNewRow = false)
		{
			auto flag = std::ios::out;
			if (append) flag |= std::ios::app;

			fs_ = CuFile::OpenForWrite(path, flag);

			if (startNewRow) EndRow();
		}

		/** @brief 刷新流缓冲。 */
				void Flush()
		{
			fs_.flush();
		}

		/** @brief 关闭文件。 */
				void Close()
		{
			fs_.close();
		}

		/** @brief 结束当前行（写入行分隔符）。 */
				void EndRow()
		{
			fs_ << WriterSetting.LineSeparator;
			isFirstOfRow_ = true;
		}

		/**
		 * @brief 流操纵器风格结束行等（如 @c EndRow ）。
		 * @param[in] val 接受 @c Writer& 的函数指针。
		 * @return @c *this 。
		 */
		Writer& operator << (Writer& (*val)(Writer&))
		{
			return val(*this);
		}

		/**
		 * @brief 写入一列。
		 * @tparam T 列类型。
		 * @param[in] col 单元格值。
		 * @return @c *this 。
		 */
		template<typename T>
		Writer& operator << (const T& col)
		{
			return Write(col);
		}

		/**
		 * @brief 流操纵器：结束当前行。
		 * @param[in] writer 写入器。
		 * @return 传入的引用。
		 */
		Writer& EndRow(Writer& writer)
		{
			writer.EndRow();
			return writer;
		}

		/**
		 * @brief 写入一列（字符串类型自动加引号）。
		 * @tparam T 列值类型。
		 * @param[in] col 单元格值。
		 * @return @c *this 。
		 */
		template <typename T>
				Writer& Write(const T& col)
		{
			if constexpr (Detail::IsStringType<T>)
			{
				return writeImpl(Quoted(col));
			}

			return writeImpl(col);
		}

		/**
		 * @brief 写入一整行并换行。
		 * @tparam Args 各列类型。
		 * @param[in] col 各列值。
		 * @return @c *this 。
		 */
		template <typename... Args>
				Writer& WriteRow(Args&&... col)
		{
			(Write(std::forward<Args>(col)),...);
			EndRow();
			return *this;
		}

		/**
		 * @brief 按 @c WriterSetting 生成 @c std::quoted 字段文本。
		 * @tparam T 字段类型。
		 * @param[in] val 原始值。
		 * @return 带引号与转义的字符串。
		 */
		template<typename T>
				[[nodiscard]] std::string Quoted(const T& val) const
		{
			return CuStr::Combine(std::quoted(val, WriterSetting.Delim, WriterSetting.Escape));
		}

	private:
		template<typename T>
		Writer& writeImpl(const T& val)
		{
			if (!isFirstOfRow_)
			{
				fs_ << WriterSetting.Separator;
			}
			else
			{
				isFirstOfRow_ = false;
			}
			fs_ << val;
			return *this;
		}
	};
}