#pragma once

/**
 * @file Sha1.hpp
 * @brief SHA-1 哈希。
 */

#include "IHashAlgorithm.hpp"
#include "Bit/Bit.hpp"

/**
 * @namespace CuCrypto
 * @brief 哈希、对称加密与多种二进制/文本编码。
 */
namespace CuCrypto
{
	using CuBit::Endian;
	using CuBit::ByteSwap;

	namespace Detail::Sha1
	{
		enum class Round
		{
			F,
			G,
			H,
			I
		};

		constexpr std::uint32_t F(const std::uint32_t x, const std::uint32_t y, const std::uint32_t z)
		{
			return z ^ (x & (y ^ z));
		}

		constexpr std::uint32_t G(const std::uint32_t x, const std::uint32_t y, const std::uint32_t z)
		{
			return x ^ y ^ z;
		}

		constexpr std::uint32_t H(const std::uint32_t x, const std::uint32_t y, const std::uint32_t z)
		{
			return (x & y) | (z & (x | y));
		}

		constexpr std::uint32_t I(const std::uint32_t x, const std::uint32_t y, const std::uint32_t z)
		{
			return x ^ y ^ z;
		}

		constexpr std::uint32_t WAt(const std::uint32_t *w, const std::uint8_t i)
		{
			return w[i & 15u];
		}

		constexpr std::uint32_t W(std::uint32_t *w, const std::uint8_t i)
		{
			using namespace Detail::Bit;

			w[i & 15] = RotateLeft(WAt(w, i - 3) ^ WAt(w, i - 8) ^ WAt(w, i - 14) ^ WAt(w, i - 16), 1);
			return w[i & 15];
		}

		template <Round Func>
		constexpr void Step(std::uint32_t &a, std::uint32_t &b, const std::uint32_t c, const std::uint32_t d, std::uint32_t &e, const std::uint32_t w)
		{
			using namespace Detail::Bit;

			if constexpr (Func == Round::F)
				e += F(b, c, d) + w + 0x5A827999u;
			else if constexpr (Func == Round::G)
				e += G(b, c, d) + w + 0x6ED9EBA1u;
			else if constexpr (Func == Round::H)
				e += H(b, c, d) + w + 0x8F1BBCDCu;
			else if constexpr (Func == Round::I)
				e += I(b, c, d) + w + 0xCA62C1D6u;
			e += RotateLeft(a, 5);
			b = RotateLeft(b, 30);
		}
	}

	/** @brief SHA-1 哈希实现。 */
	class Sha1 : public IHashAlgorithm<Sha1, std::array<uint8_t, 20>>
	{
	public:
		/** @brief 20 字节摘要数组类型。 */
		using HashValueType = HashValueType;

		/** @brief 构造并初始化为 SHA-1 标准初始向量。 */
		Sha1() : data_({{0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476, 0xc3d2e1f0}}) {}

		/**
		 * @brief 追加输入字节更新内部状态。
		 * @param[in] buf 数据指针。
		 * @param[in] len 字节长度。
		 */
		void AppendCore(const std::uint8_t *buf, std::uint64_t len)
		{
			if (bufferLen_ != 0)
			{
				const std::uint64_t emp = 64u - bufferLen_;
				if (len < emp)
				{
					std::copy_n(buf, len, buffer_ + bufferLen_);
					bufferLen_ += len;
					return;
				}

				std::copy_n(buf, emp, buffer_ + bufferLen_);
				buf += emp;
				len -= emp;
				append64(data_, buffer_, 1);
				length_ += 64;
				bufferLen_ = 0;
			}

			const auto n = len >> 6u; // = len / 64
			const auto nByte = n * 64u;
			append64(data_, buf, n);
			length_ += nByte;
			bufferLen_ = len & 0x3fu; // = len % 64
			if (bufferLen_ != 0)
				std::copy_n(buf + nByte, bufferLen_, buffer_);
		}

		/**
		 * @brief 完成 SHA-1 计算并返回摘要。
		 * @return 160 位摘要包装对象。
		 */
		HashType Digest() const
		{
			using namespace CuBit;

			DigestData dat = data_;
			auto len = length_;
			auto bufLen = bufferLen_;
			std::uint8_t buf[64];
			std::copy_n(buffer_, bufLen, buf);

			len += bufLen;
			len <<= 3u; // *= 8
			buf[bufLen++] = 0x80u;

			auto emp = 64u - bufLen;
			if (emp < 8u)
			{
				memset(buf + bufLen, 0u, emp);
				append64(dat, buf, 1);
				bufLen = 0;
				emp = 64u;
			}
			memset(buf + bufLen, 0, emp - 8u);

			if constexpr (Endian::Native == Endian::Little)
				len = ByteSwap(len);
			memcpy(buf + 56, &len, 8);
			append64(dat, buf, 1);

			if constexpr (Endian::Native == Endian::Little)
			{
				dat.DWord.A = ByteSwap(dat.DWord.A);
				dat.DWord.B = ByteSwap(dat.DWord.B);
				dat.DWord.C = ByteSwap(dat.DWord.C);
				dat.DWord.D = ByteSwap(dat.DWord.D);
				dat.DWord.E = ByteSwap(dat.DWord.E);
			}
			return Detail::Hash::CreateArray(dat.Word);
		}

	private:
		/** @brief SHA-1 状态与字节视图同体存储。 */
		union DigestData
		{
			/** @brief 五个字级累加器视图。 */
			struct Integer
			{
				std::uint32_t A; ///< 累加器 A。
				std::uint32_t B; ///< 累加器 B。
				std::uint32_t C; ///< 累加器 C。
				std::uint32_t D; ///< 累加器 D。
				std::uint32_t E; ///< 累加器 E。
			} DWord;
			std::uint8_t Word[20]; ///< 20 字节摘要视图。
		};

		DigestData data_;
		std::uint8_t buffer_[64]{0};
		std::uint8_t bufferLen_ = 0;
		std::uint64_t length_ = 0;

		void append64(DigestData &dat, const std::uint8_t *buf, std::uint64_t n) const
		{
			using namespace Detail::Sha1;
			using namespace CuBit;

			auto [a, b, c, d, e] = dat.DWord;

			while (n--)
			{
				const auto savedA = a;
				const auto savedB = b;
				const auto savedC = c;
				const auto savedD = d;
				const auto savedE = e;

				std::uint32_t w[16];
				for (int i = 0; i < 16; ++i)
				{
					if constexpr (Endian::Native == Endian::Little)
						w[i] = ByteSwap(*(std::uint32_t *)&buf[i * 4]);
					if constexpr (Endian::Native == Endian::Big)
						w[i] = (*(std::uint32_t *)&buf[i * 4]);
				}

				Step<Round::F>(a, b, c, d, e, w[0]);
				Step<Round::F>(e, a, b, c, d, w[1]);
				Step<Round::F>(d, e, a, b, c, w[2]);
				Step<Round::F>(c, d, e, a, b, w[3]);
				Step<Round::F>(b, c, d, e, a, w[4]);
				Step<Round::F>(a, b, c, d, e, w[5]);
				Step<Round::F>(e, a, b, c, d, w[6]);
				Step<Round::F>(d, e, a, b, c, w[7]);
				Step<Round::F>(c, d, e, a, b, w[8]);
				Step<Round::F>(b, c, d, e, a, w[9]);
				Step<Round::F>(a, b, c, d, e, w[10]);
				Step<Round::F>(e, a, b, c, d, w[11]);
				Step<Round::F>(d, e, a, b, c, w[12]);
				Step<Round::F>(c, d, e, a, b, w[13]);
				Step<Round::F>(b, c, d, e, a, w[14]);
				Step<Round::F>(a, b, c, d, e, w[15]);
				Step<Round::F>(e, a, b, c, d, W(w, 16));
				Step<Round::F>(d, e, a, b, c, W(w, 17));
				Step<Round::F>(c, d, e, a, b, W(w, 18));
				Step<Round::F>(b, c, d, e, a, W(w, 19));

				Step<Round::G>(a, b, c, d, e, W(w, 20));
				Step<Round::G>(e, a, b, c, d, W(w, 21));
				Step<Round::G>(d, e, a, b, c, W(w, 22));
				Step<Round::G>(c, d, e, a, b, W(w, 23));
				Step<Round::G>(b, c, d, e, a, W(w, 24));
				Step<Round::G>(a, b, c, d, e, W(w, 25));
				Step<Round::G>(e, a, b, c, d, W(w, 26));
				Step<Round::G>(d, e, a, b, c, W(w, 27));
				Step<Round::G>(c, d, e, a, b, W(w, 28));
				Step<Round::G>(b, c, d, e, a, W(w, 29));
				Step<Round::G>(a, b, c, d, e, W(w, 30));
				Step<Round::G>(e, a, b, c, d, W(w, 31));
				Step<Round::G>(d, e, a, b, c, W(w, 32));
				Step<Round::G>(c, d, e, a, b, W(w, 33));
				Step<Round::G>(b, c, d, e, a, W(w, 34));
				Step<Round::G>(a, b, c, d, e, W(w, 35));
				Step<Round::G>(e, a, b, c, d, W(w, 36));
				Step<Round::G>(d, e, a, b, c, W(w, 37));
				Step<Round::G>(c, d, e, a, b, W(w, 38));
				Step<Round::G>(b, c, d, e, a, W(w, 39));

				Step<Round::H>(a, b, c, d, e, W(w, 40));
				Step<Round::H>(e, a, b, c, d, W(w, 41));
				Step<Round::H>(d, e, a, b, c, W(w, 42));
				Step<Round::H>(c, d, e, a, b, W(w, 43));
				Step<Round::H>(b, c, d, e, a, W(w, 44));
				Step<Round::H>(a, b, c, d, e, W(w, 45));
				Step<Round::H>(e, a, b, c, d, W(w, 46));
				Step<Round::H>(d, e, a, b, c, W(w, 47));
				Step<Round::H>(c, d, e, a, b, W(w, 48));
				Step<Round::H>(b, c, d, e, a, W(w, 49));
				Step<Round::H>(a, b, c, d, e, W(w, 50));
				Step<Round::H>(e, a, b, c, d, W(w, 51));
				Step<Round::H>(d, e, a, b, c, W(w, 52));
				Step<Round::H>(c, d, e, a, b, W(w, 53));
				Step<Round::H>(b, c, d, e, a, W(w, 54));
				Step<Round::H>(a, b, c, d, e, W(w, 55));
				Step<Round::H>(e, a, b, c, d, W(w, 56));
				Step<Round::H>(d, e, a, b, c, W(w, 57));
				Step<Round::H>(c, d, e, a, b, W(w, 58));
				Step<Round::H>(b, c, d, e, a, W(w, 59));

				Step<Round::I>(a, b, c, d, e, W(w, 60));
				Step<Round::I>(e, a, b, c, d, W(w, 61));
				Step<Round::I>(d, e, a, b, c, W(w, 62));
				Step<Round::I>(c, d, e, a, b, W(w, 63));
				Step<Round::I>(b, c, d, e, a, W(w, 64));
				Step<Round::I>(a, b, c, d, e, W(w, 65));
				Step<Round::I>(e, a, b, c, d, W(w, 66));
				Step<Round::I>(d, e, a, b, c, W(w, 67));
				Step<Round::I>(c, d, e, a, b, W(w, 68));
				Step<Round::I>(b, c, d, e, a, W(w, 69));
				Step<Round::I>(a, b, c, d, e, W(w, 70));
				Step<Round::I>(e, a, b, c, d, W(w, 71));
				Step<Round::I>(d, e, a, b, c, W(w, 72));
				Step<Round::I>(c, d, e, a, b, W(w, 73));
				Step<Round::I>(b, c, d, e, a, W(w, 74));
				Step<Round::I>(a, b, c, d, e, W(w, 75));
				Step<Round::I>(e, a, b, c, d, W(w, 76));
				Step<Round::I>(d, e, a, b, c, W(w, 77));
				Step<Round::I>(c, d, e, a, b, W(w, 78));
				Step<Round::I>(b, c, d, e, a, W(w, 79));

				a += savedA;
				b += savedB;
				c += savedC;
				d += savedD;
				e += savedE;

				buf += 64;
			}

			dat.DWord.A = a;
			dat.DWord.B = b;
			dat.DWord.C = c;
			dat.DWord.D = d;
			dat.DWord.E = e;
		}
	};

	CuCrypto__MakeU8ArrayHashImpl(Sha1::HashValueType);
}