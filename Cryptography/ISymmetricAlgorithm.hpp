#pragma once

/**
 * @file ISymmetricAlgorithm.hpp
 * @brief 对称加密算法接口。
 */

namespace CuCrypto
{
	template <typename T>
	class ISymmetricAlgorithm
	{
	public:
		decltype(auto) CreateEncryptor()
		{
			return static_cast<T *>(this)->CreateEncryptor();
		}

		decltype(auto) CreateDecryptor()
		{
			return static_cast<T *>(this)->CreateDecryptor();
		}
	};
}
