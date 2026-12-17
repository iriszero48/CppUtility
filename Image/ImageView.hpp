#pragma once

/**
 * @file ImageView.hpp
 * @brief 与 @c Image 同级的连续缓冲视图；及 ContinuousImageLike / DiscreteImageLike 。
 */

#include "Color.hpp"

#include <cstdint>
#include <type_traits>

namespace CuImg
{
	/**
	 * @brief 连续图/视图（只读观察）：PixelType、DataBytes、尺寸与 Linesize。
	 * @note Convert 等算法的源侧约束；@c Image / @c ImageView / @c ConstImageView 均应满足。
	 */
	template <typename V>
	concept ContinuousImageLike = requires(const V &cv) {
		typename V::PixelType;
		{ cv.DataBytes() } -> std::convertible_to<const std::uint8_t *>;
		{ cv.Width() } -> std::convertible_to<size_t>;
		{ cv.Height() } -> std::convertible_to<size_t>;
		{ cv.Linesize() } -> std::convertible_to<size_t>;
		{ cv.Empty() } -> std::convertible_to<bool>;
	};

	/**
	 * @brief 可写连续图/视图。
	 */
	template <typename V>
	concept MutableContinuousImageLike = ContinuousImageLike<V> && requires(V &v) {
		{ v.DataBytes() } -> std::convertible_to<std::uint8_t *>;
	};

	/**
	 * @brief 离散图/视图：PixelType + At + 尺寸（无 DataBytes）。
	 */
	template <typename V>
	concept DiscreteImageLike = requires(const V &cv, size_t r, size_t c) {
		typename V::PixelType;
		{ cv.Width() } -> std::convertible_to<size_t>;
		{ cv.Height() } -> std::convertible_to<size_t>;
		{ cv.Empty() } -> std::convertible_to<bool>;
		{ cv.At(r, c) } -> std::convertible_to<typename V::PixelType>;
	};

	/**
	 * @brief 可写离散图/视图。
	 */
	template <typename V>
	concept MutableDiscreteImageLike = DiscreteImageLike<V> && requires(V &v, size_t r, size_t c, typename V::PixelType p) {
		{ v.Set(r, c, p) };
	};

	/**
	 * @brief 连续缓冲非拥有视图（span 语义）。
	 * @tparam T 像素类型
	 * @tparam IsConst 是否只读
	 */
	template <typename T, bool IsConst>
	class BasicImageView
	{
	public:
		/** @brief 像素类型。 */
		using PixelType = T;
		/** @brief 数据指针类型（只读视图为 const 指针）。 */
		using BytePtr = std::conditional_t<IsConst, const std::uint8_t *, std::uint8_t *>;

	private:
		BytePtr data_ = nullptr;
		size_t width_ = 0;
		size_t height_ = 0;
		size_t linesize_ = 0;

	public:
		/** @brief 构造空视图。 */
		BasicImageView() = default;

		/** @brief 由原始缓冲构造视图。
		 *  @param[in] data 像素字节指针
		 *  @param[in] width 宽度
		 *  @param[in] height 高度
		 *  @param[in] linesize 行跨度
		 */
		BasicImageView(BytePtr data, const size_t width, const size_t height, const size_t linesize)
			: data_(data), width_(width), height_(height), linesize_(linesize)
		{
		}

		/** @brief 由可写连续图构造可写视图。
		 *  @tparam Img 源连续图类型
		 *  @param[in] img 源图
		 */
		template <typename Img>
			requires ContinuousImageLike<Img> && (!IsConst)
		explicit BasicImageView(Img &img)
			: data_(img.DataBytes()), width_(img.Width()), height_(img.Height()), linesize_(img.Linesize())
		{
		}

		/** @brief 由只读连续图构造只读视图。
		 *  @tparam Img 源连续图类型
		 *  @param[in] img 源图
		 */
		template <typename Img>
			requires ContinuousImageLike<Img> && IsConst
		explicit BasicImageView(const Img &img)
			: data_(img.DataBytes()), width_(img.Width()), height_(img.Height()), linesize_(img.Linesize())
		{
		}

		/** @brief 只读原始字节指针。 */
		[[nodiscard]] const std::uint8_t *DataBytes() const { return data_; }
		/** @brief 可写原始字节指针（仅非只读视图）。 */
		[[nodiscard]] std::uint8_t *DataBytes()
			requires(!IsConst)
		{
			return data_;
		}

		/** @brief 以 @c U 解释的只读像素指针。 */
		template <typename U = T>
		[[nodiscard]] const U *Data() const
		{
			return reinterpret_cast<const U *>(data_);
		}
		/** @brief 以 @c U 解释的可写像素指针（仅非只读视图）。 */
		template <typename U = T>
		[[nodiscard]] U *Data()
			requires(!IsConst)
		{
			return reinterpret_cast<U *>(data_);
		}

		/** @brief 第 @p i 行只读像素指针（以 @c U 解释）。
		 *  @param[in] i 行号
		 *  @return 行首指针
		 */
		template <typename U = T>
		[[nodiscard]] const U *Line(const size_t i) const
		{
			return reinterpret_cast<const U *>(data_ + i * linesize_);
		}
		/** @brief 第 @p i 行可写像素指针（以 @c U 解释，仅非只读视图）。
		 *  @param[in] i 行号
		 *  @return 行首指针
		 */
		template <typename U = T>
		[[nodiscard]] U *Line(const size_t i)
			requires(!IsConst)
		{
			return reinterpret_cast<U *>(data_ + i * linesize_);
		}

		/** @brief 宽度（像素）。 */
		[[nodiscard]] size_t Width() const { return width_; }
		/** @brief 高度（像素）。 */
		[[nodiscard]] size_t Height() const { return height_; }
		/** @brief 行跨度（字节）。 */
		[[nodiscard]] size_t Linesize() const { return linesize_; }
		/** @brief 总字节数（Linesize × Height）。 */
		[[nodiscard]] size_t Size() const { return linesize_ * height_; }
		/** @brief 总像素数（Width × Height）。 */
		[[nodiscard]] size_t Count() const { return width_ * height_; }
		/** @brief 是否为空视图。 */
		[[nodiscard]] bool Empty() const { return width_ == 0 || height_ == 0 || data_ == nullptr; }

		/** @brief 读取像素 @p (row, col)。
		 *  @param[in] row 行号
		 *  @param[in] col 列号
		 *  @return 像素副本
		 */
		[[nodiscard]] T At(const size_t row, const size_t col) const
		{
			const auto *p = data_ + row * linesize_ + col * T::ColorSize();
			T res{};
			T::FromMemory(p, res);
			return res;
		}

		/** @brief 写入像素 @p (row, col)（仅非只读视图）。
		 *  @param[in] row 行号
		 *  @param[in] col 列号
		 *  @param[in] pix 像素值
		 *  @return *this
		 */
		BasicImageView &Set(const size_t row, const size_t col, const T &pix)
			requires(!IsConst)
		{
			auto *p = data_ + row * linesize_ + col * T::ColorSize();
			T::ToMemory(p, pix);
			return *this;
		}
	};

	/** @brief 可写连续缓冲视图（@c BasicImageView&lt;T,false&gt; ）。 */
	template <typename T>
	using ImageView = BasicImageView<T, false>;
	/** @brief 只读连续缓冲视图（@c BasicImageView&lt;T,true&gt; ）。 */
	template <typename T>
	using ConstImageView = BasicImageView<T, true>;

	/** @brief 常用像素类型的视图别名：@c ImageViewXxx 可写、@c ConstImageViewXxx 只读。 */
	using ImageViewGray = ImageView<CuGray>;
	using ImageViewGray16 = ImageView<CuGray16>;
	using ImageViewRGB = ImageView<CuRGB>;
	using ImageViewRGB16 = ImageView<CuRGB16>;
	using ImageViewRGB32f = ImageView<CuRGB32f>;
	using ImageViewRGBA = ImageView<CuRGBA>;
	using ImageViewRGBA16 = ImageView<CuRGBA16>;
	using ImageViewBGR = ImageView<CuBGR>;
	using ImageViewRGBOpacity = ImageView<CuRGBOpacity>;
	using ImageViewRGBOpacity16 = ImageView<CuRGBOpacity16>;

	using ConstImageViewGray = ConstImageView<CuGray>;
	using ConstImageViewGray16 = ConstImageView<CuGray16>;
	using ConstImageViewRGB = ConstImageView<CuRGB>;
	using ConstImageViewRGB16 = ConstImageView<CuRGB16>;
	using ConstImageViewRGB32f = ConstImageView<CuRGB32f>;
	using ConstImageViewRGBA = ConstImageView<CuRGBA>;
	using ConstImageViewRGBA16 = ConstImageView<CuRGBA16>;
	using ConstImageViewBGR = ConstImageView<CuBGR>;
	using ConstImageViewRGBOpacity = ConstImageView<CuRGBOpacity>;
	using ConstImageViewRGBOpacity16 = ConstImageView<CuRGBOpacity16>;
}
