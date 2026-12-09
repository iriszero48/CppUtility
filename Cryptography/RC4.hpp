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

namespace CuCrypto
{
	struct RC4Key
	{
		std::array<std::uint8_t, 256> KeyBuf{};
		std::uint8_t KeyLength = 0;

		RC4Key() = default;

		RC4Key(const std::uint8_t *key, const std::size_t keyLength)
		{
			if (keyLength == 0)
				throw CuCrypto_MakeExcept("RC4 empty key");
			KeyLength = static_cast<std::uint8_t>(keyLength > 256 ? 256 : keyLength);
			for (std::uint8_t i = 0; i < KeyLength; ++i)
				KeyBuf[i] = key[i];
		}
	};

	class RC4 : public ISymmetricAlgorithm<RC4>
	{
	public:
		class RC4Random
		{
			std::array<std::uint8_t, 256> s_{};
			std::array<std::uint8_t, 256> s0_{};
			std::int32_t i_ = 0;
			std::int32_t j_ = 0;

		public:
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

			std::uint8_t Next()
			{
				i_ = (i_ + 1) & 0xFF;
				j_ = (j_ + s_[i_]) & 0xFF;
				std::swap(s_[i_], s_[j_]);
				return s_[(s_[i_] + s_[j_]) & 0xFF];
			}

			void Reset()
			{
				s_ = s0_;
				i_ = 0;
				j_ = 0;
			}
		};

		class Encryptor : public ITransform<Encryptor, 1, 1, true, true>
		{
		private:
			RC4Random rnd_;

		public:
			explicit Encryptor(const RC4Key &key) : rnd_(key) {}

			std::size_t TransformCore(const std::uint8_t *input, std::size_t size, std::uint8_t *output)
			{
				for (std::size_t n = 0; n < size; ++n)
					output[n] = static_cast<std::uint8_t>(input[n] ^ rnd_.Next());
				return size;
			}
		};

		class Decryptor : public ITransform<Decryptor, 1, 1, true, true>
		{
		private:
			RC4Random rnd_;

		public:
			explicit Decryptor(const RC4Key &key) : rnd_(key) {}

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
		RC4(const std::uint8_t *keyBytes, const std::uint8_t keyLength) : key_(keyBytes, keyLength) {}

		Encryptor CreateEncryptor() const { return Encryptor(key_); }
		Decryptor CreateDecryptor() const { return Decryptor(key_); }
	};
}
