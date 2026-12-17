#pragma once

/**
 * @file EncryptStream.hpp
 * @brief 加密输出流。
 */

#include "IStream.hpp"
#include "Exception.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <random>
#include <vector>

/**
 * @namespace CuCrypto
 * @brief 哈希、对称加密与多种二进制/文本编码。
 */
namespace CuCrypto
{
	template <typename T>
	/** @brief 对流进行块加密写入。 */
		class EncryptStream : public IStream<EncryptStream<T>>
	{
		std::vector<std::uint8_t> buffer_{};
		std::vector<std::uint8_t> ciphertext_{};
		std::size_t readPos_ = 0;
		T transform_;

	public:
		/**
		 * @brief 构造加密流过滤器。
		 * @param[in] transform 块变换器（如 TEA/RC4 加密器）。
		 */
		explicit EncryptStream(T transform) : transform_(std::move(transform)) {}

		/**
		 * @brief 写入明文并增量产生密文到内部缓冲。
		 * @param[in] data 明文字节。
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
		 * @brief 当前可读密文字节数。
		 * @return 尚未通过 @c Read 取走的密文长度。
		 */
		std::size_t GetBufferCiphertextLength() const
		{
			return ciphertext_.size() - readPos_;
		}

		/**
		 * @brief 从内部密文缓冲读取。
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
			std::copy_n(ciphertext_.data() + readPos_, n, data);
			readPos_ += n;
			return n;
		}

	private:
		void appendCipher(const std::uint8_t *data, const std::size_t size)
		{
			ciphertext_.insert(ciphertext_.end(), data, data + size);
		}

		void processBlocks()
		{
			if (this->Cipher == CipherMode::None || this->Cipher == CipherMode::ECB)
			{
				while (buffer_.size() >= T::InputBlockSize)
				{
					std::uint8_t out[T::OutputBlockSize];
					transform_.Transform(buffer_.data(), T::InputBlockSize, out);
					appendCipher(out, T::OutputBlockSize);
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
					std::uint8_t buf[T::InputBlockSize]{};
					std::copy_n(buffer_.data(), T::InputBlockSize, buf);
					for (std::size_t i = 0; i < T::InputBlockSize; ++i)
						buf[i] ^= this->IV[i];

					std::uint8_t out[T::OutputBlockSize];
					transform_.Transform(buf, T::InputBlockSize, out);
					appendCipher(out, T::OutputBlockSize);
					this->IV.assign(out, out + T::OutputBlockSize);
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
					std::uint8_t out[T::OutputBlockSize];
					transform_.Transform(this->IV.data(), T::InputBlockSize, out);

					std::uint8_t buf[T::OutputBlockSize]{};
					std::copy_n(buffer_.data(), T::OutputBlockSize, buf);
					for (std::size_t i = 0; i < T::OutputBlockSize; ++i)
						buf[i] ^= out[i];

					appendCipher(buf, T::OutputBlockSize);
					this->IV.assign(buf, buf + T::OutputBlockSize);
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
					std::uint8_t out[T::OutputBlockSize];
					transform_.Transform(this->IV.data(), T::InputBlockSize, out);
					this->IV.assign(out, out + T::OutputBlockSize);

					std::uint8_t buf[T::OutputBlockSize]{};
					std::copy_n(buffer_.data(), T::OutputBlockSize, buf);
					for (std::size_t i = 0; i < T::OutputBlockSize; ++i)
						buf[i] ^= out[i];

					appendCipher(buf, T::OutputBlockSize);
					buffer_.erase(buffer_.begin(), buffer_.begin() + static_cast<std::ptrdiff_t>(T::OutputBlockSize));
				}
			}
		}

		void processBuffered(const bool flush)
		{
			if (this->Cipher == CipherMode::None && !transform_.CanReuseTransform)
			{
				if (!flush)
					return;
				if (buffer_.empty())
					return;
				const auto pad = paddingData(buffer_.data(), buffer_.size(), this->Padding, T::InputBlockSize);
				const auto len = transform_.GetOutputSize(pad.size()).value();
				std::vector<std::uint8_t> outBuf(len);
				transform_.Transform(pad.data(), pad.size(), outBuf.data());
				appendCipher(outBuf.data(), len);
				buffer_.clear();
				return;
			}

			processBlocks();

			if (flush && !buffer_.empty())
			{
				const auto pad = paddingData(buffer_.data(), buffer_.size(), this->Padding, T::InputBlockSize);
				buffer_ = pad;
				processBlocks();
				if (!buffer_.empty() && this->Padding == PaddingMode::None)
				{
					// leave remainder unencrypted when no padding
				}
				else if (!buffer_.empty())
				{
					throw CuCrypto_MakeExcept("EncryptStream flush left residual bytes");
				}
			}
		}

		static std::vector<std::uint8_t> paddingData(const std::uint8_t *input, const std::size_t size, const PaddingMode padding, const std::size_t chunkSize)
		{
			std::vector<std::uint8_t> buf(input, input + size);
			if (padding == PaddingMode::None)
				return buf;

			const auto rem = size % chunkSize;
			const auto padSize = rem == 0 ? chunkSize : chunkSize - rem;
			switch (padding)
			{
			case PaddingMode::ANSIX923:
				for (std::size_t i = 0; i < padSize - 1; i++)
					buf.push_back(0);
				buf.push_back(static_cast<std::uint8_t>(padSize));
				return buf;

			case PaddingMode::ISO10126:
			{
				std::random_device rnd{};
				for (std::size_t i = 0; i < padSize - 1; i++)
					buf.push_back(static_cast<std::uint8_t>(rnd() % 256));
				buf.push_back(static_cast<std::uint8_t>(padSize));
				return buf;
			}

			case PaddingMode::PKCS7:
				for (std::size_t i = 0; i < padSize; i++)
					buf.push_back(static_cast<std::uint8_t>(padSize));
				return buf;

			case PaddingMode::Zeros:
				for (std::size_t i = 0; i < padSize; i++)
					buf.push_back(0);
				return buf;

			default:
				throw CuCrypto_MakeExcept("unknow PaddingMode");
			}
		}
	};
}
