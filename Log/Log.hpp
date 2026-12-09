#pragma once

/**
 * @file Log.hpp
 * @brief 分级日志写入器 @c Logger （经 @c CuThread::Channel 投递）。
 * @note 便捷宏：@c CuLog_Err / @c CuLog_Warn / @c CuLog_Info / @c CuLog_Verb / @c CuLog_Debug （见 LogMain.hpp）。
 */

#include "LogLevel.hpp"

#include "../Thread/Thread.hpp"

namespace CuLog
{
	template <typename T>
	class Logger
	{
	public:
		struct MsgType
		{
			LogLevel Level;
			T Msg;
		};

		LogLevel Level = LogLevel::Debug;
		CuThread::Channel<MsgType> Chan{};

		template <LogLevel Lv, typename... Args>
		void Write(Args &&...args)
		{
			if (Lv <= Level)
			{
				writeImpl<Lv>(T{std::forward<Args>(args)...});
			}
		}

	private:
		template <LogLevel Lv>
		void writeImpl(T &&msg)
		{
			Chan.Write(MsgType{Lv, msg});
		}
	};
};
