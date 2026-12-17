#pragma once

/**
 * @file XXTea.hpp
 * @brief XXTEA 对称加密。
 */

#include "Tea.hpp"
#include "Exception.hpp"

/**
 * @namespace CuCrypto
 * @brief 哈希、对称加密与多种二进制/文本编码。
 */
namespace CuCrypto
{
	namespace Detail::XXTea
	{
		template <CuBit::Endian BitEndian>
		void BSwapUint32Arr(std::uint32_t *v, const std::size_t n)
		{
			using namespace CuBit;

			if constexpr (BitEndian != Endian::Native)
			{
				std::transform(v, v + n, v, ByteSwap<std::uint32_t>);
			}
		}
	}

	template <CuBit::Endian BitEndian = CuBit::Endian::Little, std::uint32_t Delta = 0x9E3779B9>
	/** @brief XXTEA 对称算法模板。 */
	class XXTea : public ISymmetricAlgorithm<XXTea<BitEndian, Delta>>
	{
	public:
		/** @brief 密钥类型（与 TEA 相同布局）。 */
		using KeyType = TeaKey<BitEndian>;

		/** @brief XXTEA 加密变换（32 位字块，就地排列）。 */
		class Encryptor : public ITransform<Encryptor, 4, 4, false, true>
		{
			KeyType key_{};

		public:
			/**
			 * @brief 构造加密器。
			 * @param[in] key 算法密钥。 
			 */
			Encryptor(KeyType key) : key_(key) {}

#define CuCrypto__Mx (((z >> 5 ^ y << 2) + (y >> 3 ^ z << 4)) ^ ((sum ^ y) + (key_[(p & 3) ^ e] ^ z)))
			/**
			 * @brief 对 32 位字数组执行 XXTEA 加密（输入复制到输出后变换）。
			 * @param[in] input 明文（长度为 4 的倍数，至少 4 字节）。
			 * @param[in] size 输入字节数。
			 * @param[out] output 密文缓冲（容量 ≥ @p size ）。
			 * @return 变换的字节数。
			 */
			std::size_t TransformCore(const std::uint8_t *input, std::size_t size, std::uint8_t *output) const
			{
				const auto n = size / this->InputBlockSize;
				if (n == 0)
					throw CuCrypto_MakeExcept("XXTea encrypt: empty or too-short input");
				std::copy_n(input, size, output);
				auto *v = reinterpret_cast<std::uint32_t *>(output);
				Detail::XXTea::BSwapUint32Arr<BitEndian>(v, n);

				auto rounds = 6 + 52 / n;
				std::uint32_t sum = 0;
				auto z = v[n - 1];
				do
				{
					sum += Delta;
					const auto e = (sum >> 2) & 3;
					std::uint32_t y;
					std::size_t p;
					for (p = 0; p < n - 1; p++)
					{
						y = v[p + 1];
						z = v[p] += CuCrypto__Mx;
					}
					y = v[0];
					z = v[n - 1] += CuCrypto__Mx;
				} while (--rounds);

				Detail::XXTea::BSwapUint32Arr<BitEndian>(v, n);

				return n * this->OutputBlockSize;
			}
		};

		/** @brief XXTEA 解密变换。 */
		class Decryptor : public ITransform<Decryptor, 4, 4, false, true>
		{
			KeyType key_{};

		public:
			/**
			 * @brief 构造解密器。
			 * @param[in] key 算法密钥。 
			 */
			Decryptor(KeyType key) : key_(key) {}

			/**
			 * @brief 对 32 位字数组执行 XXTEA 解密。
			 * @param[in] input 密文（长度为 4 的倍数，至少 4 字节）。
			 * @param[in] size 输入字节数。
			 * @param[out] output 明文缓冲。
			 * @return 变换的字节数。
			 */
			std::size_t TransformCore(const std::uint8_t *input, std::size_t size, std::uint8_t *output) const
			{
				const auto n = size / 4;
				if (n == 0)
					throw CuCrypto_MakeExcept("XXTea decrypt: empty or too-short input");
				std::copy_n(input, size, output);
				auto *v = reinterpret_cast<std::uint32_t *>(output);
				Detail::XXTea::BSwapUint32Arr<BitEndian>(v, n);

				auto rounds = 6 + 52 / n;
				auto sum = rounds * Delta;
				auto y = v[0];
				do
				{
					const auto e = (sum >> 2) & 3;
					std::uint32_t z;
					std::size_t p;
					for (p = n - 1; p > 0; p--)
					{
						z = v[p - 1];
						y = v[p] -= CuCrypto__Mx;
					}
					z = v[n - 1];
					y = v[0] -= CuCrypto__Mx;
					sum -= Delta;
				} while (--rounds);

				Detail::XXTea::BSwapUint32Arr<BitEndian>(v, n);

				return this->OutputBlockSize * n;
			}
#undef CuCrypto__Mx
		};

		KeyType Key{}; ///< 当前算法实例使用的密钥。

		/** @return 使用 @c Key 的加密器。 */
		Encryptor CreateEncryptor() const { return Encryptor(Key); }
		/** @return 使用 @c Key 的解密器。 */
		Decryptor CreateDecryptor() const { return Decryptor(Key); }
	};
}