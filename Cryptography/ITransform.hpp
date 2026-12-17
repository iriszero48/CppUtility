#pragma once

/**
 * @file ITransform.hpp
 * @brief 变换接口。
 */

#include "Exception.hpp"

/**
 * @namespace CuCrypto
 * @brief 哈希、对称加密与多种二进制/文本编码。
 */
namespace CuCrypto
{
	/**
	 * @brief 块变换（加密轮函数）CRTP 接口。
	 * @tparam T 派生变换器类型。
	 * @tparam InputBlockSize_ 输入块大小（字节）。
	 * @tparam OutputBlockSize_ 输出块大小（字节）。
	 * @tparam CanReuseTransform_ 是否可在一次 @c Transform 后重复调用。
	 * @tparam CanTransformMultipleBlocks_ 是否允许单次处理多块。
	 */
	template <typename T, std::size_t InputBlockSize_, std::size_t OutputBlockSize_, bool CanReuseTransform_, bool CanTransformMultipleBlocks_>
	class ITransform
	{
		bool transformed = false;

	public:
		/** @brief 输入块大小（字节）。 */
		static constexpr std::size_t InputBlockSize = InputBlockSize_;
		/** @brief 输出块大小（字节）。 */
		static constexpr std::size_t OutputBlockSize = OutputBlockSize_;
		/** @brief 是否可重复使用该变换器实例。 */
		static constexpr bool CanReuseTransform = CanReuseTransform_;
		/** @brief 是否允许多块一次变换。 */
		static constexpr bool CanTransformMultipleBlocks = CanTransformMultipleBlocks_;

		/**
		 * @brief 子类实现：执行块变换。
		 * @param[in] input 输入数据。
		 * @param[in] size 输入字节数（须为 @c InputBlockSize 的整数倍）。
		 * @param[out] output 输出缓冲（容量足够）。
		 * @return 写入输出的字节数。
		 */
		std::size_t TransformCore(const std::uint8_t *input, const std::size_t size, std::uint8_t *output)
		{
			return static_cast<T *>(this)->TransformCore(input, size, output);
		}

		/**
		 * @brief 带校验的块变换。
		 * @param[in] input 输入数据。
		 * @param[in] size 输入字节数。
		 * @param[out] output 输出缓冲。
		 * @return 写入输出的字节数。
		 */
		std::size_t Transform(const std::uint8_t *input, const std::size_t size, std::uint8_t *output)
		{
			if (!CanReuseTransform && transformed)
				throw CuCrypto_MakeExcept("!CanReuseTransform && transformed");

			if (size % InputBlockSize != 0)
				throw CuCrypto_MakeExcept("size % InputBlockSize != 0");

			if (!CanTransformMultipleBlocks && size > InputBlockSize)
				throw CuCrypto_MakeExcept("!CanTransformMultipleBlocks && size > InputBlockSize");

			const auto ret = TransformCore(input, size, output);
			transformed = true;
			return ret;
		}

		/**
		 * @brief 子类可覆盖：根据输入长度计算输出长度。
		 * @param[in] size 输入字节数。
		 * @return 输出字节数；非法大小时返回空。
		 */
		std::optional<std::size_t> GetOutputSizeCore(const std::size_t size)
		{
			return size;
		}

		/**
		 * @brief 根据输入长度计算输出长度。
		 * @param[in] size 输入字节数。
		 * @return 合法时返回输出字节数，否则 @c std::nullopt 。
		 */
		std::optional<std::size_t> GetOutputSize(const std::size_t size)
		{
			if (size % InputBlockSize != 0)
				return {};

			if (!CanTransformMultipleBlocks && size > InputBlockSize)
				return {};

			return GetOutputSizeCore(size);
		}

		/**
		 * @brief 变换字符串内容（按字节）。
		 * @param[in] input 输入字符串。
		 * @return 变换后的字符串。
		 */
		std::string Transform(const std::string &input)
		{
			std::string buf(GetOutputSize(input.length()).value(), 0);
			TransformCore(reinterpret_cast<const std::uint8_t *>(input.data()), input.length(), reinterpret_cast<std::uint8_t *>(buf.data()));
			return buf;
		}
	};
}