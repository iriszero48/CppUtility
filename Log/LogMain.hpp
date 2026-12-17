#pragma once

/**
 * @file LogMain.hpp
 * @brief 日志消息格式化与后台输出（控制台/文件）。
 */

#include "Log.hpp"
#include "../Time/Time.hpp"
#include "../StdIO/StdIO.hpp"

#include <fstream>
#include <thread>

/**
 * @namespace CuLog
 * @brief 异步分级日志写入与输出线程。
 */
namespace CuLog
{
    /** @brief 格式化前的日志记录字段。 */
        struct LogMessage
    {
        /** @brief [in] 记录时间戳。 */
        std::chrono::system_clock::time_point Time;
		/** @brief [in] 写入时的线程 id。 */
		std::thread::id ThreadId;
        /** @brief [in] 来源标识（模块/文件等）。 */
        std::string Source;
        /** @brief [in] UTF-8 消息正文。 */
        CuStr::U8StringType Message;

        /**
         * @brief 将时间点格式化为 @c YYYY-MM-DD HH:MM:SS 。
         * @param[in] time 系统时钟时间点。
         * @return 本地时区下的日期时间字符串。
         */
                static std::string LogTime(const std::chrono::system_clock::time_point& time)
		{
			const auto t = std::chrono::system_clock::to_time_t(time);
			tm local{};
			CuTime::Local(&local, &t);
			std::ostringstream ss;
			ss << std::put_time(&local, "%Y-%m-%d %H:%M:%S");
			return ss.str();
		}
    };

    /** @brief 全局日志写入器实例。 */
        static Logger<LogMessage> Log{};
    /** @brief 后台消费 @c Log.Chan 的输出线程。 */
    static std::thread LogThread{};
    /** @brief [inout] 文件输出路径；空表示不写文件。 */
	static std::filesystem::path LogFile{};
    /** @brief [inout] 控制台输出的最高详细级别阈值。 */
	static LogLevel ConsoleLogLevel = LogLevel::Info;
    /** @brief [inout] 文件输出的最高详细级别阈值。 */
	static LogLevel FileLogLevel = LogLevel::Info;

	/** @brief 日志线程主循环：从通道读消息并写控制台/文件。 */
	inline void LogHandler()
	{
		const std::unordered_map<LogLevel, CuConsole::Color> colorMap
		{
			{LogLevel::None, CuConsole::Color::White },
			{LogLevel::Error, CuConsole::Color::Red },
			{LogLevel::Warn, CuConsole::Color::Yellow },
			{LogLevel::Info, CuConsole::Color::White },
			{LogLevel::Verb, CuConsole::Color::Gray },
			{LogLevel::Debug, CuConsole::Color::Blue }
		};

		std::ofstream fs{};
		
		while (true)
		{
			const auto [level, raw] = Log.Chan.Read();
			const auto& [time, thId, src, msg] = raw;

			auto out = CuStr::FormatU8("[{}] [{}] [{}] {}{}", CuEnum::ToString(level), LogMessage::LogTime(time), thId, src, msg);
			if (out[out.length() - 1] == u8'\n') out.erase(out.length() - 1);

			if (level <= ConsoleLogLevel)
			{
				CuConsole::SetForegroundColor(colorMap.at(level));
				CuConsole::WriteLine(CuStr::ToDirtyUtf8StringView(out));
			}

			if (!LogFile.empty() && level <= FileLogLevel)
			{
				std::ofstream fs(LogFile, std::ios::out | std::ios::binary | std::ios::app);
				if (fs)
				{
					fs.write((const char*)out.c_str(), out.length());
					fs.write("\n", 1);
					fs.flush();
				}
				fs.close();
			}

			if (level == CuLog::LogLevel::None) break;
		}
	}

#define CuLog__Impl(level, ...)\
	if((int)level <= (int)CuLog::Log.Level) CuLog::Log.Write<level>(\
		std::chrono::system_clock::now(),\
		std::this_thread::get_id(),\
		std::string(CuUtil::String::Combine("[", CuUtil_Filename, ":", CuUtil_LineString "] [", __FUNCTION__ , "] ").data()),\
		CuStr::FormatU8(__VA_ARGS__))

    /**
     * @brief 启动后台 @c LogHandler 线程；须在首次 @c CuLog_* 前调用。
     */
        inline void Init()
    {
        LogThread = std::thread(LogHandler);
    }

    /** @brief 发送退出标记并等待日志线程结束。 */
        inline void End()
    {
        CuLog__Impl(CuLog::LogLevel::None, "Exit.");
		LogThread.join();
    }
}

/**
 * @brief 写 Error 级日志（经 @c CuStr::FormatU8 格式化）。
 * @par Usage
 * @code
 * CuLog::Init();
 * CuLog_Info("value={}", x);
 * CuLog::End();
 * @endcode
 */
#define CuLog_Err(...) CuLog__Impl(CuLog::LogLevel::Error, __VA_ARGS__)
/** @brief 写 Warn 级日志。 */
#define CuLog_Warn(...) CuLog__Impl(CuLog::LogLevel::Warn, __VA_ARGS__)
/** @brief 写 Info 级日志。 */
#define CuLog_Info(...) CuLog__Impl(CuLog::LogLevel::Info, __VA_ARGS__)
/** @brief 写 Verb 级日志。 */
#define CuLog_Verb(...) CuLog__Impl(CuLog::LogLevel::Verb, __VA_ARGS__)
/** @brief 写 Debug 级日志。 */
#define CuLog_Debug(...) CuLog__Impl(CuLog::LogLevel::Debug, __VA_ARGS__)
