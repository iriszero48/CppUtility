#pragma once

#include "Image.hpp"
#include "Exception.hpp"

#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/videoio.hpp>

#include "../File/File.hpp"
#include "../String/String.hpp"

#include <optional>
#include <string>
#include <type_traits>
#include <vector>

namespace CuImg::Detail::OCV
{
	template <typename T>
	inline cv::Mat ConvertLoadedMat(cv::Mat buf)
	{
		using CtxType = OpenCvContext<T>;
		const auto wantDepth = CV_MAT_DEPTH(CtxType::GetCvType());
		if (CV_MAT_DEPTH(buf.type()) != wantDepth)
		{
			cv::Mat conv{};
			buf.convertTo(conv, CtxType::GetCvType());
			buf = conv;
		}

		if constexpr (std::is_same_v<T, CuGray> || std::is_same_v<T, CuGray16>)
		{
			if (buf.channels() != 1)
			{
				cv::Mat gray{};
				if (buf.channels() == 3)
					cv::cvtColor(buf, gray, cv::COLOR_BGR2GRAY);
				else if (buf.channels() == 4)
					cv::cvtColor(buf, gray, cv::COLOR_BGRA2GRAY);
				else
					throw CuImg_OpenCvException(u8"unknown color");
				if (CV_MAT_DEPTH(gray.type()) != wantDepth)
				{
					cv::Mat out{};
					gray.convertTo(out, CtxType::GetCvType());
					return out;
				}
				return gray;
			}
			return buf;
		}

		std::optional<cv::ColorConversionCodes> code{};
		if constexpr (std::is_same_v<T, CuBGR>)
		{
			if (buf.channels() == 3)
				return buf;
			if (buf.channels() == 4)
				code = cv::COLOR_BGRA2BGR;
			else if (buf.channels() == 1)
				code = cv::COLOR_GRAY2BGR;
		}
		else if constexpr (std::is_same_v<T, CuRGB> || std::is_same_v<T, CuRGBA> ||
						   std::is_same_v<T, CuRGB16> || std::is_same_v<T, CuRGB32f>)
		{
			if (T::ComponentCount() == 3 && buf.channels() == 3)
				code = cv::COLOR_BGR2RGB;
			else if (T::ComponentCount() == 4 && buf.channels() == 4)
				code = cv::COLOR_BGRA2RGBA;
			else if (T::ComponentCount() == 3 && buf.channels() == 4)
				code = cv::COLOR_BGRA2RGB;
			else if (T::ComponentCount() == 4 && buf.channels() == 3)
				code = cv::COLOR_BGR2RGBA;
			else if (T::ComponentCount() == 3 && buf.channels() == 1)
				code = cv::COLOR_GRAY2RGB;
			else if (T::ComponentCount() == 4 && buf.channels() == 1)
				code = cv::COLOR_GRAY2RGBA;
		}
		if (!code)
			throw CuImg_OpenCvException(u8"unknown color");
		cv::Mat out{};
		cv::cvtColor(buf, out, *code);
		return out;
	}

	template <typename T>
	inline cv::Mat ConvertMatForSave(const cv::Mat &src)
	{
		if constexpr (std::is_same_v<T, CuBGR> || std::is_same_v<T, CuGray> || std::is_same_v<T, CuGray16>)
		{
			return src;
		}
		else if constexpr (std::is_same_v<T, CuRGB>)
		{
			cv::Mat out{};
			cv::cvtColor(src, out, cv::COLOR_RGB2BGR);
			return out;
		}
		else if constexpr (std::is_same_v<T, CuRGBA>)
		{
			cv::Mat out{};
			cv::cvtColor(src, out, cv::COLOR_RGBA2BGRA);
			return out;
		}
		else if constexpr (std::is_same_v<T, CuRGB16> || std::is_same_v<T, CuRGB32f>)
		{
			cv::Mat out{};
			cv::cvtColor(src, out, cv::COLOR_RGB2BGR);
			return out;
		}
		else
		{
			static_assert(sizeof(T) == 0, "OpenCV save: unsupported pixel type");
		}
	}

	template <typename T>
	void OpenCvLoadFile(const std::filesystem::path &path, Image<T, Backend::OpenCV> &img)
	{
		std::optional<std::string> pathBuf{};
		try
		{
			pathBuf = path.string();
		}
		catch (...)
		{
		}

		// Gray8: force grayscale. Gray16/RGB*: UNCHANGED so 16-bit / float depth is kept.
		int flags = cv::IMREAD_UNCHANGED;
		if constexpr (std::is_same_v<T, CuGray>)
			flags = cv::IMREAD_GRAYSCALE;

		cv::Mat buf{};
		if (pathBuf)
		{
			buf = cv::imread(*pathBuf, flags);
		}
		else
		{
			buf = cv::imdecode(CuFile::ReadAllBytes(path), flags);
		}
		if (buf.data == nullptr)
		{
			throw CuImg_OpenCvException(u8"the image cannot be read(because of missing file, improper permissions, unsupported or invalid format)");
		}

		img.GetContext().Image = ConvertLoadedMat<T>(std::move(buf));
		{
			auto &info = img.GetContext().GetInfo();
			const auto &mat = img.GetContext().Image;
			info.ImreadFlags = flags;
			info.Rows = mat.rows;
			info.Cols = mat.cols;
			info.Channels = mat.channels();
			info.Depth = mat.depth();
			info.Type = mat.type();
			info.ElemSize = mat.elemSize();
			info.Step = static_cast<size_t>(mat.step);
			info.Total = mat.total();
			info.Continuous = mat.isContinuous();
			info.Empty = mat.empty();
		}
	}

	template <typename T>
	void OpenCvSaveFile(const std::filesystem::path &path, const Image<T, Backend::OpenCV> &img)
	{
		const cv::Mat encoded = ConvertMatForSave<T>(img.GetContext().Image);
		const cv::Mat *ptr = &encoded;

		std::optional<std::string> pathBuf{};
		try
		{
			pathBuf = path.string();
		}
		catch (...)
		{
		}

		std::vector<int> params{};
		for (const auto &[k, v] : img.GetParam().Params)
		{
			params.push_back(k);
			params.push_back(v);
		}

		if (pathBuf)
		{
			if (!cv::imwrite(*pathBuf, *ptr, params))
			{
				throw CuImg_OpenCvException(u8"the image cannot be save");
			}
		}
		else
		{
			std::string ext{};
			try
			{
				ext = path.extension().string();
			}
			catch (...)
			{
				std::rethrow_if_nested(CuImg_OpenCvException(u8"unknown extension"));
			}
			std::vector<uint8_t> data{};
			if (!cv::imencode(ext, *ptr, data, params))
			{
				throw CuImg_OpenCvException(u8"the image cannot be save");
			}
			CuFile::WriteAllBytes(path, data.data(), data.size());
		}
	}

	inline std::optional<std::string> OpenCvPathString(const std::filesystem::path &path)
	{
		try
		{
			return path.string();
		}
		catch (...)
		{
			return std::nullopt;
		}
	}

	inline int OpenCvGuessFourCc(const std::filesystem::path &path)
	{
		const auto ext = CuStr::ToLower(path.extension().string());
		if (ext == ".mp4" || ext == ".m4v" || ext == ".mov")
			return cv::VideoWriter::fourcc('m', 'p', '4', 'v');
		if (ext == ".avi")
			return cv::VideoWriter::fourcc('X', 'V', 'I', 'D');
		if (ext == ".mkv")
			return cv::VideoWriter::fourcc('X', '2', '6', '4');
		if (ext == ".webm")
			return cv::VideoWriter::fourcc('V', 'P', '8', '0');
		if (ext == ".wmv")
			return cv::VideoWriter::fourcc('W', 'M', 'V', '2');
		return cv::VideoWriter::fourcc('m', 'p', '4', 'v');
	}

	template <typename T>
	inline cv::Mat ConvertMatForVideoSave(const cv::Mat &src)
	{
		if constexpr (std::is_same_v<T, CuGray> || std::is_same_v<T, CuGray16>)
		{
			if (src.depth() == CV_8U)
				return src;
			cv::Mat out{};
			src.convertTo(out, CV_8U, src.depth() == CV_16U ? 1.0 / 256.0 : 1.0);
			return out;
		}
		else if constexpr (std::is_same_v<T, CuBGR>)
		{
			return src;
		}
		else if constexpr (std::is_same_v<T, CuRGB>)
		{
			cv::Mat out{};
			cv::cvtColor(src, out, cv::COLOR_RGB2BGR);
			return out;
		}
		else if constexpr (std::is_same_v<T, CuRGBA>)
		{
			cv::Mat out{};
			cv::cvtColor(src, out, cv::COLOR_RGBA2BGR);
			return out;
		}
		else
		{
			static_assert(sizeof(T) == 0, "OpenCV video save: unsupported pixel type");
		}
	}

	template <typename T>
	void OpenCvLoadMultiImage(const std::filesystem::path &path, MultiImage<T, Backend::OpenCV> &imgs)
	{
		auto &ctx = imgs.GetContext();
		ctx.EnsureShared();
		ctx.Images.clear();
		ctx.GetInfo() = {};

		const auto pathBuf = OpenCvPathString(path);
		if (!pathBuf)
			throw CuImg_OpenCvException(u8"OpenCV multi load requires a narrow path string");

		cv::VideoCapture cap(*pathBuf);
		if (!cap.isOpened())
			throw CuImg_OpenCvException(u8"OpenCV VideoCapture open failed");

		static constexpr int kCapProps[] = {
			cv::CAP_PROP_POS_MSEC,
			cv::CAP_PROP_POS_FRAMES,
			cv::CAP_PROP_POS_AVI_RATIO,
			cv::CAP_PROP_FRAME_WIDTH,
			cv::CAP_PROP_FRAME_HEIGHT,
			cv::CAP_PROP_FPS,
			cv::CAP_PROP_FOURCC,
			cv::CAP_PROP_FRAME_COUNT,
			cv::CAP_PROP_FORMAT,
			cv::CAP_PROP_MODE,
			cv::CAP_PROP_CONVERT_RGB,
			cv::CAP_PROP_BITRATE,
			cv::CAP_PROP_ORIENTATION_META,
			cv::CAP_PROP_ORIENTATION_AUTO,
			cv::CAP_PROP_CODEC_PIXEL_FORMAT,
			cv::CAP_PROP_SAR_NUM,
			cv::CAP_PROP_SAR_DEN,
		};

		typename OpenCvShared<T>::LoadInfo info{};
		for (const int prop : kCapProps)
			info.Caps.emplace(prop, cap.get(prop));

		const auto frameCount = static_cast<int>(info.Caps[cv::CAP_PROP_FRAME_COUNT]);
		if (frameCount > 0)
			ctx.Images.reserve(static_cast<size_t>(frameCount));

		cv::Mat frame{};
		while (cap.read(frame))
		{
			if (frame.empty())
				break;
			ctx.Images.push_back(ConvertLoadedMat<T>(frame.clone()));
		}
		cap.release();

		if (ctx.Images.empty())
			throw CuImg_OpenCvException(u8"OpenCV VideoCapture: no frames");

		if (frameCount <= 0)
			info.Caps[cv::CAP_PROP_FRAME_COUNT] = static_cast<double>(ctx.Images.size());
		if (static_cast<int>(info.Caps[cv::CAP_PROP_FRAME_WIDTH]) <= 0)
			info.Caps[cv::CAP_PROP_FRAME_WIDTH] = static_cast<double>(ctx.Images.front().cols);
		if (static_cast<int>(info.Caps[cv::CAP_PROP_FRAME_HEIGHT]) <= 0)
			info.Caps[cv::CAP_PROP_FRAME_HEIGHT] = static_cast<double>(ctx.Images.front().rows);

		ctx.GetInfo() = std::move(info);
	}

	template <typename T>
	void OpenCvSaveMultiImage(const std::filesystem::path &path, const MultiImage<T, Backend::OpenCV> &imgs)
	{
		const auto &frames = imgs.GetContext().Images;
		if (frames.empty())
			throw CuImg_OpenCvException(u8"OpenCV multi save: empty frames");

		const auto pathBuf = OpenCvPathString(path);
		if (!pathBuf)
			throw CuImg_OpenCvException(u8"OpenCV multi save requires a narrow path string");

		const auto &param = imgs.GetParam();
		const double fps = param.Fps > 0.0 ? param.Fps : 25.0;
		const int fourCc = param.FourCc != 0 ? param.FourCc : OpenCvGuessFourCc(path);

		const cv::Mat first = ConvertMatForVideoSave<T>(frames.front());
		if (first.empty())
			throw CuImg_OpenCvException(u8"OpenCV multi save: empty first frame");

		constexpr bool isColor = !(std::is_same_v<T, CuGray> || std::is_same_v<T, CuGray16>);
		cv::VideoWriter writer(*pathBuf, fourCc, fps, first.size(), isColor);
		if (!writer.isOpened())
			throw CuImg_OpenCvException(u8"OpenCV VideoWriter open failed");

		writer.write(first);
		for (size_t i = 1; i < frames.size(); ++i)
		{
			const cv::Mat encoded = ConvertMatForVideoSave<T>(frames[i]);
			if (encoded.empty() || encoded.size() != first.size())
				throw CuImg_OpenCvException(u8"OpenCV multi save: frame size mismatch");
			writer.write(encoded);
		}
		writer.release();
	}
}
