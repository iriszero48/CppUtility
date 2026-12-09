#pragma once

/**
 * @file CSV.hpp
 * @brief 简易 CSV 读写（命名空间 @c CuCSV ）。
 */

#include <fstream>

#include "Exception/Except.hpp"
#include "File/File.hpp"

namespace CuCSV
{
	CuExcept_MakeException(Exception, CuExcept, Exception);

	struct Setting
	{
		std::string Separator = ",";
		std::string LineSeparator = "\n";
		char Delim = '"';
		char Escape = '\\';
	};

	namespace Detail
	{
		template <typename T>
		inline constexpr auto IsStringType = CuUtil::IsAnyOfV<T, std::string, std::string_view, const char*, char*>;
	}

	class Writer
	{
		std::ofstream fs_;
		bool isFirstOfRow_ = true;

	public:
		Setting WriterSetting{};

		Writer() = default;

		Writer(const std::filesystem::path& path, bool append = false, bool startNextLine = false)
		{
			Open(path, append, startNextLine);
		}

		Writer(const Writer& file) = delete;
		Writer(Writer&&) = default;

		Writer& operator=(const Writer& file) = delete;
		Writer& operator=(Writer&&) = default;

		~Writer() = default;

		void Open(const std::filesystem::path& path, bool append = false, bool startNewRow = false)
		{
			auto flag = std::ios::out;
			if (append) flag |= std::ios::app;

			fs_ = CuFile::OpenForWrite(path, flag);

			if (startNewRow) EndRow();
		}

		void Flush()
		{
			fs_.flush();
		}

		void Close()
		{
			fs_.close();
		}

		void EndRow()
		{
			fs_ << WriterSetting.LineSeparator;
			isFirstOfRow_ = true;
		}

		Writer& operator << (Writer& (*val)(Writer&))
		{
			return val(*this);
		}

		template<typename T>
		Writer& operator << (const T& col)
		{
			return Write(col);
		}

		Writer& EndRow(Writer& writer)
		{
			writer.EndRow();
			return writer;
		}

		template <typename T>
		Writer& Write(const T& col)
		{
			if constexpr (Detail::IsStringType<T>)
			{
				return writeImpl(Quoted(col));
			}

			return writeImpl(col);
		}

		template <typename... Args>
		Writer& WriteRow(Args&&... col)
		{
			(Write(std::forward<Args>(col)),...);
			EndRow();
			return *this;
		}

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