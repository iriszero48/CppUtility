#pragma once

/**
 * @file Ascii85.hpp
 * @brief Ascii85 编解码。
 */

#include "Base85.hpp"

/**
 * @namespace CuCrypto
 * @brief 哈希、对称加密与多种二进制/文本编码。
 */
namespace CuCrypto
{
	namespace Detail::Ascii85
	{
		static constexpr std::array<char, 86> Table{
			R"(!"#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\]^_`abcdefghijklmnopqrstu)"};
	}

	/** @brief Ascii85 编解码（@c ReplaceZeros=true ）。 */
	using Ascii85 = Detail::Base85::Base85Base<Detail::Ascii85::Table, true>;
}