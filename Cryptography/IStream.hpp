#pragma once

/**
 * @file IStream.hpp
 * @brief 加解密流接口。
 */

#include <cstddef>
#include <cstdint>
#include <vector>

/**
 * @namespace CuCrypto
 * @brief 哈希、对称加密与多种二进制/文本编码。
 */
namespace CuCrypto
{
	/** @brief 分组密码工作模式。 */
	enum class CipherMode
	{
		None, ///< 无分组链接，按块直接变换。
		ECB,  ///< 电子密码本模式。
		CBC,  ///< 密码分组链接模式。
		CFB,  ///< 密文反馈模式。
		OFB   ///< 输出反馈模式。
	};

	/** @brief 填充模式。 */
	enum class PaddingMode
	{
		None,     ///< 不填充。
		PKCS7,    ///< PKCS#7 填充。
		Zeros,    ///< 零字节填充。
		ANSIX923, ///< ANSI X9.23 填充。
		ISO10126  ///< ISO 10126 填充（随机字节 + 长度）。
	};

	/**
	 * @brief 流式加解密包装（读/写侧过滤器）。
	 * @tparam T 派生流类型（如 @c EncryptStream / @c DecryptStream ）。
	 */
	template <typename T>
	class IStream
	{
	public:
		/** @brief 工作模式（由调用方写入）。 */
		CipherMode Cipher = CipherMode::None;
		/** @brief 填充方式（由调用方写入）。 */
		PaddingMode Padding = PaddingMode::None;
		/** @brief 初始化向量（由调用方写入）。 */
		std::vector<std::uint8_t> IV;
		/** @brief 是否已结束变换（读写侧更新）。 */
		bool Finished = false;

		/**
		 * @brief 设置初始化向量。
		 * @param[in] iv IV 字节指针。
		 * @param[in] size IV 长度（字节）。
		 * @return 用于链式调用的派生类引用。
		 */
		T &SetIV(const std::uint8_t *iv, const std::size_t size)
		{
			IV.assign(iv, iv + size);
			return *static_cast<T *>(this);
		}

		/**
		 * @brief 设置分组密码工作模式。
		 * @param[in] cipher 工作模式。
		 * @return 用于链式调用的派生类引用。
		 */
		T &SetCipher(const CipherMode cipher)
		{
			Cipher = cipher;
			return *static_cast<T *>(this);
		}

		/**
		 * @brief 设置填充方式。
		 * @param[in] padding 填充模式。
		 * @return 用于链式调用的派生类引用。
		 */
		T &SetPadding(const PaddingMode padding)
		{
			Padding = padding;
			return *static_cast<T *>(this);
		}

		/**
		 * @brief 标记写入/读取结束并冲刷缓冲。
		 * @return 用于链式调用的派生类引用。
		 */
		T &Finish()
		{
			Finished = true;
			return *static_cast<T *>(this);
		}

		/**
		 * @brief 子类实现：写入明文/密文并更新内部缓冲。
		 * @param[in] data 输入字节。
		 * @param[in] size 字节长度。
		 */
		void WriteCore(const std::uint8_t *data, const std::size_t size)
		{
			static_cast<T *>(this)->WriteCore(data, size);
		}

		/**
		 * @brief 写入数据。
		 * @param[in] data 输入字节。
		 * @param[in] size 字节长度。
		 * @return 用于链式调用的派生类引用。
		 */
		T &Write(const std::uint8_t *data, const std::size_t size)
		{
			WriteCore(data, size);
			return *static_cast<T *>(this);
		}

		/**
		 * @brief 子类实现：从输出缓冲读取。
		 * @param[out] data 输出缓冲。
		 * @param[in] size 最多读取字节数。
		 * @return 实际读取字节数。
		 */
		std::size_t ReadCore(std::uint8_t *data, const std::size_t size)
		{
			return static_cast<T *>(this)->ReadCore(data, size);
		}

		/**
		 * @brief 从内部输出缓冲读取。
		 * @param[out] data 输出缓冲。
		 * @param[in] size 最多读取字节数。
		 * @return 实际读取字节数。
		 */
		std::size_t Read(std::uint8_t *data, const std::size_t size)
		{
			return ReadCore(data, size);
		}

		/**
		 * @brief 当前可读输出字节数。
		 * @return 未读输出长度（密文或明文，取决于流方向）。
		 */
		std::size_t GetBufferCiphertextLength() const
		{
			return static_cast<const T *>(this)->GetBufferCiphertextLength();
		}

		/**
		 * @brief 读取全部剩余输出到向量。
		 * @return 包含当前可读数据的向量。
		 */
		std::vector<std::uint8_t> Read()
		{
			std::vector<std::uint8_t> buf(GetBufferCiphertextLength());
			if (!buf.empty())
				Read(buf.data(), buf.size());
			return buf;
		}
	};
}