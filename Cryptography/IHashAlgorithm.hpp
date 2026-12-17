#pragma once

/**
 * @file IHashAlgorithm.hpp
 * @brief 哈希算法接口。
 */

#include "IHash.hpp"
#include "Exception.hpp"

#include <fstream>

#ifdef __cpp_lib_span
#include <span>
#endif

/**
 * @namespace CuCrypto
 * @brief 哈希、对称加密与多种二进制/文本编码。
 */
namespace CuCrypto
{
	/**
	 * @brief 增量哈希算法 CRTP 接口。
	 * @tparam T 派生算法类型。
	 * @tparam Type 摘要底层值类型。
	 */
	template <typename T, typename Type>
	class IHashAlgorithm
	{
	public:
		/** @brief 摘要底层值类型。 */
		using HashValueType = Type;
		/** @brief 摘要包装类型 @c Hash&lt;HashValueType&gt; 。 */
		using HashType = Hash<HashValueType>;

		/**
		 * @brief 子类实现：追加原始字节。
		 * @param[in] buf 数据指针。
		 * @param[in] len 字节长度。
		 */
		void AppendCore(const std::uint8_t *buf, const std::size_t len)
		{
			static_cast<T *>(this)->AppendCore(buf, len);
		}

		/**
		 * @brief 追加内存块。
		 * @param[in] buf 数据指针。
		 * @param[in] len 字节长度。
		 * @return 用于链式调用的派生类引用。
		 */
		T &Append(const void *buf, const std::size_t len)
		{
			AppendCore(static_cast<const std::uint8_t *>(buf), len);
			return *static_cast<T *>(this);
		}

#ifdef __cpp_lib_span
		/**
		 * @brief 追加 @c std::span 覆盖的字节。
		 * @tparam Dt span 元素类型。
		 * @tparam S span 固定长度，或 @c std::dynamic_extent 。
		 * @param[in] data 输入字节视图。
		 * @return 用于链式调用的派生类引用。
		 */
		template <typename Dt, size_t S>
		T &Append(const std::span<Dt, S> &data)
		{
			return Append(data.data(), data.size_bytes());
		}
#endif

		/**
		 * @brief 追加流中全部数据。
		 * @param[in] stream 已打开的二进制输入流。
		 * @return 用于链式调用的派生类引用。
		 */
		T &Append(std::istream &stream)
		{
			if (!stream)
				throw CuCrypto_MakeExcept("bad stream");

			while (!stream.eof())
			{
				char buf[4096]{0};
				stream.read(buf, 4096);
				const auto count = stream.gcount();
				Append(reinterpret_cast<const uint8_t *>(buf), count);
			}

			return *static_cast<T *>(this);
		}

		/**
		 * @brief 追加字符串视图（按字节，不含结尾空字符）。
		 * @tparam Ch 字符类型。
		 * @param[in] str 输入视图。
		 * @return 用于链式调用的派生类引用。
		 */
		template <typename Ch>
		T &Append(const std::basic_string_view<Ch> &str)
		{
			return Append(str.data(), str.length());
		}

		/**
		 * @brief 追加字符串（按字节，不含 @c std::string 结尾空字符）。
		 * @tparam Ch 字符类型。
		 * @param[in] str 输入字符串。
		 * @return 用于链式调用的派生类引用。
		 */
		template <typename Ch>
		T &Append(const std::basic_string<Ch> &str)
		{
			return Append(str.data(), str.length());
		}

		/**
		 * @brief 追加 C 风格字符数组（长度为 @c S-1 ，不含结尾 @c '\\0' ）。
		 * @tparam Ch 字符类型。
		 * @tparam S 数组大小（含结尾空字符）。
		 * @param[in] str 字符数组。
		 * @return 用于链式调用的派生类引用。
		 */
		template <typename Ch, std::size_t S, std::enable_if_t<CuStr::IsCharV<Ch>, bool> = false>
		T &Append(const Ch (&str)[S])
		{
			return Append(str, S - 1);
		}

		/**
		 * @brief 追加定长原始字节数组。
		 * @tparam Dt 元素类型（非字符）。
		 * @tparam S 元素个数。
		 * @param[in] data 数组。
		 * @return 用于链式调用的派生类引用。
		 */
		template <typename Dt, std::size_t S, std::enable_if_t<!CuStr::IsCharV<Dt>, bool> = false>
		T &Append(const Dt (&data)[S])
		{
			return Append(data, S);
		}

		/**
		 * @brief 以二进制方式读取文件并追加全部内容。
		 * @param[in] str 文件路径。
		 * @return 用于链式调用的派生类引用。
		 */
		T &Append(const std::filesystem::path &str)
		{
			std::ifstream fs(str, std::ios::in | std::ios::binary);
			Append(fs);
			fs.close();
			return *static_cast<T *>(this);
		}

		/**
		 * @brief 完成计算并返回摘要。
		 * @return 当前状态的摘要包装对象。
		 */
		HashType Digest()
		{
			return static_cast<T *>(this)->Digest();
		}
	};
}
