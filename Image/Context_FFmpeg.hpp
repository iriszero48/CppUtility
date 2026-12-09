#pragma once

/**
 * @file Context_FFmpeg.hpp
 * @brief 基于 CuVid/FFmpeg 的多帧图像上下文与单帧子图。
 * @par 启用宏
 * - @c CU_IMG_HAS_FFMPEG
 * @note 依赖 CuVid（FFmpeg 封装）；子图帧数据常落在 @c StdContext 缓冲中。
 */

#ifdef CU_IMG_HAS_FFMPEG

#include "Exception.hpp"
#include "IContext.hpp"
#include "Context_None.hpp"
#include "../Video/Video.hpp"

#include <algorithm>
#include <memory>
#include <vector>

namespace CuImg
{
	/** @brief 单帧视图；@c LoadInfo 仅保留容器 @c AVDictionary 元数据副本。 */
	template <typename T>
	struct FFmpegSubContext : IImageContext<FFmpegSubContext<T>, T>, ICreateable<FFmpegSubContext<T>>
	{
		struct LoadInfo
		{
			CuVid::FlagDictionary Metadata{};
		};

		using SaveParam = typename CuVid::Encoder<T>::EncodeConfig;

		struct Shared
		{
			LoadInfo Info{};
			SaveParam Param{};
		};

		std::shared_ptr<StdContext<T>> Ctx{};
		std::shared_ptr<Shared> shared{};

		void EnsureCtx()
		{
			if (!Ctx)
				Ctx = std::make_shared<StdContext<T>>();
		}

		void EnsureShared()
		{
			if (!shared)
				shared = std::make_shared<Shared>();
		}

		void Create(const size_t width, const size_t height)
		{
			EnsureCtx();
			Ctx->Create(width, height);
		}

		[[nodiscard]] std::shared_ptr<StdContext<T>> &Raw()
		{
			EnsureCtx();
			return Ctx;
		}
		[[nodiscard]] const std::shared_ptr<StdContext<T>> &Raw() const { return Ctx; }

		[[nodiscard]] const std::uint8_t *DataBytes() const { return Ctx ? Ctx->DataBytes() : nullptr; }
		[[nodiscard]] std::uint8_t *DataBytes() { return Ctx ? Ctx->DataBytes() : nullptr; }
		[[nodiscard]] size_t Width() const { return Ctx ? Ctx->Width() : 0; }
		[[nodiscard]] size_t Height() const { return Ctx ? Ctx->Height() : 0; }
		[[nodiscard]] size_t Size() const { return Ctx ? Ctx->Size() : 0; }
		[[nodiscard]] size_t Count() const { return Ctx ? Ctx->Count() : 0; }
		[[nodiscard]] size_t Linesize() const { return Ctx ? Ctx->Linesize() : 0; }
		[[nodiscard]] bool Empty() const { return !Ctx || Ctx->Empty(); }

		[[nodiscard]] const LoadInfo &GetInfo() const
		{
			const_cast<FFmpegSubContext *>(this)->EnsureShared();
			return shared->Info;
		}
		[[nodiscard]] LoadInfo &GetInfo()
		{
			EnsureShared();
			return shared->Info;
		}
		[[nodiscard]] const SaveParam &GetParam() const
		{
			const_cast<FFmpegSubContext *>(this)->EnsureShared();
			return shared->Param;
		}
		[[nodiscard]] SaveParam &GetParam()
		{
			EnsureShared();
			return shared->Param;
		}
	};

	template <typename T>
	/** @brief FFmpeg/CuVid 多帧图像容器。 */
	struct MultiFFmpegContext : IMultiImageContext<MultiFFmpegContext<T>, FFmpegSubContext<T>>,
								IMultiCreateable<MultiFFmpegContext<T>>
	{
		using LoadInfo = typename FFmpegSubContext<T>::LoadInfo;
		using SaveParam = typename FFmpegSubContext<T>::SaveParam;

		std::vector<std::shared_ptr<StdContext<T>>> Images{};
		std::shared_ptr<typename FFmpegSubContext<T>::Shared> shared = std::make_shared<typename FFmpegSubContext<T>::Shared>();

		MultiFFmpegContext() = default;
		MultiFFmpegContext(const MultiFFmpegContext &other) { copyFrom(other); }
		MultiFFmpegContext &operator=(const MultiFFmpegContext &other)
		{
			if (this != &other)
				copyFrom(other);
			return *this;
		}
		MultiFFmpegContext(MultiFFmpegContext &&) noexcept = default;
		MultiFFmpegContext &operator=(MultiFFmpegContext &&) noexcept = default;

		void EnsureShared()
		{
			if (!shared)
				shared = std::make_shared<typename FFmpegSubContext<T>::Shared>();
		}

		void Create(const size_t n, const size_t width, const size_t height)
		{
			EnsureShared();
			Images.clear();
			Images.reserve(n);
			for (size_t i = 0; i < n; ++i)
			{
				auto frame = std::make_shared<StdContext<T>>();
				frame->Create(width, height);
				Images.push_back(std::move(frame));
			}
		}

		[[nodiscard]] size_t Size() const { return Images.size(); }
		[[nodiscard]] bool Empty() const { return Images.empty(); }

		[[nodiscard]] const std::vector<std::shared_ptr<StdContext<T>>> &Raw() const { return Images; }
		[[nodiscard]] std::vector<std::shared_ptr<StdContext<T>>> &Raw() { return Images; }

		[[nodiscard]] const LoadInfo &GetInfo() const
		{
			const_cast<MultiFFmpegContext *>(this)->EnsureShared();
			return shared->Info;
		}
		[[nodiscard]] LoadInfo &GetInfo()
		{
			EnsureShared();
			return shared->Info;
		}
		[[nodiscard]] const SaveParam &GetParam() const
		{
			const_cast<MultiFFmpegContext *>(this)->EnsureShared();
			return shared->Param;
		}
		[[nodiscard]] SaveParam &GetParam()
		{
			EnsureShared();
			return shared->Param;
		}

		[[nodiscard]] FFmpegSubContext<T> At(const size_t index)
		{
			if (index >= Images.size())
				throw CuImg_StdException(u8"MultiFFmpegContext index out of range");
			EnsureShared();
			FFmpegSubContext<T> sub{};
			sub.Ctx = Images[index];
			sub.shared = shared;
			return sub;
		}
		[[nodiscard]] FFmpegSubContext<T> At(const size_t index) const
		{
			return const_cast<MultiFFmpegContext *>(this)->At(index);
		}

	private:
		void copyFrom(const MultiFFmpegContext &other)
		{
			shared = other.shared ? std::make_shared<typename FFmpegSubContext<T>::Shared>(*other.shared)
								 : std::make_shared<typename FFmpegSubContext<T>::Shared>();
			Images.clear();
			Images.reserve(other.Images.size());
			for (const auto &srcFrame : other.Images)
			{
				if (!srcFrame || srcFrame->Empty())
				{
					Images.push_back(srcFrame ? std::make_shared<StdContext<T>>() : nullptr);
					continue;
				}
				auto frame = std::make_shared<StdContext<T>>();
				frame->Create(srcFrame->Width(), srcFrame->Height());
				frame->GetInfo() = srcFrame->GetInfo();
				frame->GetParam() = srcFrame->GetParam();
				std::copy_n(srcFrame->DataBytes(), srcFrame->Size(), frame->DataBytes());
				Images.push_back(std::move(frame));
			}
		}
	};
}
#endif
