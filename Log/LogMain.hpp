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

namespace CuLog
{
    struct LogMessage
    {
        std::chrono::system_clock::time_point Time;
		std::thread::id ThreadId;
        std::string Source;
        CuStr::U8StringType Message;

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

    static Logger<LogMessage> Log{};
    static std::thread LogThread{};
	static std::filesystem::path LogFile{};
	static LogLevel ConsoleLogLevel = LogLevel::Info;
	static LogLevel FileLogLevel = LogLevel::Info;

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

    inline void Init()
    {
        LogThread = std::thread(LogHandler);
    }

    inline void End()
    {
        CuLog__Impl(CuLog::LogLevel::None, "Exit.");
		LogThread.join();
    }
}

#define CuLog_Err(...) CuLog__Impl(CuLog::LogLevel::Error, __VA_ARGS__)
#define CuLog_Warn(...) CuLog__Impl(CuLog::LogLevel::Warn, __VA_ARGS__)
#define CuLog_Info(...) CuLog__Impl(CuLog::LogLevel::Info, __VA_ARGS__)
#define CuLog_Verb(...) CuLog__Impl(CuLog::LogLevel::Verb, __VA_ARGS__)
#define CuLog_Debug(...) CuLog__Impl(CuLog::LogLevel::Debug, __VA_ARGS__)
