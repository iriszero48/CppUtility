#pragma once

/**
 * @file Log.hpp
 * @brief 分级日志写入器 @c Logger （经 @c CuThread::Channel 投递）。
 * @note 便捷宏：@c CuLog_Err / @c CuLog_Warn / @c CuLog_Info / @c CuLog_Verb / @c CuLog_Debug （见 LogMain.hpp）。
 */

#include "LogLevel.hpp"

#include "../Thread/Thread.hpp"

/**
 * @namespace CuLog
 * @brief 异步分级日志写入与输出线程。
 */
namespace CuLog
{
	/** @brief 线程安全通道日志写入端；实际输出由消费者处理。 */
		template <typename T>
	class Logger
	{
	public:
		/** @brief 单条日志载荷：级别 + 消息体。 */
				struct MsgType
		{
			/** @brief 本条日志级别。 */
			LogLevel Level;
			/** @brief 消息载荷（如 @c LogMessage ）。 */
			T Msg;
		};

		/** @brief 允许写入的最高详细级别阈值（数值越大越详细）。 */
				LogLevel Level = LogLevel::Debug;
		/** @brief 异步投递通道。 */
				CuThread::Channel<MsgType> Chan{};

		/**
		 * @brief 在级别 @p Lv 不超过阈值时构造消息并投递。
		 * @tparam Lv 本条日志级别。
		 * @tparam Args @c T 的可构造参数。
		 * @param[in] args 转发到 @c T 构造器。
		 */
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
