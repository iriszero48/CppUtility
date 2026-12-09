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
#include "Exception.hpp"

#include "../Assert/Assert.hpp"

#ifdef CU_IMG_HAS_OPENCV

#include <opencv2/core.hpp>
#include <opencv2/imgcodecs.hpp>
#include <limits>
#include <memory>
#include <unordered_map>
#include <vector>

namespace CuImg
{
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
	struct OpenCvContext : IImageContext<OpenCvContext<T>, T>, ICreateable<OpenCvContext<T>>
	{
		using Type = T;
		using ChanType = typename T::Type;

		static constexpr auto GetCvType()
		{
			return Detail::OCV::ToOpenCvFormat<T>::Format();
		}

		struct LoadInfo
		{

		} Info{};

		struct SaveParam
		{
			std::unordered_map<cv::ImwriteFlags, int> Params{};
		} Param{};

		cv::Mat Image{};

		OpenCvContext() = default;
		OpenCvContext(const OpenCvContext &other) : Info(other.Info), Param(other.Param), Image(other.Image.clone()) {}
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
		OpenCvContext(OpenCvContext &&) noexcept = default;
		OpenCvContext &operator=(OpenCvContext &&) noexcept = default;

		void Create(const size_t width, const size_t height)
		{
			CuAssert(width < std::numeric_limits<int>::max() && height < std::numeric_limits<int>::max());

			Image = cv::Mat(static_cast<int>(height), static_cast<int>(width), GetCvType());
		}

		[[nodiscard]] const std::uint8_t *DataBytes() const { return Image.data; }
		[[nodiscard]] std::uint8_t *DataBytes() { return Image.data; }
		[[nodiscard]] size_t Width() const { return Image.cols; }
		[[nodiscard]] size_t Height() const { return Image.rows; }
		[[nodiscard]] size_t Size() const { return Linesize() * Height(); }
		[[nodiscard]] size_t Count() const { return Width() * Height(); }
		[[nodiscard]] size_t Linesize() const { return static_cast<size_t>(Image.step); }
		[[nodiscard]] bool Empty() const { return Image.empty(); }

		[[nodiscard]] const cv::Mat &Raw() const { return Image; }
		[[nodiscard]] cv::Mat &Raw() { return Image; }

		[[nodiscard]] const LoadInfo &GetInfo() const { return Info; }
		[[nodiscard]] LoadInfo &GetInfo() { return Info; }
		[[nodiscard]] const SaveParam &GetParam() const { return Param; }
		[[nodiscard]] SaveParam &GetParam() { return Param; }
	};

	template <typename T>
	struct OpenCvShared
	{
		struct LoadInfo
		{
			/// @c VideoCapture::get(CAP_PROP_*) 原始属性表。
			std::unordered_map<int, double> Caps{};
		};

		struct SaveParam
		{
			double Fps = 25.0;
			int FourCc = 0; // 0 = guess from path extension
		};

		LoadInfo Info{};
		SaveParam Param{};
	};

	template <typename T>
	/** @brief OpenCV 多图中的子图视图。 */
	struct OpenCvSubContext : IImageContext<OpenCvSubContext<T>, T>, ICreateable<OpenCvSubContext<T>>
	{
		using Type = T;
		using ChanType = typename T::Type;
		using LoadInfo = typename OpenCvShared<T>::LoadInfo;
		using SaveParam = typename OpenCvShared<T>::SaveParam;

		static constexpr auto GetCvType()
		{
			return Detail::OCV::ToOpenCvFormat<T>::Format();
		}

		cv::Mat Image{};
		std::shared_ptr<OpenCvShared<T>> shared{};

		void EnsureShared()
		{
			if (!shared)
				shared = std::make_shared<OpenCvShared<T>>();
		}

		void Create(const size_t width, const size_t height)
		{
			CuAssert(width < std::numeric_limits<int>::max() && height < std::numeric_limits<int>::max());
			Image = cv::Mat(static_cast<int>(height), static_cast<int>(width), GetCvType());
		}

		[[nodiscard]] const std::uint8_t *DataBytes() const { return Image.data; }
		[[nodiscard]] std::uint8_t *DataBytes() { return Image.data; }
		[[nodiscard]] size_t Width() const { return static_cast<size_t>(Image.cols); }
		[[nodiscard]] size_t Height() const { return static_cast<size_t>(Image.rows); }
		[[nodiscard]] size_t Size() const { return Linesize() * Height(); }
		[[nodiscard]] size_t Count() const { return Width() * Height(); }
		[[nodiscard]] size_t Linesize() const { return static_cast<size_t>(Image.step); }
		[[nodiscard]] bool Empty() const { return Image.empty(); }

		[[nodiscard]] const cv::Mat &Raw() const { return Image; }
		[[nodiscard]] cv::Mat &Raw() { return Image; }

		[[nodiscard]] const LoadInfo &GetInfo() const
		{
			const_cast<OpenCvSubContext *>(this)->EnsureShared();
			return shared->Info;
		}
		[[nodiscard]] LoadInfo &GetInfo()
		{
			EnsureShared();
			return shared->Info;
		}
		[[nodiscard]] const SaveParam &GetParam() const
		{
			const_cast<OpenCvSubContext *>(this)->EnsureShared();
			return shared->Param;
		}
		[[nodiscard]] SaveParam &GetParam()
		{
			EnsureShared();
			return shared->Param;
		}
	};

	template <typename T>
	/** @brief OpenCV 多帧/多图容器。 */
	struct MultiOpenCvContext : IMultiImageContext<MultiOpenCvContext<T>, OpenCvSubContext<T>>,
								IMultiCreateable<MultiOpenCvContext<T>>
	{
		using LoadInfo = typename OpenCvShared<T>::LoadInfo;
		using SaveParam = typename OpenCvShared<T>::SaveParam;

		std::vector<cv::Mat> Images{};
		std::shared_ptr<OpenCvShared<T>> shared = std::make_shared<OpenCvShared<T>>();

		MultiOpenCvContext() = default;
		MultiOpenCvContext(const MultiOpenCvContext &other)
		{
			shared = other.shared ? std::make_shared<OpenCvShared<T>>(*other.shared) : std::make_shared<OpenCvShared<T>>();
			Images.reserve(other.Images.size());
			for (const auto &mat : other.Images)
				Images.push_back(mat.clone());
		}
		MultiOpenCvContext &operator=(const MultiOpenCvContext &other)
		{
			if (this != &other)
			{
				shared = other.shared ? std::make_shared<OpenCvShared<T>>(*other.shared) : std::make_shared<OpenCvShared<T>>();
				Images.clear();
				Images.reserve(other.Images.size());
				for (const auto &mat : other.Images)
					Images.push_back(mat.clone());
			}
			return *this;
		}
		MultiOpenCvContext(MultiOpenCvContext &&) noexcept = default;
		MultiOpenCvContext &operator=(MultiOpenCvContext &&) noexcept = default;

		void EnsureShared()
		{
			if (!shared)
				shared = std::make_shared<OpenCvShared<T>>();
		}

		void Create(const size_t n, const size_t width, const size_t height)
		{
			CuAssert(width < std::numeric_limits<int>::max() && height < std::numeric_limits<int>::max());
			EnsureShared();
			Images.clear();
			Images.resize(n);
			const auto cvType = OpenCvContext<T>::GetCvType();
			for (auto &mat : Images)
				mat = cv::Mat(static_cast<int>(height), static_cast<int>(width), cvType);
		}

		[[nodiscard]] size_t Size() const { return Images.size(); }
		[[nodiscard]] bool Empty() const { return Images.empty(); }

		[[nodiscard]] const std::vector<cv::Mat> &Raw() const { return Images; }
		[[nodiscard]] std::vector<cv::Mat> &Raw() { return Images; }

		[[nodiscard]] const LoadInfo &GetInfo() const
		{
			const_cast<MultiOpenCvContext *>(this)->EnsureShared();
			return shared->Info;
		}
		[[nodiscard]] LoadInfo &GetInfo()
		{
			EnsureShared();
			return shared->Info;
		}
		[[nodiscard]] const SaveParam &GetParam() const
		{
			const_cast<MultiOpenCvContext *>(this)->EnsureShared();
			return shared->Param;
		}
		[[nodiscard]] SaveParam &GetParam()
		{
			EnsureShared();
			return shared->Param;
		}

		[[nodiscard]] OpenCvSubContext<T> At(const size_t index)
		{
			if (index >= Images.size())
				throw CuImg_StdException(u8"MultiOpenCvContext index out of range");
			EnsureShared();
			OpenCvSubContext<T> sub{};
			sub.Image = Images[index];
			sub.shared = shared;
			return sub;
		}
		[[nodiscard]] OpenCvSubContext<T> At(const size_t index) const
		{
			return const_cast<MultiOpenCvContext *>(this)->At(index);
		}
	};
}
#endif
