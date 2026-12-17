#pragma once

/**
 * @file IEncoding.hpp
 * @brief 编码接口（Base64/Ascii85 等）。
 */

#include <string>
#include <vector>

/**
 * @namespace CuCrypto
 * @brief 哈希、对称加密与多种二进制/文本编码。
 */
namespace CuCrypto
{
	/**
	 * @brief 编码/解码算法 CRTP 接口。
	 * @tparam T 派生编码器类型。
	 */
	template <typename T>
	class IEncoding
	{
	public:
		/**
		 * @brief 子类实现：编码核心。
		 * @tparam SIt 源迭代器类型。
		 * @tparam DIt 目标迭代器类型。
		 * @param[in] begin 源区间起点。
		 * @param[in] end 源区间终点。
		 * @param[out] dest 输出起点。
		 */
		template <typename SIt, typename DIt>
		void EncodeCore(SIt begin, SIt end, DIt dest)
		{
			static_cast<T *>(this)->EncodeCore(begin, end, dest);
		}

		/**
		 * @brief 编码到输出迭代器。
		 * @tparam SIt 源迭代器类型。
		 * @tparam DIt 目标迭代器类型。
		 * @param[in] begin 源区间起点。
		 * @param[in] end 源区间终点。
		 * @param[out] dest 输出起点。
		 */
		template <typename SIt, typename DIt>
		void Encode(SIt begin, SIt end, DIt dest)
		{
			EncodeCore(begin, end, dest);
		}

		/**
		 * @brief 编码为 @c vector&lt;char&gt; 。
		 * @tparam It 源迭代器类型。
		 * @param[in] begin 源区间起点。
		 * @param[in] end 源区间终点。
		 * @return 编码后的字节容器。
		 */
		template <typename It>
		std::vector<char> Encode(It begin, It end)
		{
			std::vector<char> buf;
			Encode(begin, end, std::back_inserter(buf));
			return buf;
		}

		/**
		 * @brief 编码字符串视图（按字节）。
		 * @param[in] str 输入视图。
		 * @return 编码后的字符串。
		 */
		std::string Encode(const std::string_view &str)
		{
			std::string buf;
			Encode(str.begin(), str.end(), std::back_inserter(buf));
			return buf;
		}

		/**
		 * @brief 子类实现：解码核心。
		 * @tparam SIt 源迭代器类型。
		 * @tparam DIt 目标迭代器类型。
		 * @param[in] begin 编码数据起点。
		 * @param[in] end 编码数据终点。
		 * @param[out] dest 解码输出起点。
		 */
		template <typename SIt, typename DIt>
		void DecodeCore(SIt begin, SIt end, DIt dest)
		{
			static_cast<T *>(this)->DecodeCore(begin, end, dest);
		}

		/**
		 * @brief 解码到输出迭代器。
		 * @tparam SIt 源迭代器类型。
		 * @tparam DIt 目标迭代器类型。
		 * @param[in] begin 编码数据起点。
		 * @param[in] end 编码数据终点。
		 * @param[out] dest 解码输出起点。
		 */
		template <typename SIt, typename DIt>
		void Decode(SIt begin, SIt end, DIt dest)
		{
			DecodeCore(begin, end, dest);
		}

		/**
		 * @brief 解码为 @c vector&lt;char&gt; 。
		 * @tparam It 源迭代器类型。
		 * @param[in] begin 编码数据起点。
		 * @param[in] end 编码数据终点。
		 * @return 解码后的字节容器。
		 */
		template <typename It>
		std::vector<char> Decode(It begin, It end)
		{
			std::vector<char> buf;
			Decode(begin, end, std::back_inserter(buf));
			return buf;
		}

		/**
		 * @brief 解码字符串视图。
		 * @param[in] str 编码文本视图。
		 * @return 解码后的原始字节字符串。
		 */
		std::string Decode(const std::string_view &str)
		{
			std::string buf;
			Decode(str.begin(), str.end(), std::back_inserter(buf));
			return buf;
		}
	};
}