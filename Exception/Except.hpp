#pragma once

/**
 * @file Except.hpp
 * @brief 异常基类与 @c CuExcept_MakeException 宏（命名空间 @c CuExcept ）。
 * @note 支持 UTF-8 消息（@c U8Exception ）、源位置与附加数据。
 */

#include <utility>
#include <any>
#include <string>
#include <string_view>

#include "../String/String.hpp"
#include "../Utility/Utility.hpp"

/**
 * @namespace CuExcept
 * @brief 带源位置与堆栈的异常基类及派生宏。
 */
namespace CuExcept
{
	template <typename Except>
	/** @brief 获取异常类型显示名（可经宏特化）。 */
		struct GetExceptionName
	{
		/** @brief 返回类型显示名。 @return 默认来自 @c typeid 。 */
		std::string operator()() const
		{
			return typeid(Except).name();
		}
	};

    /** @brief UTF-8 消息体类型（有 @c char8_t 时为 @c std::u8string ，否则为 @c std::string ）。 */
    using U8Str =
#ifdef __cpp_char8_t
            std::u8string;
#else
            std::string;
#endif

/** @brief 为异常类型特化 @c GetExceptionName 。 */
#define CuExcept_MakeExceptionName(type, name) \
	template <>                                \
	struct CuExcept::GetExceptionName<type>    \
	{                                          \
		std::string operator()() const         \
		{                                      \
			return name;                       \
		}                                      \
	};

	/** @brief 带消息、源位置、堆栈与任意附加数据的异常基类。 */
		template <typename T>
	class ExceptionBase : public std::exception
	{
	public:
		/** @brief 消息字符串类型（@c std::string 或 @c U8Str ）。 */
		using ValueType = T;

/** @brief 拼接异常类型前缀与 @c GetExceptionName 得到的显示名。 */
#define CuExcept_GetExceptionName(exceptionClass, prefix) prefix ToTString(CuExcept::GetExceptionName<exceptionClass>{}())

		/** @brief 用户消息。 */
				T Message{};

		/** @brief 抛出位置。 */
				CuUtil::Source::SourceLocationType Source{};
		/** @brief 类型显示名。 */
				T ExceptionName{};

		/** @brief 捕获时的堆栈。 */
				CuUtil::Stacktrace::Stacktrace StackTrace{};

		/** @brief 包装的内部异常。 */
				std::any InnerException{};

		/** @brief 任意附加负载。 */
				std::any Data{};

	private:
        U8Str whatBuff_ = u8"an Exception";

	public:
		/**
		 * @brief 构造异常。
		 * @param[in] message 用户消息。
		 * @param[in] exceptionName 类型显示名。
		 * @param[in] source 抛出位置。
		 * @param[in] stackTrace 捕获的堆栈。
		 * @param[in] innerException 包装的内部异常。
		 * @param[in] data 附加数据。
		 */
		ExceptionBase(T message, T exceptionName = CuExcept_GetExceptionName(ExceptionBase, ), CuUtil::Source::SourceLocationType source = CuUtil_SourceCurrent,
			CuUtil::Stacktrace::Stacktrace stackTrace = CuUtil::Stacktrace::Stacktrace::Current(),
					  std::any innerException = {}, std::any data = {}) : Message(std::move(message)),
																		  Source(std::move(source)),
																		  ExceptionName(std::move(exceptionName)),
																		  StackTrace(std::move(stackTrace)),
																		  InnerException(std::move(innerException)),
																		  Data(std::move(data))
		{
			FillWhat();
		}

		/**
		 * @brief 从 @c std::exception 构造。
		 * @param[in] ex 标准异常引用。
		 * @return 包装后的 @c ExceptionBase 。
		 */
				static ExceptionBase Create(const std::exception &ex)
		{
			return ExceptionBase(
				ToTString(std::string_view(ex.what())),
				CuExcept_GetExceptionName(decltype(ex), ),
				CuUtil_SourceCurrent,
				CuUtil::Stacktrace::Stacktrace::Current(), ex);
		}

		/**
		 * @brief 从同体系派生异常拷贝字段。
		 * @tparam Et 其它消息类型。
		 * @param[in] ex 源异常。
		 * @return 新 @c ExceptionBase 实例。
		 */
		template <typename Et>
		static ExceptionBase Create(const ExceptionBase<Et> &ex)
		{
			return ExceptionBase(
				ToTString(ex.Message),
				ToTString(ex.ExceptionName),
				ex.Source,
				ex.StackTrace);
		}

		/** @brief 刷新 @c what() 缓冲。 */
				void FillWhat()
		{
			auto msg = ToString();
			if constexpr (std::is_same_v<T, U8Str>)
			{
				whatBuff_ = std::move(msg);
			}
			else
			{
				const auto u8 = std::filesystem::path(msg).u8string();
				whatBuff_.assign(u8.begin(), u8.end());
			}
		}

		/** @brief 标准异常接口（UTF-8 字节）。 @return @c whatBuff_ 的 C 字符串。 */
				[[nodiscard]] char const *what() const noexcept override
		{
			return reinterpret_cast<const char *>(whatBuff_.c_str());
		}

		/** @brief 格式化全文（含堆栈）。 @return 类型名、消息、位置与堆栈的多行文本。 */
				[[nodiscard]] virtual T ToString() const
		{
			using namespace std::string_view_literals;
			const char *file = Source.file_name();
			const char *func = Source.function_name();
			if (!file)
				file = "";
			if (!func)
				func = "";
			return appends(
				ExceptionName, ": "sv, Message, "\n  at "sv,
				std::filesystem::path(file).filename().string<typename T::value_type>(), ":"sv, std::to_string(Source.line()),
				" "sv, std::string_view(func), "\n"sv, StackTrace.ToString());
		}

		/**
		 * @brief 将任意字符串转为消息类型 @c T 。
		 * @tparam Str 源字符串类型。
		 * @param[in] str 输入文本。
		 * @return 消息类型字符串。
		 */
		template <typename Str>
		static T ToTString(Str &&str)
		{
			if constexpr (std::is_same_v<typename T::value_type, typename Str::value_type>)
			{
				return T(str);
			}
			else
			{
				return std::filesystem::path(std::forward<Str>(str)).string<typename T::value_type>();
			}
		}

	private:
		template <typename Ct>
		static void append(T &str, const std::basic_string_view<Ct> &data)
		{
			str.append(std::filesystem::path(data).string<typename T::value_type>());
		}

		static void append(T &str, const std::basic_string_view<typename T::value_type> &data)
		{
			str.append(data);
		}

		template <typename Ct>
		static void append(T &str, const std::basic_string<Ct> &data)
		{
			append(str, std::basic_string_view<Ct>(data));
		}

		static void append(T &str, const std::basic_string<typename T::value_type> &data)
		{
			str.append(data);
		}

		template <typename... Args>
		static T appends(Args &&...args)
		{
			T str{};
			(append(str, std::forward<Args>(args)), ...);
			return str;
		}
	};

	/** @brief 窄字符串消息异常。 */
		using Exception = ExceptionBase<std::string>;
	/** @brief UTF-8 消息异常。 */
		using U8Exception = ExceptionBase<U8Str>;
}

/**
 * @brief 声明派生异常类，转发基类构造参数。
 */
#define CuExcept_MakeException(ex, baseNamespace, base)                            \
	class ex : public baseNamespace::base                                          \
	{                                                                              \
	public:                                                                        \
		using T = baseNamespace::base::ValueType;                                  \
		ex(T message,                                                              \
		   T exceptionName = CuExcept_GetExceptionName(ex, baseNamespace::base::), \
		   CuUtil::Source::SourceLocationType source = CuUtil_SourceCurrent,                         \
		   CuUtil::Stacktrace::Stacktrace stackTrace = CuUtil::Stacktrace::Stacktrace::Current(),                     \
		   std::any innerException = {},                                           \
		   std::any data = {}) : baseNamespace::base(message,                      \
													 exceptionName,                \
													 source,                       \
													 stackTrace,                   \
													 innerException,               \
													 data)                         \
		{                                                                          \
		}                                                                          \
	};
#define CuExcept__MakeExceptionInstImpl(func, ex, ...) ex(func(__VA_ARGS__))

/** @brief 用 @c CuStr::Format 构造异常实例。 */
#define CuExcept_MakeExceptionInstFormat(ex, ...) CuExcept__MakeExceptionInstImpl(CuStr::Format, ex, __VA_ARGS__)
/** @brief UTF-8 版 @c CuExcept_MakeExceptionInstFormat 。 */
#define CuExcept_MakeExceptionInstFormatU8(ex, ...) CuExcept__MakeExceptionInstImpl(CuStr::FormatU8, ex, __VA_ARGS__)

/** @brief 用 @c CuStr::Appends 构造异常。 */
#define CuExcept_MakeExceptionInstAppends(ex, ...) CuExcept__MakeExceptionInstImpl(CuStr::Appends, ex, __VA_ARGS__)
/** @brief UTF-8 版 @c CuExcept_MakeExceptionInstAppends 。 */
#define CuExcept_MakeExceptionInstAppendsU8(ex, ...) CuExcept__MakeExceptionInstImpl(CuStr::AppendsU8, ex, __VA_ARGS__)

/** @brief 编译期拼接消息构造异常。 */
/** @brief 用编译期 @c CuUtil::String::Combine 拼接消息构造异常。 */
#define CuExcept_MakeExceptionInstConstexprAppends(ex, ...) ex(CuUtil::String::Append(__VA_ARGS__).data())
/** @brief UTF-8 版 @c CuExcept_MakeExceptionInstConstexprAppends 。 */
#define CuExcept_MakeExceptionInstConstexprAppendsU8(ex, ...) CuExcept_MakeExceptionInstConstexprAppends(ex, __VA_ARGS__)

/** @brief 与 @c CuExcept_MakeExceptionInstFormat 等价（历史别名）。 */
#define CuExcept_MakeExceptionInstCombine(ex, ...) CuExcept__MakeExceptionInstImpl(CuStr::Format, ex, __VA_ARGS__)
