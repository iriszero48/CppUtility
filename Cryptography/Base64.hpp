#pragma once

/**
 * @file Base64.hpp
 * @brief Base64 编解码。
 */

#include "Base85.hpp"

/**
 * @namespace CuCrypto
 * @brief 哈希、对称加密与多种二进制/文本编码。
 */
namespace CuCrypto
{
	namespace Detail::Base64
	{
		static constexpr std::array<char, 65> Table{"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"};

		constexpr std::tuple<char, char, char, char> _3To4(const std::array<uint8_t, 3> &buf)
		{
			const auto [a, b, c] = buf;
			return std::make_tuple(
				Table[a >> 2],
				Table[(a & 0x3) << 4 | b >> 4],
				Table[(b & 0xf) << 2 | c >> 6],
				Table[c & 0x3f]);
		}

		constexpr uint8_t Find(const char ch)
		{
			for (uint8_t i = 0; i < Table.size() - 1; ++i)
			{
				if (Table[i] == ch)
					return i;
			}

			throw CuCrypto_MakeExcept("unmap char in Table");
		}

		constexpr std::tuple<uint8_t, uint8_t, uint8_t> _4To3(const std::array<char, 4> &buf)
		{
			const auto a = Find(buf[0]);
			const auto b = Find(buf[1]);
			const auto c = Find(buf[2]);
			const auto d = Find(buf[3]);

			return std::make_tuple(
				static_cast<uint8_t>(a << 2 | b >> 4),
				static_cast<uint8_t>(b << 4 | c >> 2),
				static_cast<uint8_t>(c << 6 | d));
		}
	}

	/** @brief Base64 编解码实现。 */
	class Base64 : public IEncoding<Base64>
	{
	private:
		bool padEnd_ = false;

	public:
		/**
		 * @brief 构造 Base64 编码器。
		 * @param[in] pad 非完整三元组时是否追加 @c '=' 填充。
		 */
		Base64(bool pad = false) : padEnd_(pad) {}

		/**
		 * @brief 编码核心实现。
		 * @tparam SIt 源迭代器。
		 * @tparam DIt 目标迭代器。
		 * @param[in] begin 源起点。
		 * @param[in] end 源终点。
		 * @param[out] dest 编码输出起点。
		 */
		template <typename SIt, typename DIt>
		void EncodeCore(SIt begin, SIt end, DIt dest)
		{
			std::array<uint8_t, 3> buf{};
			size_t bufIdx = 0;
			for (auto it = begin; it != end; ++it)
			{
				buf[bufIdx++] = *it;
				if (bufIdx == 3)
				{
					bufIdx = 0;

					const auto [a, b, c, d] = Detail::Base64::_3To4(buf);

					dest++ = a;
					dest++ = b;
					dest++ = c;
					dest++ = d;
				}
			}

			if (bufIdx)
			{
				for (size_t i = bufIdx; i < buf.size(); ++i)
				{
					buf[i] = 0;
				}

				const auto [a, b, c, d] = Detail::Base64::_3To4(buf);

				dest++ = a;
				dest++ = b;
				if (bufIdx >= 2)
				{
					dest++ = c;
					if (padEnd_)
						dest++ = '=';
				}
				else if (padEnd_)
				{
					dest++ = '=';
					dest++ = '=';
				}
			}
		}

		/**
		 * @brief 解码核心实现（忽略 @c '=' 填充符）。
		 * @tparam SIt 源迭代器。
		 * @tparam DIt 目标迭代器。
		 * @param[in] begin 编码数据起点。
		 * @param[in] end 编码数据终点。
		 * @param[out] dest 解码输出起点。
		 */
		template <typename SIt, typename DIt>
		void DecodeCore(SIt begin, SIt end, DIt dest)
		{
			std::array<char, 4> buf{};
			size_t bufIdx = 0;
			for (auto it = begin; it != end; ++it)
			{
				if (const auto cc = *it; cc != '=')
				{
					buf[bufIdx++] = cc;
					if (bufIdx == 4)
					{
						bufIdx = 0;

						const auto [a, b, c] = Detail::Base64::_4To3(buf);

						dest++ = a;
						dest++ = b;
						dest++ = c;
					}
				}
			}

			if (bufIdx)
			{
				for (size_t i = bufIdx; i < buf.size(); ++i)
				{
					buf[i] = 0;
				}

				const auto [a, b, c] = Detail::Base64::_4To3(buf);

				if (bufIdx >= 2)
					dest++ = a;
				if (bufIdx >= 3)
					dest++ = b;
			}
		}
	};
}