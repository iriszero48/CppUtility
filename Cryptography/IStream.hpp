#pragma once

/**
 * @file IStream.hpp
 * @brief 加解密流接口。
 */

#include <cstddef>
#include <cstdint>
#include <vector>

namespace CuCrypto
{
	enum class CipherMode
	{
		None,
		ECB,
		CBC,
		CFB,
		OFB
	};

	enum class PaddingMode
	{
		None,
		PKCS7,
		Zeros,
		ANSIX923,
		ISO10126
	};

	template <typename T>
	class IStream
	{
	public:
		CipherMode Cipher = CipherMode::None;
		PaddingMode Padding = PaddingMode::None;
		std::vector<std::uint8_t> IV;
		bool Finished = false;

		T &SetIV(const std::uint8_t *iv, const std::size_t size)
		{
			IV.assign(iv, iv + size);
			return *static_cast<T *>(this);
		}

		T &SetCipher(const CipherMode cipher)
		{
			Cipher = cipher;
			return *static_cast<T *>(this);
		}

		T &SetPadding(const PaddingMode padding)
		{
			Padding = padding;
			return *static_cast<T *>(this);
		}

		T &Finish()
		{
			Finished = true;
			return *static_cast<T *>(this);
		}

		void WriteCore(const std::uint8_t *data, const std::size_t size)
		{
			static_cast<T *>(this)->WriteCore(data, size);
		}

		T &Write(const std::uint8_t *data, const std::size_t size)
		{
			WriteCore(data, size);
			return *static_cast<T *>(this);
		}

		std::size_t ReadCore(std::uint8_t *data, const std::size_t size)
		{
			return static_cast<T *>(this)->ReadCore(data, size);
		}

		std::size_t Read(std::uint8_t *data, const std::size_t size)
		{
			return ReadCore(data, size);
		}

		std::size_t GetBufferCiphertextLength() const
		{
			return static_cast<const T *>(this)->GetBufferCiphertextLength();
		}

		std::vector<std::uint8_t> Read()
		{
			std::vector<std::uint8_t> buf(GetBufferCiphertextLength());
			if (!buf.empty())
				Read(buf.data(), buf.size());
			return buf;
		}
	};
}
