#pragma once

/**
 * @file Tea.hpp
 * @brief TEA 对称加密。
 */

#include "ITransform.hpp"
#include "ISymmetricAlgorithm.hpp"

#include "../Bit/Bit.hpp"

/**
 * @namespace CuCrypto
 * @brief 哈希、对称加密与多种二进制/文本编码。
 */
namespace CuCrypto
{
	namespace Detail::Tea
	{
		template <CuBit::Endian BitEndian>
		void Uint8ArrToUint32Arr(std::uint32_t out[2], const std::uint8_t in[8])
		{
			using namespace CuBit;

			out[0] = *reinterpret_cast<const uint32_t *>(&in[0 * 4]);
			out[1] = *reinterpret_cast<const uint32_t *>(&in[1 * 4]);

			if constexpr (BitEndian != Endian::Native)
			{
				out[0] = ByteSwap(out[0]);
				out[1] = ByteSwap(out[1]);
			}
		}

		template <CuBit::Endian BitEndian>
		void Uint32ArrToUint8Arr(std::uint8_t out[8], std::uint32_t in[2])
		{
			using namespace CuBit;

			auto a = in[0];
			auto b = in[1];

			if constexpr (BitEndian != Endian::Native)
			{
				a = ByteSwap(a);
				b = ByteSwap(b);
			}

			*reinterpret_cast<uint32_t *>(&out[0 * 4]) = a;
			*reinterpret_cast<uint32_t *>(&out[1 * 4]) = b;
		}
	}

	/**
	 * @brief TEA 128 位密钥（四个字）。
	 * @tparam BitEndian 密钥字节的端序解释方式。
	 */
	template <CuBit::Endian BitEndian = CuBit::Endian::Little>
	struct TeaKey
	{
		std::array<uint32_t, 4> Data{0, 0, 0, 0}; ///< 四个 32 位子密钥。

		/** @brief 默认零密钥。 */
		TeaKey() = default;

		/**
		 * @brief 从 16 字节原始密钥构造。
		 * @param[in] keyBytes 16 字节密钥。
		 */
		TeaKey(const std::uint8_t keyBytes[16])
		{
			using namespace CuBit;

			Data = {
				*(uint32_t *)&keyBytes[0 * 4],
				*(uint32_t *)&keyBytes[1 * 4],
				*(uint32_t *)&keyBytes[2 * 4],
				*(uint32_t *)&keyBytes[3 * 4]};

			if constexpr (BitEndian != Endian::Native)
			{
				Data[0] = ByteSwap(Data[0]);
				Data[1] = ByteSwap(Data[1]);
				Data[2] = ByteSwap(Data[2]);
				Data[3] = ByteSwap(Data[3]);
			}
		}

		/**
		 * @brief 读取子密钥字。
		 * @param[in] i 字索引（0–3）。
		 * @return 第 @p i 个 32 位密钥字。
		 */
		uint32_t operator[](const size_t i) const
		{
			return Data[i];
		}
	};

	template <std::uint32_t Cycles = 32, CuBit::Endian BitEndian = CuBit::Endian::Little, std::uint32_t Delta = 0x9E3779B9>
	/** @brief TEA 对称算法模板。 */
	class Tea : public ISymmetricAlgorithm<Tea<Cycles, BitEndian, Delta>>
	{
	public:
		/** @brief 密钥类型。 */
		using KeyType = TeaKey<BitEndian>;

		/** @brief TEA 加密变换（64 位块）。 */
		class Encryptor : public ITransform<Encryptor, 8, 8, true, true>
		{
			KeyType key_{};

		public:
			/**
			 * @brief 加密 @p round 个连续的 64 位块。
			 * @param[in] input 明文块序列首地址。
			 * @param[out] output 密文输出首地址。
			 * @param[in] round 块个数。
			 */
			void Encrypt8(const std::uint8_t *input, std::uint8_t *output, const std::size_t round) const
			{
				for (std::size_t i = 0; i < round; ++i)
				{
					const auto *dataIn = input + i * 8;
					auto *dataOut = output + i * 8;

					std::uint32_t dat[2];
					Detail::Tea::Uint8ArrToUint32Arr<BitEndian>(dat, dataIn);
					Encrypt8Impl(dat);
					Detail::Tea::Uint32ArrToUint8Arr<BitEndian>(dataOut, dat);
				}
			}

			/**
			 * @brief 对单个 64 位字对执行 TEA 轮函数。
			 * @param[in,out] data 两个 32 位字的数组（输入明文，输出密文）。
			 */
			void Encrypt8Impl(std::uint32_t data[2]) const
			{
				std::uint32_t v0 = data[0];
				std::uint32_t v1 = data[1];
				std::uint32_t sum = 0;
				const auto [k0, k1, k2, k3] = key_.Data;

				for (std::size_t i = 0; i < Cycles; i++)
				{
					v0 += (((v1 << 4) ^ (v1 >> 5)) + v1) ^ (sum + key_[sum & 3]);
					sum += Delta;
					v1 += (((v0 << 4) ^ (v0 >> 5)) + v0) ^ (sum + key_[(sum >> 11) & 3]);
				}

				data[0] = v0;
				data[1] = v1;
			}

			/**
			 * @brief 构造加密器。
			 * @param[in] key 算法密钥。
			 */
			explicit Encryptor(KeyType key) : key_(key) {}

			/**
			 * @brief 加密多个 64 位块。
			 * @param[in] input 明文（长度为 8 的倍数）。
			 * @param[in] size 输入字节数。
			 * @param[out] output 密文缓冲。
			 * @return 写入字节数。
			 */
			std::size_t TransformCore(const std::uint8_t *input, std::size_t size, std::uint8_t *output) const
			{
				const auto n = size / this->InputBlockSize;
				Encrypt8(input, output, n);

				return n * this->OutputBlockSize;
			}
		};

		/** @brief TEA 解密变换（64 位块）。 */
		class Decryptor : public ITransform<Decryptor, 8, 8, true, true>
		{
			KeyType key_{};

			void decrypt8(const std::uint8_t *input, std::uint8_t *output, const std::size_t round) const
			{
				for (std::size_t i = 0; i < round; ++i)
				{
					const auto *dataIn = input + i * 8;
					auto *dataOut = output + i * 8;

					std::uint32_t dat[2];
					Detail::Tea::Uint8ArrToUint32Arr<BitEndian>(dat, dataIn);
					decrypt8Impl(dat);
					Detail::Tea::Uint32ArrToUint8Arr<BitEndian>(dataOut, dat);
				}
			}

			void decrypt8Impl(std::uint32_t data[2]) const
			{
				std::uint32_t v0 = data[0];
				std::uint32_t v1 = data[1];
				std::uint32_t sum = Delta * Cycles;

				for (std::size_t i = 0; i < Cycles; i++)
				{
					v1 -= (((v0 << 4) ^ (v0 >> 5)) + v0) ^ (sum + key_[(sum >> 11) & 3]);
					sum -= Delta;
					v0 -= (((v1 << 4) ^ (v1 >> 5)) + v1) ^ (sum + key_[sum & 3]);
				}
				data[0] = v0;
				data[1] = v1;
			}

		public:
			/**
			 * @brief 构造解密器。
			 * @param[in] key 算法密钥。
			 */
			explicit Decryptor(KeyType key) : key_(key) {}

			/**
			 * @brief 解密多个 64 位块。
			 * @param[in] input 密文（长度为 8 的倍数）。
			 * @param[in] size 输入字节数。
			 * @param[out] output 明文缓冲。
			 * @return 写入字节数。
			 */
			std::size_t TransformCore(const std::uint8_t *input, std::size_t size, std::uint8_t *output) const
			{
				const auto n = size / this->InputBlockSize;
				decrypt8(input, output, n);

				return this->OutputBlockSize * n;
			}
		};

		KeyType Key{}; ///< 当前算法实例使用的密钥。

		/** @return 使用 @c Key 的加密器。 */
		Encryptor CreateEncryptor() const { return Encryptor(Key); }
		/** @return 使用 @c Key 的解密器。 */
		Decryptor CreateDecryptor() const { return Decryptor(Key); }
	};
}
