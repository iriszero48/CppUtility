#pragma once

/**
 * @file XTea.hpp
 * @brief XTEA 对称加密。
 */

#include "Tea.hpp"

/**
 * @namespace CuCrypto
 * @brief 哈希、对称加密与多种二进制/文本编码。
 */
namespace CuCrypto
{
	template <std::uint32_t Cycles = 32, CuBit::Endian BitEndian = CuBit::Endian::Little, std::uint32_t Delta = 0x9E3779B9>
	/** @brief XTEA 对称算法模板。 */
	class XTea : public ISymmetricAlgorithm<XTea<Cycles, BitEndian, Delta>>
	{
	public:
		/** @brief 密钥类型（与 TEA 相同布局）。 */
		using KeyType = TeaKey<BitEndian>;

		/** @brief XTEA 加密变换（64 位块）。 */
		class Encryptor : public ITransform<Encryptor, 8, 8, true, true>
		{
			KeyType key_{};

			void encrypt8(const std::uint8_t *input, std::uint8_t *output, const std::size_t round) const
			{
				for (std::size_t i = 0; i < round; ++i)
				{
					const auto *dataIn = input + i * 8;
					auto *dataOut = output + i * 8;

					std::uint32_t dat[2];
					Detail::Tea::Uint8ArrToUint32Arr<BitEndian>(dat, dataIn);
					encrypt8Impl(dat);
					Detail::Tea::Uint32ArrToUint8Arr<BitEndian>(dataOut, dat);
				}
			}

			void encrypt8Impl(std::uint32_t data[2]) const
			{
				std::uint32_t v0 = data[0];
				std::uint32_t v1 = data[1];
				std::uint32_t sum = 0;
				const auto &[k0, k1, k2, k3] = key_.Data;

				for (std::uint32_t i = 0; i < Cycles; i++)
				{
					sum += Delta;
					v0 += ((v1 << 4) + k0) ^ (v1 + sum) ^ ((v1 >> 5) + k1);
					v1 += ((v0 << 4) + k2) ^ (v0 + sum) ^ ((v0 >> 5) + k3);
				}

				data[0] = v0;
				data[1] = v1;
			}

		public:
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
				encrypt8(input, output, n);

				return n * this->OutputBlockSize;
			}
		};

		/** @brief XTEA 解密变换（64 位块）。 */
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
				std::uint32_t sum = (Delta * Cycles) & static_cast<std::uint32_t>(-1);
				const auto &[k0, k1, k2, k3] = key_.Data;

				for (std::uint32_t i = 0; i < Cycles; i++)
				{
					v1 -= ((v0 << 4) + k2) ^ (v0 + sum) ^ ((v0 >> 5) + k3);
					v0 -= ((v1 << 4) + k0) ^ (v1 + sum) ^ ((v1 >> 5) + k1);
					sum -= Delta;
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
