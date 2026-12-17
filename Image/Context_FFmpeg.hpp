#pragma once

/**
 * @file Context_FFmpeg.hpp
 * @brief 基于 CuVid/FFmpeg 的单帧 / 多帧图像上下文与子图。
 * @par 启用宏
 * - @c CU_IMG_HAS_FFMPEG
 * @note 依赖 CuVid（FFmpeg 封装）；像素落在 @c StdContext 缓冲中。
 * @note Resize 用 @c libswscale ；GaussianBlur 用 @c libavfilter @c gblur 。
 * @note 像素类型：@c CuGray / @c CuGray16 / @c CuRGB / @c CuRGB16 / @c CuRGB32f / @c CuRGBA / @c CuRGBA16 / @c CuBGR 。
 */

#ifdef CU_IMG_HAS_FFMPEG

#include "Exception.hpp"
#include "IContext.hpp"
#include "ImageView.hpp"
#include "Context_None.hpp"
#include "../Video/Video.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

extern "C"
{
#include <libavfilter/avfilter.h>
#include <libavfilter/buffersink.h>
#include <libavfilter/buffersrc.h>
#include <libavutil/opt.h>
#include <libavutil/pixdesc.h>
#include <libswscale/swscale.h>
}

namespace CuImg
{
	/** @brief FFmpeg @c sws_scale 几何缩放选项（与同尺寸 @c SwsOptions 分离）。 */
	struct SwsResizeOptions
	{
		int Flags = SWS_BILINEAR; /**< [in] @c sws_scale 算法/标志（如 @c SWS_BILINEAR ） */
	};

	/** @brief FFmpeg @c gblur 高斯模糊选项。 */
	struct FFmpegGaussianBlurOptions
	{
		double Sigma = 1.0;  /**< [in] 水平方向标准差 */
		double SigmaV = -1.0; /**< [in] 垂直方向标准差；&lt;0 表示与 @c sigma 相同 */
		int Steps = 1;       /**< [in] 高斯近似步数 */
	};

	namespace Detail::FFmpegBlur
	{
		inline std::string AvErr(const int err)
		{
			char buf[AV_ERROR_MAX_STRING_SIZE]{};
			av_strerror(err, buf, sizeof(buf));
			return buf;
		}

		template <typename T>
		void ApplyGBlur(const std::uint8_t *src, const int srcStride, std::uint8_t *dst, const int dstStride,
						const int w, const int h, const FFmpegGaussianBlurOptions &opt)
		{
			if (w <= 0 || h <= 0)
				throw CuImg_StdException(u8"FFmpegContext::GaussianBlur: zero size");
			if (!(opt.Sigma > 0.0) || opt.Steps < 1)
				throw CuImg_StdException(u8"FFmpegContext::GaussianBlur: invalid sigma/steps");

			const auto fmt = CuVid::Detail::CuImgTypeToFFmpegType<T>{}();
			const auto rowBytes = static_cast<size_t>(w) * T::ColorSize();

			AVFilterGraph *graph = avfilter_graph_alloc();
			if (!graph)
				throw CuImg_StdException(u8"FFmpegContext::GaussianBlur: avfilter_graph_alloc failed");

			AVFilterContext *buffersrcCtx = nullptr;
			AVFilterContext *buffersinkCtx = nullptr;
			AVFilterInOut *outputs = nullptr;
			AVFilterInOut *inputs = nullptr;
			AVFrame *inFrame = nullptr;
			AVFrame *outFrame = nullptr;

			const auto cleanup = [&]() {
				av_frame_free(&inFrame);
				av_frame_free(&outFrame);
				avfilter_inout_free(&inputs);
				avfilter_inout_free(&outputs);
				avfilter_graph_free(&graph);
			};

			try
			{
				char srcArgs[256]{};
				std::snprintf(srcArgs, sizeof(srcArgs),
							  "video_size=%dx%d:pix_fmt=%d:time_base=1/1:pixel_aspect=1/1", w, h,
							  static_cast<int>(fmt));
				int ret = avfilter_graph_create_filter(&buffersrcCtx, avfilter_get_by_name("buffer"), "in", srcArgs,
													   nullptr, graph);
				if (ret < 0)
					throw CuImg_StdException(u8"FFmpegContext::GaussianBlur: buffer src: ",
											 CuStr::FromDirtyUtf8String(AvErr(ret)));

				buffersinkCtx = avfilter_graph_alloc_filter(graph, avfilter_get_by_name("buffersink"), "out");
				if (!buffersinkCtx)
					throw CuImg_StdException(u8"FFmpegContext::GaussianBlur: alloc buffersink failed");
				{
					enum AVPixelFormat pixFmts[] = {fmt, AV_PIX_FMT_NONE};
					ret = av_opt_set_int_list(buffersinkCtx, "pixel_formats", pixFmts, AV_PIX_FMT_NONE,
											  AV_OPT_SEARCH_CHILDREN);
					if (ret < 0)
						ret = av_opt_set_int_list(buffersinkCtx, "pix_fmts", pixFmts, AV_PIX_FMT_NONE,
												  AV_OPT_SEARCH_CHILDREN);
					if (ret < 0)
						throw CuImg_StdException(u8"FFmpegContext::GaussianBlur: set pixel format: ",
												 CuStr::FromDirtyUtf8String(AvErr(ret)));
					ret = avfilter_init_str(buffersinkCtx, nullptr);
					if (ret < 0)
						throw CuImg_StdException(u8"FFmpegContext::GaussianBlur: init buffersink: ",
												 CuStr::FromDirtyUtf8String(AvErr(ret)));
				}

				char filterDesc[128]{};
				if (opt.SigmaV < 0.0)
					std::snprintf(filterDesc, sizeof(filterDesc), "gblur=sigma=%f:steps=%d", opt.Sigma, opt.Steps);
				else
					std::snprintf(filterDesc, sizeof(filterDesc), "gblur=sigma=%f:steps=%d:sigmaV=%f", opt.Sigma,
								  opt.Steps, opt.SigmaV);

				outputs = avfilter_inout_alloc();
				inputs = avfilter_inout_alloc();
				if (!outputs || !inputs)
					throw CuImg_StdException(u8"FFmpegContext::GaussianBlur: avfilter_inout_alloc failed");

				outputs->name = av_strdup("in");
				outputs->filter_ctx = buffersrcCtx;
				outputs->pad_idx = 0;
				outputs->next = nullptr;
				inputs->name = av_strdup("out");
				inputs->filter_ctx = buffersinkCtx;
				inputs->pad_idx = 0;
				inputs->next = nullptr;

				ret = avfilter_graph_parse_ptr(graph, filterDesc, &inputs, &outputs, nullptr);
				if (ret < 0)
					throw CuImg_StdException(u8"FFmpegContext::GaussianBlur: parse gblur: ",
											 CuStr::FromDirtyUtf8String(AvErr(ret)));
				ret = avfilter_graph_config(graph, nullptr);
				if (ret < 0)
					throw CuImg_StdException(u8"FFmpegContext::GaussianBlur: graph config: ",
											 CuStr::FromDirtyUtf8String(AvErr(ret)));

				inFrame = av_frame_alloc();
				outFrame = av_frame_alloc();
				if (!inFrame || !outFrame)
					throw CuImg_StdException(u8"FFmpegContext::GaussianBlur: av_frame_alloc failed");

				inFrame->format = fmt;
				inFrame->width = w;
				inFrame->height = h;
				ret = av_frame_get_buffer(inFrame, 32);
				if (ret < 0)
					throw CuImg_StdException(u8"FFmpegContext::GaussianBlur: get_buffer: ",
											 CuStr::FromDirtyUtf8String(AvErr(ret)));
				for (int y = 0; y < h; ++y)
					std::memcpy(inFrame->data[0] + static_cast<size_t>(y) * static_cast<size_t>(inFrame->linesize[0]),
								src + static_cast<size_t>(y) * static_cast<size_t>(srcStride), rowBytes);

				ret = av_buffersrc_add_frame_flags(buffersrcCtx, inFrame, 0);
				if (ret < 0)
					throw CuImg_StdException(u8"FFmpegContext::GaussianBlur: buffersrc: ",
											 CuStr::FromDirtyUtf8String(AvErr(ret)));
				ret = av_buffersrc_add_frame_flags(buffersrcCtx, nullptr, 0);
				if (ret < 0)
					throw CuImg_StdException(u8"FFmpegContext::GaussianBlur: buffersrc flush: ",
											 CuStr::FromDirtyUtf8String(AvErr(ret)));

				ret = av_buffersink_get_frame(buffersinkCtx, outFrame);
				if (ret < 0)
					throw CuImg_StdException(u8"FFmpegContext::GaussianBlur: buffersink: ",
											 CuStr::FromDirtyUtf8String(AvErr(ret)));

				for (int y = 0; y < h; ++y)
					std::memcpy(dst + static_cast<size_t>(y) * static_cast<size_t>(dstStride),
								outFrame->data[0] + static_cast<size_t>(y) * static_cast<size_t>(outFrame->linesize[0]),
								rowBytes);
			}
			catch (...)
			{
				cleanup();
				throw;
			}
			cleanup();
		}
	}

	/** @brief 单帧 FFmpeg 图像；@c Raw 为拥有的 @c StdContext 。 */
	template <typename T>
	struct FFmpegContext : IImageContext<FFmpegContext<T>, T>,
						   ICreateable<FFmpegContext<T>>,
						   IResizeable<FFmpegContext<T>>,
						   IGaussianBlurrable<FFmpegContext<T>>
	{
		/** @brief FFmpeg 解码侧流信息。 */
		struct LoadInfo
		{
			int Index = -1; /**< [inout] 主流索引（对应 @c Decoder::Config.VideoIndex ）；未设为 @c -1 */
			std::vector<CuVid::FlagDictionary> Dict{}; /**< [out] 各流元数据，@c Dict[i] 对应 @c streams[i] */
		};

		/** @brief 编码配置（类型为 @c CuVid::Encoder&lt;T&gt;::EncodeConfig ）。 */
		using SaveParam = typename CuVid::Encoder<T>::EncodeConfig;

		StdContext<T> Ctx{}; /**< [inout] 拥有的连续像素缓冲 */
		LoadInfo Info{}; /**< [inout] FFmpeg 流元数据 */
		SaveParam Param{}; /**< [inout] 编码配置 */

		/**
		 * @brief 在内部 @c StdContext 上建图。
		 * @param[in] width 宽度
		 * @param[in] height 高度
		 */
		void Create(const size_t width, const size_t height) { Ctx.Create(width, height); }

		/** @brief 后端原生对象。 @return 见 @brief 。 */
		[[nodiscard]] StdContext<T> &Raw() { return Ctx; }
		/** @brief 后端原生对象。 @return 见 @brief 。 */
		[[nodiscard]] const StdContext<T> &Raw() const { return Ctx; }

		/** @brief 像素区起始字节指针。 @return 见 @brief 。 */
		[[nodiscard]] const std::uint8_t *DataBytes() const { return Ctx.DataBytes(); }
		/** @brief 像素区起始字节指针。 @return 见 @brief 。 */
		[[nodiscard]] std::uint8_t *DataBytes() { return Ctx.DataBytes(); }
		/** @brief 图像宽度（像素）。 @return 见 @brief 。 */
		[[nodiscard]] size_t Width() const { return Ctx.Width(); }
		/** @brief 图像高度（像素）。 @return 见 @brief 。 */
		[[nodiscard]] size_t Height() const { return Ctx.Height(); }
		/** @brief 像素区总字节数。 @return 见 @brief 。 */
		[[nodiscard]] size_t Size() const { return Ctx.Size(); }
		/** @brief 像素总数。 @return 见 @brief 。 */
		[[nodiscard]] size_t Count() const { return Ctx.Count(); }
		/** @brief 单行字节跨度。 @return 见 @brief 。 */
		[[nodiscard]] size_t Linesize() const { return Ctx.Linesize(); }
		/** @brief 是否无有效图像数据。 @return 见 @brief 。 */
		[[nodiscard]] bool Empty() const { return Ctx.Empty(); }

		/** @brief 加载侧信息。 @return 见 @brief 。 */
		[[nodiscard]] const LoadInfo &GetInfo() const { return Info; }
		/** @brief 加载侧信息。 @return 见 @brief 。 */
		[[nodiscard]] LoadInfo &GetInfo() { return Info; }
		/** @brief 保存参数。 @return 见 @brief 。 */
		[[nodiscard]] const SaveParam &GetParam() const { return Param; }
		/** @brief 保存参数。 @return 见 @brief 。 */
		[[nodiscard]] SaveParam &GetParam() { return Param; }

		/** @brief 以 @c *this 为源缩放到 @p w×@p h ，返回新上下文（默认 @c sws_scale 选项；不修改 @c *this ）。 @param[in] w 目标宽度 @param[in] h 目标高度 @return 新 @c FFmpegContext */
		[[nodiscard]] FFmpegContext Resize(const size_t w, const size_t h) const
		{
			return Resize(w, h, SwsResizeOptions{});
		}
		/**
		 * @brief 以 @c *this 为源缩放，返回新上下文（不修改 @c *this ）。
		 * @param[in] w 目标宽度
		 * @param[in] h 目标高度
		 * @param[in] opt @c sws_scale 选项
		 * @return 新 @c FFmpegContext
		 */
		[[nodiscard]] FFmpegContext Resize(const size_t w, const size_t h, const SwsResizeOptions &opt) const
		{
			FFmpegContext out{};
			Resize(out, w, h, opt);
			return out;
		}
		/** @brief 原地缩放 @c *this （源即自身，默认选项）。 @param[in] w 目标宽度 @param[in] h 目标高度 */
		void ResizeInplace(const size_t w, const size_t h) { ResizeInplace(w, h, SwsResizeOptions{}); }
		/** @brief 原地缩放 @c *this （源即自身）。 @param[in] w 目标宽度 @param[in] h 目标高度 @param[in] opt 缩放选项 */
		void ResizeInplace(const size_t w, const size_t h, const SwsResizeOptions &opt)
		{
			FFmpegContext tmp{};
			Resize(tmp, w, h, opt);
			*this = std::move(tmp);
		}
		/** @brief 以 @c *this 为源缩放写入 @p dest （默认选项；不修改 @c *this ）。 @tparam DestCtx 可写目标上下文 */
		template <typename DestCtx>
		void Resize(DestCtx &dest, const size_t w, const size_t h) const
		{
			Resize(dest, w, h, SwsResizeOptions{});
		}
		/**
		 * @brief 以 @c *this 为源缩放写入 @p dest （不修改 @c *this ）。
		 * @tparam DestCtx 可写连续缓冲目标（须 @c Createable ）
		 * @param[out] dest 输出上下文
		 * @param[in] w 目标宽度
		 * @param[in] h 目标高度
		 * @param[in] opt 缩放选项
		 */
		template <typename DestCtx>
		void Resize(DestCtx &dest, const size_t w, const size_t h, const SwsResizeOptions &opt) const
		{
			resizeInto(*this, dest, w, h, opt);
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
		void ResizeInplace(const SrcCtx &src, const size_t w, const size_t h, const SwsResizeOptions &opt = {})
		{
			resizeInto(src, *this, w, h, opt);
		}

		/** @brief 以 @c *this 为源高斯模糊，返回新上下文（默认 @c gblur 选项；不修改 @c *this ）。 @return 新 @c FFmpegContext */
		[[nodiscard]] FFmpegContext GaussianBlur() const { return GaussianBlur(FFmpegGaussianBlurOptions{}); }
		/** @brief 以 @c *this 为源高斯模糊，返回新上下文（不修改 @c *this ）。 @param[in] opt 模糊选项 @return 新 @c FFmpegContext */
		[[nodiscard]] FFmpegContext GaussianBlur(const FFmpegGaussianBlurOptions &opt) const
		{
			FFmpegContext out{};
			GaussianBlur(out, opt);
			return out;
		}
		/** @brief 原地高斯模糊 @c *this （源即自身，默认选项）。 */
		void GaussianBlurInplace() { GaussianBlurInplace(FFmpegGaussianBlurOptions{}); }
		/** @brief 原地高斯模糊 @c *this （源即自身）。 */
		void GaussianBlurInplace(const FFmpegGaussianBlurOptions &opt)
		{
			FFmpegContext tmp{};
			GaussianBlur(tmp, opt);
			*this = std::move(tmp);
		}
		/** @brief 以 @c *this 为源高斯模糊写入 @p dest （默认选项；不修改 @c *this ）。 */
		template <typename DestCtx>
		void GaussianBlur(DestCtx &dest) const
		{
			GaussianBlur(dest, FFmpegGaussianBlurOptions{});
		}
		/**
		 * @brief 以 @c *this 为源高斯模糊写入 @p dest （不修改 @c *this ）。
		 * @tparam DestCtx 可写连续缓冲目标
		 */
		template <typename DestCtx>
		void GaussianBlur(DestCtx &dest, const FFmpegGaussianBlurOptions &opt) const
		{
			blurInto(*this, dest, opt);
		}
		/**
		 * @brief 以 @p src 为源高斯模糊写入 @c *this 。
		 * @tparam SrcCtx 连续缓冲源上下文
		 */
		template <typename SrcCtx>
			requires ContinuousBufferContext<SrcCtx>
		void GaussianBlurInplace(const SrcCtx &src, const FFmpegGaussianBlurOptions &opt = {})
		{
			blurInto(src, *this, opt);
		}

	private:
		template <typename SrcLike, typename DestCtx>
		static void blurInto(const SrcLike &src, DestCtx &dest, const FFmpegGaussianBlurOptions &opt)
		{
			const auto w = src.Width();
			const auto h = src.Height();
			if constexpr (std::is_same_v<DestCtx, FFmpegContext>)
			{
				if (dest.Width() != w || dest.Height() != h)
					dest.Create(w, h);
			}
			else
			{
				static_assert(Createable<DestCtx> && ContinuousBufferContext<DestCtx>,
							  "FFmpegContext::GaussianBlur dest must be Createable continuous context");
				if (dest.Width() != w || dest.Height() != h)
					dest.Create(w, h);
			}
			Detail::FFmpegBlur::ApplyGBlur<T>(src.DataBytes(), static_cast<int>(src.Linesize()), dest.DataBytes(),
											  static_cast<int>(dest.Linesize()), static_cast<int>(w),
											  static_cast<int>(h), opt);
		}

		template <typename SrcLike, typename DestCtx>
		static void resizeInto(const SrcLike &src, DestCtx &dest, const size_t w, const size_t h, const SwsResizeOptions &opt)
		{
			if (w == 0 || h == 0)
				throw CuImg_StdException(u8"FFmpegContext::Resize: zero size");

			const auto fmt = CuVid::Detail::CuImgTypeToFFmpegType<T>{}();
			const int srcW = static_cast<int>(src.Width());
			const int srcH = static_cast<int>(src.Height());
			const int dstW = static_cast<int>(w);
			const int dstH = static_cast<int>(h);

			if constexpr (std::is_same_v<DestCtx, FFmpegContext>)
			{
				if (dest.Width() != w || dest.Height() != h)
					dest.Create(w, h);
			}
			else
			{
				static_assert(Createable<DestCtx> && ContinuousBufferContext<DestCtx>,
							  "FFmpegContext::Resize dest must be Createable continuous context");
				if (dest.Width() != w || dest.Height() != h)
					dest.Create(w, h);
			}

			SwsContext *sws = CuVid::AV::SwsGetCachedContext(nullptr, srcW, srcH, fmt, dstW, dstH, fmt, opt.Flags,
															  nullptr, nullptr, nullptr);
			const uint8_t *srcSlice[4] = {src.DataBytes(), nullptr, nullptr, nullptr};
			int srcStride[4] = {static_cast<int>(src.Linesize()), 0, 0, 0};
			uint8_t *dstSlice[4] = {dest.DataBytes(), nullptr, nullptr, nullptr};
			int dstStride[4] = {static_cast<int>(dest.Linesize()), 0, 0, 0};

			const int scaled = sws_scale(sws, srcSlice, srcStride, 0, srcH, dstSlice, dstStride);
			sws_freeContext(sws);
			if (scaled <= 0)
				throw CuImg_StdException(u8"FFmpegContext::Resize: sws_scale failed");
		}
	};

	template <typename T>
	/** @brief FFmpeg/CuVid 多帧图像容器。 */
	struct MultiFFmpegContext : IMultiImageContext<MultiFFmpegContext<T>, ImageView<T>>,
								IMultiCreateable<MultiFFmpegContext<T>>
	{
		using LoadInfo = typename FFmpegContext<T>::LoadInfo; /**< 加载信息类型 */
		using SaveParam = typename FFmpegContext<T>::SaveParam; /**< 保存参数类型 */

		std::vector<StdContext<T>> Images{}; /**< [inout] 各帧 Std 缓冲 */
		LoadInfo Info{}; /**< [inout] 加载信息 */
		SaveParam Param{}; /**< [inout] 编码配置 */

		/** @brief 默认构造空容器。 */
		MultiFFmpegContext() = default;
		/** @brief 深拷贝各帧与元数据。 @param[in] other 源容器 */
		MultiFFmpegContext(const MultiFFmpegContext &other) { copyFrom(other); }
		/** @brief 深拷贝赋值。 @param[in] other 源容器 @return *this */
		MultiFFmpegContext &operator=(const MultiFFmpegContext &other)
		{
			if (this != &other)
				copyFrom(other);
			return *this;
		}
		/** @brief 移动构造。 */
		MultiFFmpegContext(MultiFFmpegContext &&) noexcept = default;
		/** @brief 移动赋值。 @return *this */
		MultiFFmpegContext &operator=(MultiFFmpegContext &&) noexcept = default;

		/**
		 * @brief 分配 @p n 帧空白 @c StdContext 。
		 * @param[in] n 帧数
		 * @param[in] width 单帧宽度
		 * @param[in] height 单帧高度
		 */
		void Create(const size_t n, const size_t width, const size_t height)
		{
			Images.clear();
			Images.resize(n);
			for (auto &frame : Images)
				frame.Create(width, height);
		}

		/** @brief 帧数。 @return 见 @brief 。 */
		[[nodiscard]] size_t Size() const { return Images.size(); }
		/** @brief 是否无有效图像数据。 @return 见 @brief 。 */
		[[nodiscard]] bool Empty() const { return Images.empty(); }

		/** @brief 后端原生对象。 @return 见 @brief 。 */
		[[nodiscard]] const std::vector<StdContext<T>> &Raw() const { return Images; }
		/** @brief 后端原生对象。 @return 见 @brief 。 */
		[[nodiscard]] std::vector<StdContext<T>> &Raw() { return Images; }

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
		 * @return @c ImageView
		 */
		[[nodiscard]] ImageView<T> At(const size_t index)
		{
			if (index >= Images.size())
				throw CuImg_StdException(u8"MultiFFmpegContext index out of range");
			auto &frame = Images[index];
			if (frame.Empty())
				return {};
			return ImageView<T>(frame.DataBytes(), frame.Width(), frame.Height(), frame.Linesize());
		}
		/** @brief 只读取得帧视图。 @param[in] index 帧索引 @return @c ConstImageView */
		[[nodiscard]] ConstImageView<T> At(const size_t index) const
		{
			if (index >= Images.size())
				throw CuImg_StdException(u8"MultiFFmpegContext index out of range");
			const auto &frame = Images[index];
			if (frame.Empty())
				return {};
			return ConstImageView<T>(frame.DataBytes(), frame.Width(), frame.Height(), frame.Linesize());
		}

	private:
		void copyFrom(const MultiFFmpegContext &other)
		{
			Info = other.Info;
			Param = other.Param;
			Images.clear();
			Images.reserve(other.Images.size());
			for (const auto &srcFrame : other.Images)
			{
				if (srcFrame.Empty())
				{
					Images.emplace_back();
					continue;
				}
				StdContext<T> frame{};
				frame.Create(srcFrame.Width(), srcFrame.Height());
				frame.GetInfo() = srcFrame.GetInfo();
				frame.GetParam() = srcFrame.GetParam();
				std::copy_n(srcFrame.DataBytes(), srcFrame.Size(), frame.DataBytes());
				Images.push_back(std::move(frame));
			}
		}
	};
}
#endif
