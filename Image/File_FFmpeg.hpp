#pragma once

#ifdef CU_IMG_HAS_FFMPEG
#include "Image.hpp"
#include "Convert.hpp"
#include "Exception.hpp"
#include "../Video/Video.hpp"
#include "../String/String.hpp"

#include <algorithm>
#include <cstring>
#include <memory>

namespace CuImg::Detail::FFmpegImg
{
	namespace
	{
		template <typename T>
		inline void CopyFrameToContext(const typename CuVid::Decoder<T>::VideoFrameType &frame, StdContext<T> &img)
		{
			img.Create(frame.Width, frame.Height);
			const auto *src = reinterpret_cast<const uint8_t *>(frame.Data);
			const auto rowBytes = frame.Width * T::ColorSize();
			for (size_t y = 0; y < frame.Height; ++y)
				std::memcpy(img.template Line<std::uint8_t>(y), src + y * frame.Linesize, rowBytes);
		}

		template <typename T>
		inline void FillLoadInfoFromDecoder(const CuVid::Decoder<T> &dec, typename FFmpegSubContext<T>::LoadInfo &info)
		{
			info = {};
			info.Index = dec.Config.VideoIndex;
			auto *fmt = dec.GetFormatContext();
			if (!fmt)
				return;
			// Same layout as IvMeta::FillFFmpegLoadInfoFromAvFormat: Dict[i]=stream i.
			info.Dict.resize(fmt->nb_streams);
			for (unsigned i = 0; i < fmt->nb_streams; ++i)
			{
				const AVStream *st = fmt->streams[i];
				info.Dict[i].CopyFrom(st ? st->metadata : nullptr);
			}
		}

		template <typename T>
		inline void DecodeToImages(
			const std::filesystem::path &path,
			std::vector<std::shared_ptr<StdContext<T>>> &out,
			typename FFmpegSubContext<T>::LoadInfo &info,
			const bool firstOnly)
		{
			CuVid::Decoder<T> dec{};
			dec.Config.Input = path;
			dec.Config.DecodeType = CuVid::StreamTypeVideo;
			dec.Config.VideoHandler = [&](auto &frame)
			{
				auto img = std::make_shared<StdContext<T>>();
				CopyFrameToContext<T>(frame, *img);
				out.push_back(std::move(img));
			};

			dec.LoadFile();
			dec.FindStream();
			while (!dec.Eof())
			{
				const auto t = dec.Read();
				if (firstOnly && !out.empty())
					break;
				if (t == CuVid::StreamTypeNone && dec.Eof())
					break;
			}

			FillLoadInfoFromDecoder(dec, info);
		}

		inline std::optional<CuVid::U8String> GuessFormatName(const std::filesystem::path &path)
		{
			const auto ext = CuStr::ToLower(path.extension().string());
			if (ext == ".mp4" || ext == ".m4v")
				return CuVid::U8String(u8"mp4");
			if (ext == ".mkv")
				return CuVid::U8String(u8"matroska");
			if (ext == ".mov")
				return CuVid::U8String(u8"mov");
			if (ext == ".avi")
				return CuVid::U8String(u8"avi");
			if (ext == ".webm")
				return CuVid::U8String(u8"webm");
			return std::nullopt;
		}

		template <typename T>
		inline void EncodeImages(
			const std::filesystem::path &path,
			const std::vector<std::shared_ptr<StdContext<T>>> &frames,
			typename FFmpegSubContext<T>::SaveParam param)
		{
			if (frames.empty() || !frames.front())
				throw CuImg_StdException(u8"FFmpeg encode: empty frames");

			const auto &front = *frames.front();
			param.OutputPath = path.u8string();
			if (!param.FormatName)
				param.FormatName = GuessFormatName(path);
			if (!(param.OutputStream & CuVid::StreamTypeVideo))
				param.OutputStream = CuVid::StreamTypeVideo;
			if (param.Video.Width <= 0)
				param.Video.Width = static_cast<int>(front.Width());
			if (param.Video.Height <= 0)
				param.Video.Height = static_cast<int>(front.Height());
			if (!(param.Video.TimeBase.num && param.Video.TimeBase.den))
				param.Video.TimeBase = AVRational{1, 25};

			CuVid::Encoder<T> enc{};
			enc.Config = std::move(param);
			enc.Init();

			int64_t pts = 0;
			for (const auto &framePtr : frames)
			{
				if (!framePtr)
					throw CuImg_StdException(u8"FFmpeg encode: null frame");
				const auto &frame = *framePtr;
				if (frame.Width() != front.Width() || frame.Height() != front.Height())
					throw CuImg_StdException(u8"FFmpeg encode: frame size mismatch");
				CuVid::FrameView<T> view{};
				view.Data = const_cast<typename T::Type *>(frame.template Data<typename T::Type>());
				view.Width = frame.Width();
				view.Height = frame.Height();
				view.Linesize = frame.Linesize();
				view.Size = frame.Size();
				enc.Write(view, pts++);
			}
			enc.Finish();
		}
	}

	template <typename T>
	inline void FFmpegLoadFile(const std::filesystem::path &path, Image<T, Backend::FFmpeg> &img)
	{
		auto &ctx = img.GetContext();
		std::vector<std::shared_ptr<StdContext<T>>> frames;
		DecodeToImages<T>(path, frames, ctx.GetInfo(), true);
		if (frames.empty() || !frames.front())
			throw CuImg_StdException(u8"FFmpeg no frames");
		ctx.Raw() = std::move(*frames.front());
	}

	template <typename T>
	inline void FFmpegSaveFile(const std::filesystem::path &path, const Image<T, Backend::FFmpeg> &img)
	{
		auto frame = std::make_shared<StdContext<T>>(img.GetContext().Raw());
		std::vector<std::shared_ptr<StdContext<T>>> frames{std::move(frame)};
		EncodeImages<T>(path, frames, img.GetParam());
	}

	template <typename T>
	inline void FFmpegLoadMultiImage(const std::filesystem::path &path, MultiImage<T, Backend::FFmpeg> &imgs)
	{
		auto &ctx = imgs.GetContext();
		ctx.EnsureShared();
		ctx.Images.clear();
		DecodeToImages<T>(path, ctx.Images, ctx.GetInfo(), false);
		if (ctx.Images.empty())
			throw CuImg_StdException(u8"FFmpeg no frames");
	}

	template <typename T>
	inline void FFmpegSaveMultiImage(const std::filesystem::path &path, const MultiImage<T, Backend::FFmpeg> &imgs)
	{
		EncodeImages<T>(path, imgs.GetContext().Images, imgs.GetParam());
	}
}
#endif
