#pragma once

/**
 * @file Context_OPENCV.hpp
 * @brief OpenCV @c cv::Mat 连续图/子图/多图上下文。
 * @par 启用宏
 * - @c CU_IMG_HAS_OPENCV
 * @note 需链接 opencv_core / imgcodecs 等；像素与 CV 类型映射见 @c ToOpenCvFormat 。
 */

#include "Color.hpp"
#include "IContext.hpp"
#include "ImageView.hpp"
#include "Exception.hpp"

#include "../Assert/Assert.hpp"

#ifdef CU_IMG_HAS_OPENCV

#include <opencv2/core.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <cstring>
#include <limits>
#include <memory>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

namespace CuImg
{
	/** @brief OpenCV @c cv::resize 选项。 */
	struct OpenCvResizeOptions
	{
		int Interpolation = cv::INTER_LINEAR; /**< [in] @c cv::resize 插值方式（如 @c INTER_LINEAR ） */
	};
	/** @brief OpenCV Crop 选项（预留）。 */
	struct OpenCvCropOptions
	{
	};
	/** @brief OpenCV Flip 选项（预留）。 */
	struct OpenCvFlipOptions
	{
	};
	/** @brief OpenCV Rotate90 选项（预留）。 */
	struct OpenCvRotate90Options
	{
	};
	/** @brief OpenCV @c GaussianBlur 选项。 */
	struct OpenCvGaussianBlurOptions
	{
		int KsizeX = 3; /**< [in] 核宽度（须为正奇数） */
		int KsizeY = 3; /**< [in] 核高度（须为正奇数） */
		double SigmaX = 0; /**< [in] X 方向标准差；0 表示由核尺寸推导 */
		double SigmaY = 0; /**< [in] Y 方向标准差；0 表示由核尺寸推导 */
		int BorderType = cv::BORDER_DEFAULT; /**< [in] 边界填充方式 */
	};

	namespace Detail::OCV
	{
		template <typename T>
		struct ToOpenCvFormat
		{
		};
		template <>
		struct ToOpenCvFormat<CuGray>
		{
			static constexpr auto Format() { return CV_8UC1; }
		};
		template <>
		struct ToOpenCvFormat<CuGray16>
		{
			static constexpr auto Format() { return CV_16UC1; }
		};
		template <>
		struct ToOpenCvFormat<CuRGB>
		{
			static constexpr auto Format() { return CV_8UC3; }
		};
		template <>
		struct ToOpenCvFormat<CuRGBA>
		{
			static constexpr auto Format() { return CV_8UC4; }
		};
		template <>
		struct ToOpenCvFormat<CuBGR>
		{
			static constexpr auto Format() { return CV_8UC3; }
		};
		template <>
		struct ToOpenCvFormat<CuRGB16>
		{
			static constexpr auto Format() { return CV_16UC3; }
		};
		template <>
		struct ToOpenCvFormat<CuRGB32f>
		{
			static constexpr auto Format() { return CV_32FC3; }
		};
	}

	template <typename T>
	/** @brief 拥有/包装 @c cv::Mat 的连续图像上下文。 */
	struct OpenCvContext : IImageContext<OpenCvContext<T>, T>,
						   ICreateable<OpenCvContext<T>>,
						   ICreateReferenceable<OpenCvContext<T>>,
						   IResizeable<OpenCvContext<T>>,
						   ICroppable<OpenCvContext<T>>,
						   IFlippable<OpenCvContext<T>>,
						   IRotate90able<OpenCvContext<T>>,
						   IGaussianBlurrable<OpenCvContext<T>>
	{
		using Type = T; /**< 像素类型 */
		using ChanType = typename T::Type; /**< 分量类型 */

		/** @brief 映射 OpenCV @c CV_* 类型码。 @return OpenCV 类型常量 */
		static constexpr auto GetCvType()
		{
			return Detail::OCV::ToOpenCvFormat<T>::Format();
		}

		/** @brief OpenCV 加载后的 Mat 描述快照。 */
		struct LoadInfo
		{
			int ImreadFlags = 0;   /**< [in] 传入 @c imread 的标志（加载前由调用方设置） */
			int Rows = 0;          /**< [out] 行数 */
			int Cols = 0;          /**< [out] 列数 */
			int Channels = 0;      /**< [out] 通道数 */
			int Depth = 0;         /**< [out] 深度 */
			int Type = 0;          /**< [out] @c CV_8UC3 等类型码 */
			size_t ElemSize = 0;   /**< [out] 元素字节数 */
			size_t Step = 0;       /**< [out] 行步长 */
			size_t Total = 0;      /**< [out] 元素总数 */
			bool Continuous = false; /**< [out] 是否连续存储 */
			bool Empty = true;     /**< [out] 是否为空 Mat */
		} Info{}; /**< [inout] 加载后 Mat 描述快照 */

		/** @brief @c imwrite 附加参数。 */
		struct SaveParam
		{
			std::unordered_map<cv::ImwriteFlags, int> Params{}; /**< [in] 写入标志与值 */
		} Param{}; /**< [inout] 保存参数 */

		cv::Mat Image{}; /**< [inout] 拥有型 @c cv::Mat */

		/** @brief 默认构造空上下文。 */
		OpenCvContext() = default;
		/** @brief 克隆 Mat 的拷贝构造。 @param[in] other 源上下文 */
		OpenCvContext(const OpenCvContext &other) : Info(other.Info), Param(other.Param), Image(other.Image.clone()) {}
		/** @brief 克隆赋值。 @param[in] other 源上下文 @return *this */
		OpenCvContext &operator=(const OpenCvContext &other)
		{
			if (this != &other)
			{
				Info = other.Info;
				Param = other.Param;
				Image = other.Image.clone();
			}
			return *this;
		}
		/** @brief 移动构造。 */
		OpenCvContext(OpenCvContext &&) noexcept = default;
		/** @brief 移动赋值。 @return *this */
		OpenCvContext &operator=(OpenCvContext &&) noexcept = default;

		/**
		 * @brief 分配空白 @c cv::Mat 。
		 * @param[in] width 列数
		 * @param[in] height 行数
		 */
		void Create(const size_t width, const size_t height)
		{
			CuAssert(width < std::numeric_limits<int>::max() && height < std::numeric_limits<int>::max());

			Image = cv::Mat(static_cast<int>(height), static_cast<int>(width), GetCvType());
		}

		/**
		 * @brief 绑定外部缓冲为非拥有 @c cv::Mat 视图。
		 * @param[in] data 像素区
		 * @param[in] width 列数
		 * @param[in] height 行数
		 * @param[in] linesize 行字节跨度
		 */
		void Create(std::uint8_t *data, const size_t width, const size_t height, const size_t linesize)
		{
			CuAssert(width < std::numeric_limits<int>::max() && height < std::numeric_limits<int>::max());
			Image = cv::Mat(static_cast<int>(height), static_cast<int>(width), GetCvType(), data, linesize);
		}

		/** @brief 像素区起始字节指针。 @return 见 @brief 。 */
		[[nodiscard]] const std::uint8_t *DataBytes() const { return Image.data; }
		/** @brief 像素区起始字节指针。 @return 见 @brief 。 */
		[[nodiscard]] std::uint8_t *DataBytes() { return Image.data; }
		/** @brief 图像宽度（像素）。 @return 见 @brief 。 */
		[[nodiscard]] size_t Width() const { return Image.cols; }
		/** @brief 图像高度（像素）。 @return 见 @brief 。 */
		[[nodiscard]] size_t Height() const { return Image.rows; }
		/** @brief 像素区总字节数。 @return 见 @brief 。 */
		[[nodiscard]] size_t Size() const { return Linesize() * Height(); }
		/** @brief 像素总数。 @return 见 @brief 。 */
		[[nodiscard]] size_t Count() const { return Width() * Height(); }
		/** @brief 单行字节跨度。 @return 见 @brief 。 */
		[[nodiscard]] size_t Linesize() const { return static_cast<size_t>(Image.step); }
		/** @brief 是否无有效图像数据。 @return 见 @brief 。 */
		[[nodiscard]] bool Empty() const { return Image.empty(); }

		/** @brief 后端原生对象。 @return 见 @brief 。 */
		[[nodiscard]] const cv::Mat &Raw() const { return Image; }
		/** @brief 后端原生对象。 @return 见 @brief 。 */
		[[nodiscard]] cv::Mat &Raw() { return Image; }

		/** @brief 加载侧信息。 @return 见 @brief 。 */
		[[nodiscard]] const LoadInfo &GetInfo() const { return Info; }
		/** @brief 加载侧信息。 @return 见 @brief 。 */
		[[nodiscard]] LoadInfo &GetInfo() { return Info; }
		/** @brief 保存参数。 @return 见 @brief 。 */
		[[nodiscard]] const SaveParam &GetParam() const { return Param; }
		/** @brief 保存参数。 @return 见 @brief 。 */
		[[nodiscard]] SaveParam &GetParam() { return Param; }

		/** @brief 以 @c *this 为源缩放到 @p w×@p h ，返回新上下文（默认选项；不修改 @c *this ）。 @param[in] w 目标宽度 @param[in] h 目标高度 @return 新 @c OpenCvContext */
		[[nodiscard]] OpenCvContext Resize(const size_t w, const size_t h) const
		{
			return Resize(w, h, OpenCvResizeOptions{});
		}
		/**
		 * @brief 以 @c *this 为源缩放，返回新上下文（不修改 @c *this ）。
		 * @param[in] w 目标宽度
		 * @param[in] h 目标高度
		 * @param[in] opt @c cv::resize 选项
		 * @return 新 @c OpenCvContext
		 */
		[[nodiscard]] OpenCvContext Resize(const size_t w, const size_t h, const OpenCvResizeOptions &opt) const
		{
			OpenCvContext out{};
			Resize(out, w, h, opt);
			return out;
		}
		/** @brief 原地缩放 @c *this （源即自身，默认选项）。 @param[in] w 目标宽度 @param[in] h 目标高度 */
		void ResizeInplace(const size_t w, const size_t h) { ResizeInplace(w, h, OpenCvResizeOptions{}); }
		/** @brief 原地缩放 @c *this （源即自身）。 @param[in] w 目标宽度 @param[in] h 目标高度 @param[in] opt 缩放选项 */
		void ResizeInplace(const size_t w, const size_t h, const OpenCvResizeOptions &opt)
		{
			OpenCvContext tmp{};
			Resize(tmp, w, h, opt);
			*this = std::move(tmp);
		}
		/** @brief 以 @c *this 为源缩放写入 @p dest （默认选项；不修改 @c *this ）。 @tparam DestCtx 可写目标上下文 */
		template <typename DestCtx>
		void Resize(DestCtx &dest, const size_t w, const size_t h) const
		{
			Resize(dest, w, h, OpenCvResizeOptions{});
		}
		/**
		 * @brief 以 @c *this 为源缩放写入 @p dest （不修改 @c *this ）。
		 * @tparam DestCtx 可写目标上下文（须 @c Createable 且连续缓冲，或为 @c OpenCvContext ）
		 * @param[out] dest 输出上下文
		 * @param[in] w 目标宽度
		 * @param[in] h 目标高度
		 * @param[in] opt 缩放选项
		 */
		template <typename DestCtx>
		void Resize(DestCtx &dest, const size_t w, const size_t h, const OpenCvResizeOptions &opt) const
		{
			resizeInto(asMat(), dest, w, h, opt);
		}
		/**
		 * @brief 以 @p src 为源缩放写入 @c *this 。
		 * @tparam SrcCtx 连续缓冲源上下文
		 * @param[in] src 源图像
		 * @param[in] w 目标宽度
		 * @param[in] h 目标高度
		 * @param[in] opt 缩放选项
		 */
		template <typename SrcCtx>
			requires ContinuousBufferContext<SrcCtx>
		void ResizeInplace(const SrcCtx &src, const size_t w, const size_t h, const OpenCvResizeOptions &opt = {})
		{
			resizeInto(wrapSrc(src), *this, w, h, opt);
		}

		/** @brief 以 @c *this 为源裁剪 ROI，返回新上下文（默认选项；不修改 @c *this ）。 @param[in] x 左上角列 @param[in] y 左上角行 @param[in] w 区域宽 @param[in] h 区域高 @return 新 @c OpenCvContext */
		[[nodiscard]] OpenCvContext Crop(const size_t x, const size_t y, const size_t w, const size_t h) const
		{
			return Crop(x, y, w, h, OpenCvCropOptions{});
		}
		/** @brief 以 @c *this 为源裁剪 ROI，返回新上下文（不修改 @c *this ）。 @param[in] opt 预留选项 @return 新 @c OpenCvContext */
		[[nodiscard]] OpenCvContext Crop(const size_t x, const size_t y, const size_t w, const size_t h,
										 const OpenCvCropOptions &opt) const
		{
			OpenCvContext out{};
			Crop(out, x, y, w, h, opt);
			return out;
		}
		/** @brief 原地裁剪 @c *this （源即自身，默认选项）。 */
		void CropInplace(const size_t x, const size_t y, const size_t w, const size_t h)
		{
			CropInplace(x, y, w, h, OpenCvCropOptions{});
		}
		/** @brief 原地裁剪 @c *this （源即自身）。 @param[in] opt 预留选项 */
		void CropInplace(const size_t x, const size_t y, const size_t w, const size_t h, const OpenCvCropOptions &opt)
		{
			OpenCvContext tmp{};
			Crop(tmp, x, y, w, h, opt);
			*this = std::move(tmp);
		}
		/** @brief 以 @c *this 为源裁剪写入 @p dest （默认选项；不修改 @c *this ）。 */
		template <typename DestCtx>
		void Crop(DestCtx &dest, const size_t x, const size_t y, const size_t w, const size_t h) const
		{
			Crop(dest, x, y, w, h, OpenCvCropOptions{});
		}
		/**
		 * @brief 以 @c *this 为源裁剪 ROI 写入 @p dest （不修改 @c *this ）。
		 * @tparam DestCtx 可写目标上下文
		 * @param[out] dest 输出上下文
		 * @param[in] x 左上角列
		 * @param[in] y 左上角行
		 * @param[in] w 区域宽
		 * @param[in] h 区域高
		 */
		template <typename DestCtx>
		void Crop(DestCtx &dest, const size_t x, const size_t y, const size_t w, const size_t h,
				  const OpenCvCropOptions &) const
		{
			if (w == 0 || h == 0 || x + w > Width() || y + h > Height())
				throw CuImg_OpenCvException(u8"OpenCvContext::Crop: ROI out of range");
			const cv::Mat roi = asMat()(cv::Rect(static_cast<int>(x), static_cast<int>(y), static_cast<int>(w),
												static_cast<int>(h)));
			assignMat(dest, w, h, roi.clone());
		}
		/** @brief 以 @p src 为源裁剪 ROI 写入 @c *this 。 @tparam SrcCtx 连续缓冲源上下文 @param[in] src 源图像 */
		template <typename SrcCtx>
			requires ContinuousBufferContext<SrcCtx>
		void CropInplace(const SrcCtx &src, const size_t x, const size_t y, const size_t w, const size_t h,
						 const OpenCvCropOptions & = {})
		{
			if (w == 0 || h == 0 || x + w > src.Width() || y + h > src.Height())
				throw CuImg_OpenCvException(u8"OpenCvContext::Crop: ROI out of range");
			const cv::Mat roi =
				wrapSrc(src)(cv::Rect(static_cast<int>(x), static_cast<int>(y), static_cast<int>(w), static_cast<int>(h)));
			assignMat(*this, w, h, roi.clone());
		}

		/** @brief 以 @c *this 为源翻转，返回新上下文（默认选项；不修改 @c *this ）。 @param[in] axis 翻转轴 @return 新 @c OpenCvContext */
		[[nodiscard]] OpenCvContext Flip(const FlipAxis axis) const { return Flip(axis, OpenCvFlipOptions{}); }
		/** @brief 以 @c *this 为源翻转，返回新上下文（不修改 @c *this ）。 @return 新 @c OpenCvContext */
		[[nodiscard]] OpenCvContext Flip(const FlipAxis axis, const OpenCvFlipOptions &opt) const
		{
			OpenCvContext out{};
			Flip(out, axis, opt);
			return out;
		}
		/** @brief 原地翻转 @c *this （源即自身，默认选项）。 @param[in] axis 翻转轴 */
		void FlipInplace(const FlipAxis axis) { FlipInplace(axis, OpenCvFlipOptions{}); }
		/** @brief 原地翻转 @c *this （源即自身）。 @param[in] axis 翻转轴 @param[in] opt 预留选项 */
		void FlipInplace(const FlipAxis axis, const OpenCvFlipOptions &opt)
		{
			OpenCvContext tmp{};
			Flip(tmp, axis, opt);
			*this = std::move(tmp);
		}
		/** @brief 以 @c *this 为源翻转写入 @p dest （默认选项；不修改 @c *this ）。 */
		template <typename DestCtx>
		void Flip(DestCtx &dest, const FlipAxis axis) const
		{
			Flip(dest, axis, OpenCvFlipOptions{});
		}
		/**
		 * @brief 以 @c *this 为源翻转写入 @p dest （不修改 @c *this ）。
		 * @tparam DestCtx 可写目标上下文
		 * @param[out] dest 输出上下文
		 * @param[in] axis 翻转轴
		 */
		template <typename DestCtx>
		void Flip(DestCtx &dest, const FlipAxis axis, const OpenCvFlipOptions &) const
		{
			cv::Mat tmp;
			cv::flip(asMat(), tmp, flipCode(axis));
			assignMat(dest, Width(), Height(), tmp);
		}
		/** @brief 以 @p src 为源翻转写入 @c *this 。 @tparam SrcCtx 连续缓冲源上下文 @param[in] src 源图像 @param[in] axis 翻转轴 */
		template <typename SrcCtx>
			requires ContinuousBufferContext<SrcCtx>
		void FlipInplace(const SrcCtx &src, const FlipAxis axis, const OpenCvFlipOptions & = {})
		{
			cv::Mat tmp;
			cv::flip(wrapSrc(src), tmp, flipCode(axis));
			assignMat(*this, src.Width(), src.Height(), tmp);
		}

		/** @brief 以 @c *this 为源 90° 旋转，返回新上下文（默认选项；不修改 @c *this ）。 @param[in] dir 旋转方向 @return 新 @c OpenCvContext */
		[[nodiscard]] OpenCvContext Rotate90(const Rotate90Dir dir) const
		{
			return Rotate90(dir, OpenCvRotate90Options{});
		}
		/** @brief 以 @c *this 为源 90° 旋转，返回新上下文（不修改 @c *this ）。 @return 新 @c OpenCvContext */
		[[nodiscard]] OpenCvContext Rotate90(const Rotate90Dir dir, const OpenCvRotate90Options &opt) const
		{
			OpenCvContext out{};
			Rotate90(out, dir, opt);
			return out;
		}
		/** @brief 原地 90° 旋转 @c *this （源即自身，默认选项）。 @param[in] dir 旋转方向 */
		void Rotate90Inplace(const Rotate90Dir dir) { Rotate90Inplace(dir, OpenCvRotate90Options{}); }
		/** @brief 原地 90° 旋转 @c *this （源即自身）。 @param[in] dir 旋转方向 @param[in] opt 预留选项 */
		void Rotate90Inplace(const Rotate90Dir dir, const OpenCvRotate90Options &opt)
		{
			OpenCvContext tmp{};
			Rotate90(tmp, dir, opt);
			*this = std::move(tmp);
		}
		/** @brief 以 @c *this 为源 90° 旋转写入 @p dest （默认选项；不修改 @c *this ）。 */
		template <typename DestCtx>
		void Rotate90(DestCtx &dest, const Rotate90Dir dir) const
		{
			Rotate90(dest, dir, OpenCvRotate90Options{});
		}
		/**
		 * @brief 以 @c *this 为源 90° 旋转写入 @p dest （不修改 @c *this ）。
		 * @tparam DestCtx 可写目标上下文
		 * @param[out] dest 输出上下文
		 * @param[in] dir 旋转方向
		 */
		template <typename DestCtx>
		void Rotate90(DestCtx &dest, const Rotate90Dir dir, const OpenCvRotate90Options &) const
		{
			cv::Mat tmp;
			cv::rotate(asMat(), tmp, rotateFlag(dir));
			const auto [dw, dh] = rotateSize(dir, Width(), Height());
			assignMat(dest, dw, dh, tmp);
		}
		/** @brief 以 @p src 为源 90° 旋转写入 @c *this 。 @tparam SrcCtx 连续缓冲源上下文 @param[in] src 源图像 @param[in] dir 旋转方向 */
		template <typename SrcCtx>
			requires ContinuousBufferContext<SrcCtx>
		void Rotate90Inplace(const SrcCtx &src, const Rotate90Dir dir, const OpenCvRotate90Options & = {})
		{
			cv::Mat tmp;
			cv::rotate(wrapSrc(src), tmp, rotateFlag(dir));
			const auto [dw, dh] = rotateSize(dir, src.Width(), src.Height());
			assignMat(*this, dw, dh, tmp);
		}

		/** @brief 以 @c *this 为源高斯模糊，返回新上下文（默认选项；不修改 @c *this ）。 @return 新 @c OpenCvContext */
		[[nodiscard]] OpenCvContext GaussianBlur() const { return GaussianBlur(OpenCvGaussianBlurOptions{}); }
		/** @brief 以 @c *this 为源高斯模糊，返回新上下文（不修改 @c *this ）。 @param[in] opt 模糊选项 @return 新 @c OpenCvContext */
		[[nodiscard]] OpenCvContext GaussianBlur(const OpenCvGaussianBlurOptions &opt) const
		{
			OpenCvContext out{};
			GaussianBlur(out, opt);
			return out;
		}
		/** @brief 原地高斯模糊 @c *this （源即自身，默认选项）。 */
		void GaussianBlurInplace() { GaussianBlurInplace(OpenCvGaussianBlurOptions{}); }
		/** @brief 原地高斯模糊 @c *this （源即自身）。 @param[in] opt 模糊选项 */
		void GaussianBlurInplace(const OpenCvGaussianBlurOptions &opt)
		{
			OpenCvContext tmp{};
			GaussianBlur(tmp, opt);
			*this = std::move(tmp);
		}
		/** @brief 以 @c *this 为源高斯模糊写入 @p dest （默认选项；不修改 @c *this ）。 */
		template <typename DestCtx>
		void GaussianBlur(DestCtx &dest) const
		{
			GaussianBlur(dest, OpenCvGaussianBlurOptions{});
		}
		/**
		 * @brief 以 @c *this 为源高斯模糊写入 @p dest （不修改 @c *this ）。
		 * @tparam DestCtx 可写目标上下文
		 * @param[out] dest 输出上下文
		 * @param[in] opt 模糊选项
		 */
		template <typename DestCtx>
		void GaussianBlur(DestCtx &dest, const OpenCvGaussianBlurOptions &opt) const
		{
			cv::Mat tmp;
			cv::GaussianBlur(asMat(), tmp, cv::Size(opt.KsizeX, opt.KsizeY), opt.SigmaX, opt.SigmaY, opt.BorderType);
			assignMat(dest, Width(), Height(), tmp);
		}
		/**
		 * @brief 以 @p src 为源高斯模糊写入 @c *this 。
		 * @tparam SrcCtx 连续缓冲源上下文
		 * @param[in] src 源图像
		 * @param[in] opt 模糊选项
		 */
		template <typename SrcCtx>
			requires ContinuousBufferContext<SrcCtx>
		void GaussianBlurInplace(const SrcCtx &src, const OpenCvGaussianBlurOptions &opt = {})
		{
			cv::Mat tmp;
			cv::GaussianBlur(wrapSrc(src), tmp, cv::Size(opt.KsizeX, opt.KsizeY), opt.SigmaX, opt.SigmaY, opt.BorderType);
			assignMat(*this, src.Width(), src.Height(), tmp);
		}

	private:
		[[nodiscard]] cv::Mat asMat() const
		{
			return cv::Mat(static_cast<int>(Height()), static_cast<int>(Width()), GetCvType(),
						   const_cast<std::uint8_t *>(DataBytes()), Linesize());
		}
		template <typename SrcCtx>
		static cv::Mat wrapSrc(const SrcCtx &src)
		{
			return cv::Mat(static_cast<int>(src.Height()), static_cast<int>(src.Width()), GetCvType(),
						   const_cast<std::uint8_t *>(src.DataBytes()), src.Linesize());
		}
		static int flipCode(const FlipAxis axis)
		{
			switch (axis)
			{
			case FlipAxis::Horizontal:
				return 1;
			case FlipAxis::Vertical:
				return 0;
			case FlipAxis::Both:
				return -1;
			}
			return 1;
		}
		static cv::RotateFlags rotateFlag(const Rotate90Dir dir)
		{
			switch (dir)
			{
			case Rotate90Dir::CW:
				return cv::ROTATE_90_CLOCKWISE;
			case Rotate90Dir::CCW:
				return cv::ROTATE_90_COUNTERCLOCKWISE;
			case Rotate90Dir::Rotate180:
				return cv::ROTATE_180;
			}
			return cv::ROTATE_90_CLOCKWISE;
		}
		static std::pair<size_t, size_t> rotateSize(const Rotate90Dir dir, const size_t w, const size_t h)
		{
			if (dir == Rotate90Dir::Rotate180)
				return {w, h};
			return {h, w};
		}
		template <typename DestCtx>
		static void ensureDest(DestCtx &dest, const size_t w, const size_t h)
		{
			if constexpr (std::is_same_v<DestCtx, OpenCvContext>)
			{
				if (dest.Width() != w || dest.Height() != h)
					dest.Create(w, h);
			}
			else
			{
				static_assert(Createable<DestCtx>, "OpenCvContext op dest must be Createable");
				if (dest.Width() != w || dest.Height() != h)
					dest.Create(w, h);
			}
		}
		template <typename DestCtx>
		static void assignMat(DestCtx &dest, const size_t w, const size_t h, const cv::Mat &mat)
		{
			ensureDest(dest, w, h);
			if constexpr (std::is_same_v<DestCtx, OpenCvContext>)
				dest.Raw() = mat;
			else
			{
				static_assert(ContinuousBufferContext<DestCtx>, "OpenCvContext op dest needs DataBytes");
				const size_t rowBytes = w * T::ColorSize();
				for (size_t y = 0; y < h; ++y)
					std::memcpy(dest.DataBytes() + y * dest.Linesize(), mat.ptr(static_cast<int>(y)), rowBytes);
			}
		}
		template <typename DestCtx>
		static void resizeInto(const cv::Mat &srcMat, DestCtx &dest, const size_t w, const size_t h,
							   const OpenCvResizeOptions &opt)
		{
			if (w == 0 || h == 0)
				throw CuImg_OpenCvException(u8"OpenCvContext::Resize: zero size");
			cv::Mat tmp;
			cv::resize(srcMat, tmp, cv::Size(static_cast<int>(w), static_cast<int>(h)), 0, 0, opt.Interpolation);
			assignMat(dest, w, h, tmp);
		}
	};

	template <typename T>
	/** @brief OpenCV 多帧/多图容器。 */
	struct MultiOpenCvContext : IMultiImageContext<MultiOpenCvContext<T>, ImageView<T>>,
								IMultiCreateable<MultiOpenCvContext<T>>
	{
		/** @brief 多帧/视频加载侧元数据。 */
		struct LoadInfo
		{
			std::unordered_map<int, double> Caps{}; /**< [out] @c VideoCapture::get(CAP_PROP_*) 快照 */
		};

		/** @brief 多帧视频写出参数。 */
		struct SaveParam
		{
			double Fps = 25.0; /**< [in] 视频帧率 */
			int FourCc = 0;    /**< [in] 四字符码；0 表示按扩展名推断 */
		};

		std::vector<cv::Mat> Images{}; /**< [inout] 各帧 @c Mat */
		LoadInfo Info{}; /**< [inout] 加载信息 */
		SaveParam Param{}; /**< [inout] 保存参数 */

		/** @brief 默认构造空容器。 */
		MultiOpenCvContext() = default;
		/** @brief 深拷贝各帧 Mat 与元数据。 @param[in] other 源容器 */
		MultiOpenCvContext(const MultiOpenCvContext &other)
		{
			Info = other.Info;
			Param = other.Param;
			Images.reserve(other.Images.size());
			for (const auto &mat : other.Images)
				Images.push_back(mat.clone());
		}
		/** @brief 深拷贝赋值。 @param[in] other 源容器 @return *this */
		MultiOpenCvContext &operator=(const MultiOpenCvContext &other)
		{
			if (this != &other)
			{
				Info = other.Info;
				Param = other.Param;
				Images.clear();
				Images.reserve(other.Images.size());
				for (const auto &mat : other.Images)
					Images.push_back(mat.clone());
			}
			return *this;
		}
		/** @brief 移动构造。 */
		MultiOpenCvContext(MultiOpenCvContext &&) noexcept = default;
		/** @brief 移动赋值。 @return *this */
		MultiOpenCvContext &operator=(MultiOpenCvContext &&) noexcept = default;

		/**
		 * @brief 创建 @p n 帧空白 @c Mat 。
		 * @param[in] n 帧数
		 * @param[in] width 列数
		 * @param[in] height 行数
		 */
		void Create(const size_t n, const size_t width, const size_t height)
		{
			CuAssert(width < std::numeric_limits<int>::max() && height < std::numeric_limits<int>::max());
			Images.clear();
			Images.resize(n);
			const auto cvType = OpenCvContext<T>::GetCvType();
			for (auto &mat : Images)
				mat = cv::Mat(static_cast<int>(height), static_cast<int>(width), cvType);
		}

		/** @brief 帧数。 @return 见 @brief 。 */
		[[nodiscard]] size_t Size() const { return Images.size(); }
		/** @brief 是否无有效图像数据。 @return 见 @brief 。 */
		[[nodiscard]] bool Empty() const { return Images.empty(); }

		/** @brief 后端原生对象。 @return 见 @brief 。 */
		[[nodiscard]] const std::vector<cv::Mat> &Raw() const { return Images; }
		/** @brief 后端原生对象。 @return 见 @brief 。 */
		[[nodiscard]] std::vector<cv::Mat> &Raw() { return Images; }

		/** @brief 加载侧信息。 @return 见 @brief 。 */
		[[nodiscard]] const LoadInfo &GetInfo() const { return Info; }
		/** @brief 加载侧信息。 @return 见 @brief 。 */
		[[nodiscard]] LoadInfo &GetInfo() { return Info; }
		/** @brief 保存参数。 @return 见 @brief 。 */
		[[nodiscard]] const SaveParam &GetParam() const { return Param; }
		/** @brief 保存参数。 @return 见 @brief 。 */
		[[nodiscard]] SaveParam &GetParam() { return Param; }

		/**
		 * @brief 取得第 @p index 帧子图。
		 * @param[in] index 帧索引
		 * @return 绑定 @c Images[index] 的子上下文
		 */
		[[nodiscard]] ImageView<T> At(const size_t index)
		{
			if (index >= Images.size())
				throw CuImg_StdException(u8"MultiOpenCvContext index out of range");
			const auto &mat = Images[index];
			if (mat.empty())
				return {};
			return ImageView<T>(mat.data, static_cast<size_t>(mat.cols), static_cast<size_t>(mat.rows),
								static_cast<size_t>(mat.step));
		}
		/** @brief 只读取得帧视图。 @param[in] index 帧索引 @return @c ConstImageView */
		[[nodiscard]] ConstImageView<T> At(const size_t index) const
		{
			if (index >= Images.size())
				throw CuImg_StdException(u8"MultiOpenCvContext index out of range");
			const auto &mat = Images[index];
			if (mat.empty())
				return {};
			return ConstImageView<T>(mat.data, static_cast<size_t>(mat.cols), static_cast<size_t>(mat.rows),
									static_cast<size_t>(mat.step));
		}
	};
}
#endif
