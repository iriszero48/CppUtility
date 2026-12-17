#pragma once

/**
 * @file IHash.hpp
 * @brief 哈希结果接口。
 */

#include "Utility.hpp"

/**
 * @namespace CuCrypto
 * @brief 哈希、对称加密与多种二进制/文本编码。
 */
namespace CuCrypto
{
	/**
	 * @brief 固定长度哈希摘要值包装。
	 * @tparam ValueType 底层摘要存储类型（字节数组或整型等）。
	 */
	template <typename ValueType>
	class Hash
	{
	public:
		/** @brief 与 @c ValueType 同义的摘要值类型别名。 */
		using HashValueType = ValueType;

		/** @brief 原始摘要字节/整数。 */
		HashValueType Data{};

		/**
		 * @brief 从摘要值拷贝构造。
		 * @param[in] val 摘要值。
		 */
		Hash(const HashValueType &val) : Data(val) {}
		/**
		 * @brief 从摘要值移动构造。
		 * @param[in] val 摘要值（移动源）。
		 */
		Hash(HashValueType &&val) : Data(std::move(val)) {}

		/**
		 * @brief 将摘要格式化为十六进制字符串写入 @p buf 。
		 * @param[out] buf 输出缓冲（由函数清空/覆盖语义取决于特化实现）。
		 */
		void ToString(std::string &buf) const;

		/**
		 * @brief 返回十六进制字符串副本。
		 * @return 小写十六进制摘要字符串。
		 */
		[[nodiscard]] std::string ToString() const
		{
			std::string buf{};
			ToString(buf);
			return buf;
		}

		/** @brief 隐式转换为十六进制字符串。 */
		operator std::string() const
		{
			return ToString();
		}

		/**
		 * @brief 与十六进制字符串比较。
		 * @param[in] hashStr 十六进制摘要字符串。
		 * @return 相等时为 @c true 。
		 */
		bool operator==(const std::string &hashStr) const;

		/**
		 * @brief 与十六进制字符串不等。
		 * @param[in] hashStr 十六进制摘要字符串。
		 * @return 不等时为 @c true 。
		 */
		bool operator!=(const std::string &hashStr) const
		{
			return !(*this == hashStr);
		}

		/**
		 * @brief 与另一摘要比较。
		 * @param[in] hash 另一摘要对象。
		 * @return 底层 @c Data 相等时为 @c true 。
		 */
		bool operator==(const Hash &hash) const;

		/**
		 * @brief 与另一摘要不等。
		 * @param[in] hash 另一摘要对象。
		 * @return 不等时为 @c true 。
		 */
		bool operator!=(const Hash &hash) const
		{
			return !(*this == hash);
		}
	};

#define CuCrypto__MakeU8ArrayHashImpl(type)                               \
	template <>                                                          \
	inline void Hash<type>::ToString(std::string &buf) const             \
	{                                                                    \
		Detail::Hash::Uint8ArrayToStringPaddingZero(Data, buf);          \
	}                                                                    \
                                                                         \
	template <>                                                          \
	inline bool Hash<type>::operator==(const std::string &hashStr) const \
	{                                                                    \
		return Detail::Hash::HashStrCmp(*this, hashStr);                 \
	}                                                                    \
                                                                         \
	template <>                                                          \
	inline bool Hash<type>::operator==(const Hash &hash) const           \
	{                                                                    \
		return Detail::Hash::ArrayCmp(Data, hash.Data);                  \
	}
}