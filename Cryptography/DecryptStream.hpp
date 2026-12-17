#pragma once

/**
 * @file DecryptStream.hpp
 * @brief 解密输入流。
 */

#include "IStream.hpp"
#include "Exception.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

/**
 * @namespace CuCrypto
 * @brief 哈希、对称加密与多种二进制/文本编码。
 */
namespace CuCrypto
{
	template <typename T>
	/** @brief 从流读取并解密。 */
		class DecryptStream : public IStream<DecryptStream<T>>
	{
		std::vector<std::uint8_t> buffer_{};
		std::vector<std::uint8_t> plaintext_{};
		std::size_t readPos_ = 0;
		T transform_;
		bool paddingStripped_ = false;

	public:
		/**
		 * @brief 构造解密流过滤器。
		 * @param[in] transform 块变换器（如 TEA/RC4 解密器）。
		 */
		explicit DecryptStream(T transform) : transform_(std::move(transform)) {}

		/**
		 * @brief 写入密文并增量产生明文到内部缓冲。
		 * @param[in] data 密文字节。
		 * @param[in] size 字节长度。
		 */
		void WriteCore(const std::uint8_t *data, const std::size_t size)
		{
			if (this->Finished)
				throw CuCrypto_MakeExcept("finished");

			buffer_.insert(buffer_.end(), data, data + size);
			processBuffered(false);
		}

		/**
		 * @brief 当前可读明文字节数。
		 * @return 尚未通过 @c Read 取走的明文长度。
		 */
		std::size_t GetBufferCiphertextLength() const
		{
			return plaintext_.size() - readPos_;
		}

		/**
		 * @brief 从内部明文缓冲读取。
		 * @param[out] data 输出缓冲。
		 * @param[in] size 最多读取字节数。
		 * @return 实际读取字节数。
		 */
		std::size_t ReadCore(std::uint8_t *data, const std::size_t size)
		{
			if (this->Finished)
				processBuffered(true);

			const auto available = GetBufferCiphertextLength();
			const auto n = std::min(size, available);
			if (n == 0)
				return 0;
			std::copy_n(plaintext_.data() + readPos_, n, data);
			readPos_ += n;
			return n;
		}

	private:
		void appendPlain(const std::uint8_t *data, const std::size_t size)
		{
			plaintext_.insert(plaintext_.end(), data, data + size);
		}

		void stripPadding()
		{
			if (paddingStripped_ || this->Padding == PaddingMode::None || plaintext_.empty())
			{
				paddingStripped_ = true;
				return;
			}

			const auto pad = plaintext_.back();
			if (pad == 0 || pad > plaintext_.size())
				throw CuCrypto_MakeExcept("invalid padding");

			if (this->Padding == PaddingMode::PKCS7 || this->Padding == PaddingMode::ANSIX923 || this->Padding == PaddingMode::ISO10126)
			{
				for (std::size_t i = 0; i < pad; ++i)
				{
					if (this->Padding == PaddingMode::PKCS7 && plaintext_[plaintext_.size() - 1 - i] != pad)
						throw CuCrypto_MakeExcept("invalid PKCS7 padding");
				}
				plaintext_.resize(plaintext_.size() - pad);
			}
			else if (this->Padding == PaddingMode::Zeros)
			{
				while (!plaintext_.empty() && plaintext_.back() == 0)
					plaintext_.pop_back();
			}
			paddingStripped_ = true;
		}

		void processBlocks()
		{
			if (this->Cipher == CipherMode::None || this->Cipher == CipherMode::ECB)
			{
				while (buffer_.size() >= T::InputBlockSize)
				{
					std::uint8_t out[T::OutputBlockSize];
					transform_.Transform(buffer_.data(), T::InputBlockSize, out);
					appendPlain(out, T::OutputBlockSize);
					buffer_.erase(buffer_.begin(), buffer_.begin() + static_cast<std::ptrdiff_t>(T::InputBlockSize));
				}
			}
			else if (this->Cipher == CipherMode::CBC)
			{
				if (T::InputBlockSize != T::OutputBlockSize)
					throw CuCrypto_MakeExcept("T::InputBlockSize != T::OutputBlockSize");
				if (this->IV.size() != T::InputBlockSize)
					throw CuCrypto_MakeExcept("IV.size() != T::InputBlockSize");

				while (buffer_.size() >= T::InputBlockSize)
				{
					std::uint8_t cipherBlock[T::InputBlockSize]{};
					std::copy_n(buffer_.data(), T::InputBlockSize, cipherBlock);

					std::uint8_t out[T::OutputBlockSize];
					transform_.Transform(cipherBlock, T::InputBlockSize, out);
					for (std::size_t i = 0; i < T::OutputBlockSize; ++i)
						out[i] ^= this->IV[i];

					appendPlain(out, T::OutputBlockSize);
					this->IV.assign(cipherBlock, cipherBlock + T::InputBlockSize);
					buffer_.erase(buffer_.begin(), buffer_.begin() + static_cast<std::ptrdiff_t>(T::InputBlockSize));
				}
			}
			else if (this->Cipher == CipherMode::CFB)
			{
				if (T::InputBlockSize != T::OutputBlockSize)
					throw CuCrypto_MakeExcept("T::InputBlockSize != T::OutputBlockSize");
				if (this->IV.size() != T::InputBlockSize)
					throw CuCrypto_MakeExcept("IV.size() != T::InputBlockSize");

				while (buffer_.size() >= T::OutputBlockSize)
				{
					std::uint8_t keystream[T::OutputBlockSize];
					transform_.Transform(this->IV.data(), T::InputBlockSize, keystream);

					std::uint8_t cipherBlock[T::OutputBlockSize]{};
					std::copy_n(buffer_.data(), T::OutputBlockSize, cipherBlock);

					std::uint8_t out[T::OutputBlockSize]{};
					for (std::size_t i = 0; i < T::OutputBlockSize; ++i)
						out[i] = static_cast<std::uint8_t>(cipherBlock[i] ^ keystream[i]);

					appendPlain(out, T::OutputBlockSize);
					this->IV.assign(cipherBlock, cipherBlock + T::OutputBlockSize);
					buffer_.erase(buffer_.begin(), buffer_.begin() + static_cast<std::ptrdiff_t>(T::OutputBlockSize));
				}
			}
			else if (this->Cipher == CipherMode::OFB)
			{
				if (T::InputBlockSize != T::OutputBlockSize)
					throw CuCrypto_MakeExcept("T::InputBlockSize != T::OutputBlockSize");
				if (this->IV.size() != T::InputBlockSize)
					throw CuCrypto_MakeExcept("IV.size() != T::InputBlockSize");

				while (buffer_.size() >= T::OutputBlockSize)
				{
					std::uint8_t keystream[T::OutputBlockSize];
					transform_.Transform(this->IV.data(), T::InputBlockSize, keystream);
					this->IV.assign(keystream, keystream + T::OutputBlockSize);

					std::uint8_t out[T::OutputBlockSize]{};
					for (std::size_t i = 0; i < T::OutputBlockSize; ++i)
						out[i] = static_cast<std::uint8_t>(buffer_[i] ^ keystream[i]);

					appendPlain(out, T::OutputBlockSize);
					buffer_.erase(buffer_.begin(), buffer_.begin() + static_cast<std::ptrdiff_t>(T::OutputBlockSize));
				}
			}
		}

		void processBuffered(const bool flush)
		{
			if (this->Cipher == CipherMode::None && !transform_.CanReuseTransform)
			{
				if (!flush || buffer_.empty())
					return;
				const auto len = transform_.GetOutputSize(buffer_.size()).value();
				std::vector<std::uint8_t> outBuf(len);
				transform_.Transform(buffer_.data(), buffer_.size(), outBuf.data());
				appendPlain(outBuf.data(), len);
				buffer_.clear();
				stripPadding();
				return;
			}

			processBlocks();
			if (flush)
			{
				if (!buffer_.empty())
					throw CuCrypto_MakeExcept("DecryptStream flush left residual bytes");
				stripPadding();
			}
		}
	};
}
