#pragma once

/**
 * @file ISymmetricAlgorithm.hpp
 * @brief 对称加密算法接口。
 */

/**
 * @namespace CuCrypto
 * @brief 哈希、对称加密与多种二进制/文本编码。
 */
namespace CuCrypto
{
	/**
	 * @brief 对称分组密码 CRTP 接口。
	 * @tparam T 派生算法类型。
	 */
	template <typename T>
	class ISymmetricAlgorithm
	{
	public:
		/**
		 * @brief 创建加密变换器。
		 * @return 与当前密钥绑定的加密器实例。
		 */
		decltype(auto) CreateEncryptor()
		{
			return static_cast<T *>(this)->CreateEncryptor();
		}

		/**
		 * @brief 创建解密变换器。
		 * @return 与当前密钥绑定的解密器实例。
		 */
		decltype(auto) CreateDecryptor()
		{
			return static_cast<T *>(this)->CreateDecryptor();
		}
	};
}
