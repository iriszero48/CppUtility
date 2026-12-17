#pragma once

/**
 * @file RC4.hpp
 * @brief RC4 流密码。
 */

#include "ISymmetricAlgorithm.hpp"
#include "ITransform.hpp"
#include "Exception.hpp"

#include <array>
#include <cstdint>

/**
 * @namespace CuCrypto
 * @brief 哈希、对称加密与多种二进制/文本编码。
 */
namespace CuCrypto
{
	/** @brief RC4 密钥材料（最多 256 字节）。 */
	struct RC4Key
	{
		std::array<std::uint8_t, 256> KeyBuf{}; ///< 密钥字节缓冲。
		std::uint8_t KeyLength = 0;             ///< 有效密钥长度。

		/** @brief 默认构造空密钥。 */
		RC4Key() = default;

		/**
		 * @brief 从字节序列构造密钥（超长时截断为 256 字节）。
		 * @param[in] key 密钥首地址。
		 * @param[in] keyLength 密钥长度（字节，须 &gt; 0）。
		 */
		RC4Key(const std::uint8_t *key, const std::size_t keyLength)
		{
			if (keyLength == 0)
				throw CuCrypto_MakeExcept("RC4 empty key");
			KeyLength = static_cast<std::uint8_t>(keyLength > 256 ? 256 : keyLength);
			for (std::uint8_t i = 0; i < KeyLength; ++i)
				KeyBuf[i] = key[i];
		}
	};

	/** @brief RC4 流密码实现。 */
	class RC4 : public ISymmetricAlgorithm<RC4>
	{
	public:
		/** @brief KSA/PRGA 伪随机字节生成器（加密与解密共用）。 */
		class RC4Random
		{
			std::array<std::uint8_t, 256> s_{};
			std::array<std::uint8_t, 256> s0_{};
			std::int32_t i_ = 0;
			std::int32_t j_ = 0;

		public:
			/**
			 * @brief 使用密钥执行 KSA 并进入可输出状态。
			 * @param[in] key RC4 密钥。
			 */
			explicit RC4Random(const RC4Key &key)
			{
				for (int n = 0; n < 256; ++n)
					s0_[n] = static_cast<std::uint8_t>(n);

				int k = 0;
				for (int n = 0; n < 256; ++n)
				{
					k = (k + s0_[n] + key.KeyBuf[n % key.KeyLength]) & 0xFF;
					std::swap(s0_[n], s0_[k]);
				}
				Reset();
			}

			/**
			 * @brief 生成下一个密钥流字节。
			 * @return 0–255 伪随机字节。
			 */
			std::uint8_t Next()
			{
				i_ = (i_ + 1) & 0xFF;
				j_ = (j_ + s_[i_]) & 0xFF;
				std::swap(s_[i_], s_[j_]);
				return s_[(s_[i_] + s_[j_]) & 0xFF];
			}

			/** @brief 将 PRGA 状态重置为 KSA 结束时的排列。 */
			void Reset()
			{
				s_ = s0_;
				i_ = 0;
				j_ = 0;
			}
		};

		/** @brief RC4 加密变换（按字节与密钥流异或）。 */
		class Encryptor : public ITransform<Encryptor, 1, 1, true, true>
		{
		private:
			RC4Random rnd_;

		public:
			/**
			 * @brief 构造与密钥绑定的加密器。
			 * @param[in] key RC4 密钥。
			 */
			explicit Encryptor(const RC4Key &key) : rnd_(key) {}

			/**
			 * @brief 加密（异或）任意长度数据。
			 * @param[in] input 明文。
			 * @param[in] size 字节长度。
			 * @param[out] output 与 @p input 等长的密文缓冲。
			 * @return 写入 @p output 的字节数（等于 @p size ）。
			 */
			std::size_t TransformCore(const std::uint8_t *input, std::size_t size, std::uint8_t *output)
			{
				for (std::size_t n = 0; n < size; ++n)
					output[n] = static_cast<std::uint8_t>(input[n] ^ rnd_.Next());
				return size;
			}
		};

		/** @brief RC4 解密变换（与加密相同，按字节异或）。 */
		class Decryptor : public ITransform<Decryptor, 1, 1, true, true>
		{
		private:
			RC4Random rnd_;

		public:
			/**
			 * @brief 构造与密钥绑定的解密器。
			 * @param[in] key RC4 密钥。
			 */
			explicit Decryptor(const RC4Key &key) : rnd_(key) {}

			/**
			 * @brief 解密（异或）任意长度数据。
			 * @param[in] input 密文。
			 * @param[in] size 字节长度。
			 * @param[out] output 与 @p input 等长的明文缓冲。
			 * @return 写入 @p output 的字节数（等于 @p size ）。
			 */
			std::size_t TransformCore(const std::uint8_t *input, std::size_t size, std::uint8_t *output)
			{
				for (std::size_t n = 0; n < size; ++n)
					output[n] = static_cast<std::uint8_t>(input[n] ^ rnd_.Next());
				return size;
			}
		};

	private:
		RC4Key key_{};

	public:
		RC4() = delete;

		/**
		 * @brief 从密钥字节构造 RC4 实例。
		 * @param[in] keyBytes 密钥首地址。
		 * @param[in] keyLength 密钥长度（字节）。
		 */
		RC4(const std::uint8_t *keyBytes, const std::uint8_t keyLength) : key_(keyBytes, keyLength) {}

		/** @return 与当前密钥绑定的加密器。 */
		Encryptor CreateEncryptor() const { return Encryptor(key_); }
		/** @return 与当前密钥绑定的解密器。 */
		Decryptor CreateDecryptor() const { return Decryptor(key_); }
	};
}