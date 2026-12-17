#pragma once

/**
 * @file Video.hpp
 * @brief 基于 FFmpeg 的音视频编解码（命名空间 @c CuVid ：@c AV / Decoder/Encoder 等）。
 *
 * @par 依赖
 * - 需链接 libavdevice / libav* / swscale / swresample；图像模糊另需 libavfilter。
 * - 与图像模块联用时可配合 @c CU_IMG_HAS_FFMPEG 。
 */

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <utility>
#include <vector>
#include <array>
#include <unordered_set>
#include <variant>
#include <functional>
#include <type_traits>
#include <thread>
#include <span>
#include <optional>
#include <initializer_list>

extern "C"
{
#include <libavdevice/avdevice.h>
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/avutil.h>
#include <libavutil/imgutils.h>
#include <libswscale/swscale.h>
#include <libswresample/swresample.h>
}

#include "../Image/Color.hpp"
#include "../String/String.hpp"
#include "../Convert/Convert.hpp"
#include "../Log/LogLevel.hpp"
#include "../Utility/Utility.hpp"

/**
 * @namespace CuVid
 * @brief 基于 FFmpeg 的音视频解复用、解码与封装、编码门面（@c Decoder / @c Encoder 等）。
 */
namespace CuVid
{
    /** @brief CuVid 模块抛出的异常类型。 */
    CuExcept_MakeException(Exception, CuExcept, U8Exception);
    
#define CuVid__Except(...) ::CuVid::Exception(CuStr::FormatU8(__VA_ARGS__))
#define CuVid__ThrowEx(...) throw CuVid__Except(__VA_ARGS__)

    namespace Detail
    {
        template <typename>
        inline constexpr bool AlwaysFalse = false;

        template <typename T, size_t S>
        constexpr const char *GetFilename(const T (&str)[S], size_t i = S - 1)
        {
            for (; i > 0; --i)
                if (str[i] == '/')
                    return &str[i + 1];
            return str;
        }
    }

    /**
     * @namespace CuVid::AV
     * @brief FFmpeg C API 薄封装与内存流 IO；错误码转为 @c CuVid::Exception 抛出。
     */
    namespace AV
    {
            /** @brief 进程内一次性注册 FFmpeg 设备（静态初始化触发）。 */
            [[maybe_unused]] static bool Inited = []()
            {
#if defined(LIBAVDEVICE_VERSION_MAJOR) && (LIBAVDEVICE_VERSION_MAJOR < 60)
                avdevice_register_all();
#elif defined(FF_API_NEXT)
                avdevice_register_all();
#endif
                return true;
            }();

            /**
             * @brief 将 FFmpeg 负错误码转为可读字符串。
             * @param[in] err FFmpeg 返回值（通常 &lt; 0）。
             * @return 错误描述文本。
             */
            inline std::string AvStrError(const int err)
            {
                constexpr auto BufSize = 4096;
                char buf[BufSize]{0};
                if (const auto ret = av_strerror(err, buf, BufSize); ret < 0)
                    return CuStr::Format("error code {}", ret);
                return std::string(buf);
            }

#define CuVid__FfApiLess0(api, ...)                    \
    const auto ret = api(__VA_ARGS__);             \
    if (ret < 0)                                   \
        CuVid__ThrowEx("[" #api "] {}", AvStrError(ret)); \
    return ret

#define CuVid__FfApiEqNull(api, tip, behavior, ...)                \
    const auto ctx = api(__VA_ARGS__);                         \
    if (ctx == nullptr)                                        \
        CuVid__ThrowEx("[" #api "] the " tip " cannot be " behavior); \
    return ctx

#define CuVid__FfApiEqNullAlloc(api, tip, ...) CuVid__FfApiEqNull(api, tip, "allocated", __VA_ARGS__)

            /**
             * @brief 封装 @c avformat_open_input ；失败时抛出 @c CuVid::Exception 。
             * @param[out] ps 输出的 @c AVFormatContext 指针。
             * @param[in] url 媒体 URL 或路径；内存 IO 时可为 @c nullptr 。
             * @param[in] fmt 强制输入格式；可为 @c nullptr 自动探测。
             * @param[in,out] options 打开选项字典。
             * @return FFmpeg 返回值（成功时 ≥ 0）。
             */
            inline int AvformatOpenInput(AVFormatContext **ps, const char *url, const AVInputFormat *fmt, AVDictionary **options)
            {
                CuVid__FfApiLess0(avformat_open_input, ps, url, fmt, options);
            }

            /**
             * @brief 封装 @c av_find_input_format ；失败时抛出 @c CuVid::Exception 。
             * @param[in] short_name 封装短名。
             * @return 输入格式描述指针。
             */
            inline const AVInputFormat *AvFindInputFormat(const char *short_name)
            {
                const auto *fmt = av_find_input_format(short_name);
                if (fmt == nullptr)
                    CuVid__ThrowEx("[av_find_input_format] the format<", short_name, "> cannot be find");
                return fmt;
            }

            /**
             * @brief 封装 @c avio_alloc_context ；失败时抛出 @c CuVid::Exception 。
             * @param[in] buffer IO 缓冲。
             * @param[in] buffer_size 缓冲大小。
             * @param[in] write_flag 非 0 表示写模式。
             * @param[in] opaque 回调用户数据。
             * @param[in] read_packet 读回调。
             * @param[in] write_packet 写回调。
             * @param[in] seek 定位回调。
             * @return 新分配的 @c AVIOContext 。
             */
            inline AVIOContext *AvioAllocContext(
                unsigned char *buffer,
                int buffer_size,
                int write_flag,
                void *opaque,
                int (*read_packet)(void *opaque, uint8_t *buf, int buf_size),
                int (*write_packet)(void *opaque, 
#if !FF_API_AVIO_WRITE_NONCONST
                    const
#endif
                    uint8_t *buf, int buf_size),
                int64_t (*seek)(void *opaque, int64_t offset, int whence))
            {
                CuVid__FfApiEqNullAlloc(avio_alloc_context, "AVIO", buffer, buffer_size, write_flag, opaque, read_packet, write_packet, seek);
            }

            /**
             * @brief 封装 @c av_malloc ；失败时抛出 @c CuVid::Exception 。
             * @param[in] size 分配字节数。
             * @return 对齐堆内存指针。
             */
            inline void *AvMalloc(size_t size)
            {
                CuVid__FfApiEqNullAlloc(av_malloc, "buffer", size);
            }

            /**
             * @brief 封装 @c avformat_alloc_context ；失败时抛出 @c CuVid::Exception 。
             * @return 新分配的 @c AVFormatContext 。
             */
            inline AVFormatContext *AvformatAllocContext()
            {
                CuVid__FfApiEqNullAlloc(avformat_alloc_context, "AVFormat");
            }

            /**
             * @brief 封装 @c avformat_close_input 。
             * @param[in,out] s 格式上下文指针的地址；关闭后置 @c nullptr 。
             */
            inline void AvformatCloseInput(AVFormatContext **s)
            {
                avformat_close_input(s);
            }

            /**
             * @brief 封装 @c avformat_find_stream_info ；失败时抛出 @c CuVid::Exception 。
             * @param[in] ic 已打开的格式上下文。
             * @param[in,out] options 探测选项。
             * @return FFmpeg 返回值（成功时 ≥ 0）。
             */
            inline int AvformatFindStreamInfo(AVFormatContext *ic, AVDictionary **options)
            {
                CuVid__FfApiLess0(avformat_find_stream_info, ic, options);
            }

            /**
             * @brief 封装 @c av_find_best_stream ；失败时抛出 @c CuVid::Exception 。
             * @param[in] ic 格式上下文。
             * @param[in] type 媒体类型。
             * @param[in] wanted_stream_nb 期望流索引，或 @c AVSTREAM_FILTER_ALL 。
             * @param[in] related_stream 相关流索引。
             * @param[out] decoder_ret 可选输出解码器指针。
             * @param[in] flags 查找标志。
             * @return 选中的流索引。
             */
            inline int AvFindBestStream(AVFormatContext *ic,
                                        enum AVMediaType type,
                                        int wanted_stream_nb,
                                        int related_stream,
                                        const AVCodec **decoder_ret,
                                        int flags)
            {
                const auto ret = av_find_best_stream(ic, type, wanted_stream_nb, related_stream, decoder_ret, flags);
                if (ret < 0)
                    CuVid__ThrowEx("[av_find_best_stream] {}", AvStrError(ret));
                return ret;
            }

            /**
             * @brief 封装 @c avcodec_alloc_context3 ；失败时抛出 @c CuVid::Exception 。
             * @param[in] codec 编解码器；可为 @c nullptr 。
             * @return 新分配的 @c AVCodecContext 。
             */
            inline AVCodecContext *AvcodecAllocContext3(const AVCodec *codec)
            {
                CuVid__FfApiEqNullAlloc(avcodec_alloc_context3, "AVCodec", codec);
            }

            /**
             * @brief 封装 @c avcodec_parameters_to_context ；失败时抛出 @c CuVid::Exception 。
             * @param[in,out] codec 目标编解码上下文。
             * @param[in] par 流参数。
             * @return FFmpeg 返回值。
             */
            inline int AvcodecParametersToContext(AVCodecContext *codec,
                                                  const AVCodecParameters *par)
            {
                CuVid__FfApiLess0(avcodec_parameters_to_context, codec, par);
            }

            /**
             * @brief 封装 @c avcodec_open2 ；失败时抛出 @c CuVid::Exception 。
             * @param[in,out] avctx 编解码上下文。
             * @param[in] codec 编解码器。
             * @param[in,out] options 私有选项。
             * @return FFmpeg 返回值。
             */
            inline int AvcodecOpen2(AVCodecContext *avctx, const AVCodec *codec, AVDictionary **options)
            {
                CuVid__FfApiLess0(avcodec_open2, avctx, codec, options);
            }

            /**
             * @brief 封装 @c sws_getCachedContext ；失败时抛出 @c CuVid::Exception 。
             * @param[in] context 既有上下文，或 @c nullptr 新建。
             * @param[in] srcW 源宽。
             * @param[in] srcH 源高。
             * @param[in] srcFormat 源像素格式。
             * @param[in] dstW 目标宽。
             * @param[in] dstH 目标高。
             * @param[in] dstFormat 目标像素格式。
             * @param[in] flags 缩放算法标志。
             * @param[in] srcFilter 源滤镜。
             * @param[in] dstFilter 目标滤镜。
             * @param[in] param 额外参数。
             * @return @c SwsContext 指针。
             */
            inline struct SwsContext *SwsGetCachedContext(struct SwsContext *context,
                                                          int srcW, int srcH, enum AVPixelFormat srcFormat,
                                                          int dstW, int dstH, enum AVPixelFormat dstFormat,
                                                          int flags, SwsFilter *srcFilter,
                                                          SwsFilter *dstFilter, const double *param)
            {
                CuVid__FfApiEqNullAlloc(sws_getCachedContext, "SWS", context, srcW, srcH, srcFormat, dstW, dstH, dstFormat, flags, srcFilter, dstFilter, param);
            }

            /**
             * @brief 封装 @c av_frame_alloc ；失败时抛出 @c CuVid::Exception 。
             * @return 新 @c AVFrame 。
             */
            inline AVFrame *AvFrameAlloc()
            {
                CuVid__FfApiEqNullAlloc(av_frame_alloc, "AVFrame", );
            }

            /**
             * @brief 封装 @c av_image_get_buffer_size ；失败时抛出 @c CuVid::Exception 。
             * @param[in] pix_fmt 像素格式。
             * @param[in] width 宽度。
             * @param[in] height 高度。
             * @param[in] align 行对齐。
             * @return 所需缓冲字节数。
             */
            inline int AvImageGetBufferSize(enum AVPixelFormat pix_fmt, int width, int height, int align)
            {
                CuVid__FfApiLess0(av_image_get_buffer_size, pix_fmt, width, height, align);
            }

            /**
             * @brief 封装 @c av_image_fill_arrays ；失败时抛出 @c CuVid::Exception 。
             * @param[out] dst_data 平面指针数组。
             * @param[out] dst_linesize 行跨度数组。
             * @param[in] src 连续像素缓冲。
             * @param[in] pix_fmt 像素格式。
             * @param[in] width 宽度。
             * @param[in] height 高度。
             * @param[in] align 对齐。
             * @return FFmpeg 返回值。
             */
            inline int AvImageFillArrays(uint8_t *dst_data[4], int dst_linesize[4],
                                         const uint8_t *src, enum AVPixelFormat pix_fmt, int width, int height, int align)
            {
                CuVid__FfApiLess0(av_image_fill_arrays, dst_data, dst_linesize, src, pix_fmt, width, height, align);
            }

            /**
             * @brief 封装 @c av_packet_alloc ；失败时抛出 @c CuVid::Exception 。
             * @return 新 @c AVPacket 。
             */
            inline AVPacket *AvPacketAlloc()
            {
                CuVid__FfApiEqNullAlloc(av_packet_alloc, "AVPacket");
            }

            /**
             * @brief 封装 @c avcodec_send_packet ；失败时抛出 @c CuVid::Exception 。
             * @param[in,out] avctx 解码/编码上下文。
             * @param[in] avpkt 输入包；冲刷时可为 @c nullptr 。
             * @return FFmpeg 返回值。
             */
            inline int AvcodecSendPacket(AVCodecContext *avctx, const AVPacket *avpkt)
            {
                CuVid__FfApiLess0(avcodec_send_packet, avctx, avpkt);
            }

            /**
             * @brief 封装 @c sws_setColorspaceDetails ；失败时抛出 @c CuVid::Exception 。
             * @param[in] c 缩放上下文。
             * @param[in] inv_table 逆色度表。
             * @param[in] srcRange 源范围。
             * @param[in] table 色度表。
             * @param[in] dstRange 目标范围。
             * @param[in] brightness 亮度。
             * @param[in] contrast 对比度。
             * @param[in] saturation 饱和度。
             * @return FFmpeg 返回值。
             */
            inline int SwsGetColorspaceDetails(struct SwsContext *c, const int inv_table[4],
                                               int srcRange, const int table[4], int dstRange,
                                               int brightness, int contrast, int saturation)
            {
                CuVid__FfApiLess0(sws_setColorspaceDetails, c, inv_table, srcRange, table, dstRange, brightness, contrast, saturation);
            }

            /**
             * @brief 封装 @c av_read_frame ；失败时抛出 @c CuVid::Exception 。
             * @param[in] s 格式上下文。
             * @param[out] pkt 输出包。
             * @return FFmpeg 返回值。
             */
            inline int AvReadFrame(AVFormatContext *s, AVPacket *pkt)
            {
                CuVid__FfApiLess0(av_read_frame, s, pkt);
            }

            /**
             * @brief 封装 @c avformat_alloc_output_context2 ；失败时抛出 @c CuVid::Exception 。
             * @param[out] ctx 输出格式上下文。
             * @param[in] oformat 输出格式；可为 @c nullptr 。
             * @param[in] format_name 格式名；可为 @c nullptr 。
             * @param[in] filename 文件名提示。
             * @return FFmpeg 返回值。
             */
            inline int AvformatAllocOutputContext2(AVFormatContext **ctx, const AVOutputFormat *oformat,
                                                   const char *format_name, const char *filename)
            {
                CuVid__FfApiLess0(avformat_alloc_output_context2, ctx, oformat, format_name, filename);
            }

            /**
             * @brief 封装 @c avcodec_find_encoder ；失败时抛出 @c CuVid::Exception 。
             * @param[in] id 编码器 ID。
             * @return 编码器描述指针。
             */
            inline const AVCodec *AvcodecFindEncoder(enum AVCodecID id)
            {
                const auto ctx = avcodec_find_encoder(id);
                if (ctx == nullptr)
                    CuVid__ThrowEx("[avcodec_find_encoder] the encoder<{}> cannot be find", avcodec_get_name(id));
                return ctx;
            }

            /**
             * @brief 封装 @c avcodec_find_encoder_by_name ；失败时抛出 @c CuVid::Exception 。
             * @param[in] name 编码器名称。
             * @return 编码器描述指针。
             */
            inline const AVCodec *AvcodecFindEncoderByName(const char *name)
            {
                const auto ctx = avcodec_find_encoder_by_name(name);
                if (ctx == nullptr)
                    CuVid__ThrowEx("[avcodec_find_encoder_by_name] the encoder<{}> cannot be find", name);
                return ctx;
            }

            /**
             * @brief 封装 @c avformat_new_stream ；失败时抛出 @c CuVid::Exception 。
             * @param[in] s 输出格式上下文。
             * @param[in] c 编解码器提示；可为 @c nullptr 。
             * @return 新流指针。
             */
            inline AVStream *AvformatNewStream(AVFormatContext *s, const AVCodec *c)
            {
                CuVid__FfApiEqNullAlloc(avformat_new_stream, "Stream", s, c);
            }

            /**
             * @brief 封装 @c av_channel_layout_copy ；失败时抛出 @c CuVid::Exception 。
             * @param[out] dst 目标声道布局。
             * @param[in] src 源声道布局。
             * @return FFmpeg 返回值。
             */
            inline int AvChannelLayoutCopy(AVChannelLayout *dst, const AVChannelLayout *src)
            {
                CuVid__FfApiLess0(av_channel_layout_copy, dst, src);
            }

            /**
             * @brief 封装 @c av_dict_copy ；失败时抛出 @c CuVid::Exception 。
             * @param[in,out] dst 目标字典。
             * @param[in] src 源字典。
             * @param[in] flags 拷贝标志。
             * @return FFmpeg 返回值。
             */
            inline int AvDictCopy(AVDictionary **dst, const AVDictionary *src, int flags)
            {
                CuVid__FfApiLess0(av_dict_copy, dst, src, flags);
            }

            /**
             * @brief 封装 @c av_frame_get_buffer ；失败时抛出 @c CuVid::Exception 。
             * @param[in,out] frame 帧对象。
             * @param[in] align 缓冲对齐。
             * @return FFmpeg 返回值。
             */
            inline int AvFrameGetBuffer(AVFrame *frame, int align)
            {
                CuVid__FfApiLess0(av_frame_get_buffer, frame, align);
            }

            /**
             * @brief 封装 @c avcodec_parameters_from_context ；失败时抛出 @c CuVid::Exception 。
             * @param[out] par 流参数输出。
             * @param[in] codec 已配置的编解码上下文。
             * @return FFmpeg 返回值。
             */
            inline int AvcodecParametersFromContext(AVCodecParameters *par,
                                                    const AVCodecContext *codec)
            {
                CuVid__FfApiLess0(avcodec_parameters_from_context, par, codec);
            }

            /**
             * @brief 封装 @c avio_open ；失败时抛出 @c CuVid::Exception 。
             * @param[out] s IO 上下文指针。
             * @param[in] url 路径或 URL。
             * @param[in] flags 读写标志。
             * @return FFmpeg 返回值。
             */
            inline int AvioOpen(AVIOContext **s, const char *url, int flags)
            {
                CuVid__FfApiLess0(avio_open, s, url, flags);
            }

            /**
             * @brief 封装 @c avio_open2 ；失败时抛出 @c CuVid::Exception 。
             * @param[out] s IO 上下文指针。
             * @param[in] url 路径或 URL。
             * @param[in] flags 读写标志。
             * @param[in] int_cb 中断回调。
             * @param[in,out] options 选项字典。
             * @return FFmpeg 返回值。
             */
            inline int AvioOpen2(AVIOContext **s, const char *url, int flags, const AVIOInterruptCB *int_cb, AVDictionary **options)
            {
                CuVid__FfApiLess0(avio_open2, s, url, flags, int_cb, options);
            }

            /**
             * @brief 封装 @c avformat_write_header ；失败时抛出 @c CuVid::Exception 。
             * @param[in] s 输出格式上下文。
             * @param[in,out] options muxer 选项。
             * @return FFmpeg 返回值。
             */
            inline int AvformatWriteHeader(AVFormatContext *s, AVDictionary **options)
            {
                CuVid__FfApiLess0(avformat_write_header, s, options);
            }

            /**
             * @brief 封装 @c av_write_trailer ；失败时抛出 @c CuVid::Exception 。
             * @param[in] s 输出格式上下文。
             * @return FFmpeg 返回值。
             */
            inline int AvWriteTrailer(AVFormatContext *s)
            {
                CuVid__FfApiLess0(av_write_trailer, s);
            }

            /**
             * @brief 封装 @c avcodec_send_frame ；失败时抛出 @c CuVid::Exception 。
             * @param[in,out] avctx 编码上下文。
             * @param[in] frame 输入帧；冲刷时可为 @c nullptr 。
             * @return FFmpeg 返回值。
             */
            inline int AvcodecSendFrame(AVCodecContext *avctx, const AVFrame *frame)
            {
                CuVid__FfApiLess0(avcodec_send_frame, avctx, frame);
            }

            /**
             * @brief 封装 @c av_frame_make_writable ；失败时抛出 @c CuVid::Exception 。
             * @param[in,out] frame 帧对象。
             * @return FFmpeg 返回值。
             */
            inline int AvFrameMakeWritable(AVFrame *frame)
            {
                CuVid__FfApiLess0(av_frame_make_writable, frame);
            }

            /**
             * @brief 封装 @c avcodec_receive_packet ；失败时抛出 @c CuVid::Exception 。
             * @param[in,out] avctx 编码上下文。
             * @param[out] avpkt 输出包。
             * @return FFmpeg 返回值。
             */
            inline int AvcodecReceivePacket(AVCodecContext *avctx, AVPacket *avpkt)
            {
                CuVid__FfApiLess0(avcodec_receive_packet, avctx, avpkt);
            }

            /**
             * @brief 封装 @c av_interleaved_write_frame ；失败时抛出 @c CuVid::Exception 。
             * @param[in] s 输出格式上下文。
             * @param[in] pkt 待写入包（所有权转移给 muxer）。
             * @return FFmpeg 返回值。
             */
            inline int AvInterleavedWriteFrame(AVFormatContext *s, AVPacket *pkt)
            {
                CuVid__FfApiLess0(av_interleaved_write_frame, s, pkt);
            }

            /**
             * @brief 封装 @c av_dict_set ；失败时抛出 @c CuVid::Exception 。
             * @param[in,out] pm 字典指针的地址。
             * @param[in] key 键。
             * @param[in] value 值。
             * @param[in] flags 字典标志。
             * @return FFmpeg 返回值。
             */
            inline int AvDictSet(AVDictionary **pm, const char *key, const char *value, const int flags)
            {
                CuVid__FfApiLess0(av_dict_set, pm, key, value, flags);
            }

            /**
             * @brief 封装 @c av_dict_set_int ；失败时抛出 @c CuVid::Exception 。
             * @param[in,out] pm 字典指针的地址。
             * @param[in] key 键。
             * @param[in] value 整型值。
             * @param[in] flags 字典标志。
             * @return FFmpeg 返回值。
             */
            inline int AvDictSetInt(AVDictionary **pm, const char *key, int64_t value, int flags)
            {
                CuVid__FfApiLess0(av_dict_set_int, pm, key, value, flags);
            }

            /**
             * @brief 封装 @c av_dict_get （不抛错，未找到返回 @c nullptr ）。
             * @param[in] dict 字典。
             * @param[in] key 键。
             * @param[in] prev 上一匹配项；首次查找为 @c nullptr 。
             * @param[in] flags 匹配标志。
             * @return 字典项指针或 @c nullptr 。
             */
            inline AVDictionaryEntry *AvDictGet(AVDictionary *dict, const char *key, const AVDictionaryEntry *prev, const int flags)
            {
                return av_dict_get(dict, key, prev, flags);
            }

            /**
             * @brief 只读内存字节流，供 @c AVIOContext 按 FFmpeg 语义 @c read/seek 。
             */
            class MemoryStream
            {
            public:
                MemoryStream() = delete;

                /**
                 * @brief 绑定外部或托管的只读缓冲。
                 * @param[in] data 数据首地址。
                 * @param[in] size 数据长度（字节）。
                 * @param[in] keep 为 @c true 时拷贝并持有数据，否则仅借用指针。
                 */
                MemoryStream(const uint8_t *data, const uint64_t size, const bool keep = false) : size_(size), keep_(keep)
                {
                    if (keep)
                    {
                        auto *newData = new uint8_t[size];
                        std::copy_n(data, size, newData);
                        this->data_ = newData;
                    }
                    else
                    {
                        this->data_ = data;
                    }
                }

                /**
                 * @brief 拷贝构造（@p keep 为真时深拷贝字节）。
                 * @param[in] ms 源流。
                 */
                MemoryStream(const MemoryStream &ms)
                {
                    this->size_ = ms.size_;
                    if (ms.keep_)
                    {
                        auto *newData = new uint8_t[this->size_];
                        std::copy_n(ms.data_, ms.size_, newData);
                        this->data_ = newData;
                    }
                    else
                    {
                        this->data_ = ms.data_;
                    }
                    this->keep_ = ms.keep_;
                    this->index_ = ms.index_;
                }

                /**
                 * @brief 移动构造。
                 * @param[in] ms 源流（移后置于有效但未指定状态）。
                 */
                MemoryStream(MemoryStream &&ms) noexcept
                {
                    this->size_ = ms.size_;
                    this->data_ = ms.data_;
                    ms.data_ = nullptr;
                    this->keep_ = ms.keep_;
                    this->index_ = ms.index_;
                }

                /**
                 * @brief 拷贝赋值。
                 * @param[in] ms 源流。
                 * @return 本对象引用。
                 */
                MemoryStream &operator=(const MemoryStream &ms)
                {
                    if (this == &ms)
                        return *this;

                    this->size_ = ms.size_;
                    if (ms.keep_)
                    {
                        auto *newData = new uint8_t[this->size_];
                        std::copy_n(ms.data_, ms.size_, newData);
                        this->data_ = newData;
                    }
                    else
                    {
                        this->data_ = ms.data_;
                    }
                    this->keep_ = ms.keep_;
                    this->index_ = ms.index_;
                    return *this;
                }

                /**
                 * @brief 移动赋值。
                 * @param[in] ms 源流。
                 * @return 本对象引用。
                 */
                MemoryStream &operator=(MemoryStream &&ms) noexcept
                {
                    if (this == &ms)
                        return *this;

                    this->size_ = ms.size_;
                    this->data_ = ms.data_;
                    ms.data_ = nullptr;
                    this->keep_ = ms.keep_;
                    this->index_ = ms.index_;
                    return *this;
                }

                /** @brief @c keep_ 为真时释放内部拷贝缓冲。 */
                ~MemoryStream()
                {
                    if (keep_)
                        delete[] data_;
                }

                /**
                 * @brief 数据总长度。
                 * @return 字节数。
                 */
                [[nodiscard]] uint64_t Size() const
                {
                    return size_;
                }

                /**
                 * @brief 从当前读指针复制字节（类 FFmpeg @c read_packet 语义）。
                 * @param[out] buf 输出缓冲。
                 * @param[in] bufSize 请求字节数；负值原样返回。
                 * @return 实际复制字节数；文件尾返回 @c AVERROR_EOF 。
                 */
                int Read(unsigned char *buf, const int bufSize)
                {
                    if (bufSize < 0)
                        return bufSize;
                    if (index_ >= size_)
                        return AVERROR_EOF;

                    if (index_ + bufSize >= size_)
                    {
                        const auto n = size_ - index_;
                        std::copy_n(data_ + index_, n, buf);
                        index_ += n;
                        return static_cast<int>(n);
                    }

                    std::copy_n(data_ + index_, bufSize, buf);
                    index_ += bufSize;
                    return bufSize;
                }

                /**
                 * @brief 设置读位置（支持 @c SEEK_SET / @c SEEK_CUR / @c SEEK_END ）。
                 * @param[in] offset 偏移量。
                 * @param[in] whence 定位方式。
                 * @return 成功时为 @c 0 ，非法参数时为 @c -1 。
                 */
                int64_t Seek(const int64_t offset, const int whence)
                {
                    if (whence == SEEK_SET)
                    {
                        if (offset < 0)
                            return -1;
                        index_ = offset;
                    }
                    else if (whence == SEEK_CUR)
                    {
                        index_ += offset;
                    }
                    else if (whence == SEEK_END)
                    {
                        if (offset > 0)
                            return -1;
                        index_ = size_ + offset;
                    }
                    else
                    {
                        CuVid__ThrowEx("Seek fail");
                    }
                    return 0;
                }

            private:
                const uint8_t *data_;
                uint64_t size_;
                bool keep_;
                uint64_t index_ = 0;
            };

            /**
             * @brief 将 @c MemoryStream 包装为 @c AVIOContext ，供 @c avformat 从内存探测/读取。
             */
            class MemoryStreamIoContext
            {
                static constexpr auto bufferSize_ = 4096;

            public:
                MemoryStreamIoContext(MemoryStreamIoContext const &) = delete;
                MemoryStreamIoContext &operator=(MemoryStreamIoContext const &) = delete;
                MemoryStreamIoContext(MemoryStreamIoContext &&) = delete;
                MemoryStreamIoContext &operator=(MemoryStreamIoContext &&) = delete;

                /**
                 * @brief 为 @p inputStream 分配 IO 缓冲并创建 @c AVIOContext 。
                 * @param[in] inputStream 内存源流（被移动持有）。
                 */
                MemoryStreamIoContext(MemoryStream inputStream) : inputStream_(std::move(inputStream)),
                                                                  buffer_(static_cast<unsigned char *>(AvMalloc(bufferSize_))),
                                                                  ctx_(AvioAllocContext(buffer_, bufferSize_, 0, this,
                                                                                       &MemoryStreamIoContext::Read, nullptr, &MemoryStreamIoContext::Seek)) {}

                /** @brief 释放 @c AVIOContext（不释放外层已交给 @c AVFormatContext 的 @c pb 时需先 @c ResetInnerContext ）。 */
                ~MemoryStreamIoContext()
                {
                    av_free(ctx_);
                }

                /** @brief 放弃对 @c ctx_ / @c buffer_ 的所有权（格式上下文已接管 @c pb 时调用）。 */
                void ResetInnerContext()
                {
                    ctx_ = nullptr;
                    buffer_ = nullptr;
                }

                /**
                 * @brief FFmpeg @c read_packet 回调。
                 * @param[in] opaque 指向本对象的指针。
                 * @param[out] buf 输出缓冲。
                 * @param[in] bufSize 请求长度。
                 * @return 读取字节数或 @c AVERROR_EOF 。
                 */
                static int Read(void *opaque, unsigned char *buf, const int bufSize)
                {
                    auto h = static_cast<MemoryStreamIoContext *>(opaque);
                    return h->inputStream_.Read(buf, bufSize);
                }

                /**
                 * @brief FFmpeg @c seek 回调；@p whence 为 @c 0x10000 时返回总大小。
                 * @param[in] opaque 指向本对象的指针。
                 * @param[in] offset 偏移。
                 * @param[in] whence 定位方式或 @c 0x10000（查大小）。
                 * @return 定位结果或流大小。
                 */
                static int64_t Seek(void *opaque, const int64_t offset, const int whence)
                {
                    auto h = static_cast<MemoryStreamIoContext *>(opaque);

                    if (0x10000 == whence)
                        return h->inputStream_.Size();

                    return h->inputStream_.Seek(offset, whence);
                }

                /**
                 * @brief 底层 @c AVIOContext 指针。
                 * @return 可读写的 IO 上下文；未重置前有效。
                 */
                [[nodiscard]] AVIOContext *GetAvio() const
                {
                    return ctx_;
                }

            private:
                MemoryStream inputStream_;
                unsigned char *buffer_ = nullptr;
                AVIOContext *ctx_ = nullptr;
            };
    }

    /** @brief UTF-8 字符串类型（与 @c std::filesystem::path::u8string() 元素类型一致）。 */
    using U8String = decltype(std::filesystem::path{}.u8string());
    /** @brief UTF-8 字符串只读视图。 */
    using U8StringView = std::basic_string_view<U8String::value_type>;
    /** @brief 编解码器标识：@c AVCodecID 或按名称查找的 UTF-8 编码器名。 */
    using CodecParamType = std::variant<AVCodecID, U8String>;

    namespace AV
    {
        /**
         * @brief 从 FFmpeg 字典读取 UTF-8 字符串值。
         * @param[in] dict 源字典。
         * @param[in] key 键名。
         * @return 存在且非空时返回 UTF-8 值，否则 @c std::nullopt 。
         */
        inline std::optional<U8String> DictGetU8(AVDictionary *dict, const char *key)
        {
            if (!dict || !key)
                return std::nullopt;
            if (const auto *entry = AvDictGet(dict, key, nullptr, 0); entry && entry->value && entry->value[0])
            {
                using Ch = U8String::value_type;
                return U8String(reinterpret_cast<const Ch *>(entry->value));
            }
            return std::nullopt;
        }

        /**
         * @brief 按候选键顺序返回第一个非空 UTF-8 值。
         * @param[in] dict 源字典。
         * @param[in] keys 候选键列表。
         * @return 首个命中的 UTF-8 值，或 @c std::nullopt 。
         */
        inline std::optional<U8String> DictGetFirstU8(AVDictionary *dict, std::initializer_list<const char *> keys)
        {
            for (const auto *key : keys)
            {
                if (auto v = DictGetU8(dict, key))
                    return v;
            }
            return std::nullopt;
        }
    }

    namespace Detail
    {
        template <typename T>
        struct CuImgTypeToFFmpegType;

        template <>
        struct CuImgTypeToFFmpegType<CuImg::CuGray>
        {
            constexpr AVPixelFormat operator()() { return AV_PIX_FMT_GRAY8; }
        };

        template <>
        struct CuImgTypeToFFmpegType<CuImg::CuGray16>
        {
            constexpr AVPixelFormat operator()() { return AV_PIX_FMT_GRAY16; }
        };

        template <>
        struct CuImgTypeToFFmpegType<CuImg::CuRGB>
        {
            constexpr AVPixelFormat operator()() { return AV_PIX_FMT_RGB24; }
        };

        template <>
        struct CuImgTypeToFFmpegType<CuImg::CuRGB16>
        {
            constexpr AVPixelFormat operator()() { return AV_PIX_FMT_RGB48; }
        };

        template <>
        struct CuImgTypeToFFmpegType<CuImg::CuRGB32f>
        {
            constexpr AVPixelFormat operator()() { return AV_PIX_FMT_RGBF32; }
        };

        template <>
        struct CuImgTypeToFFmpegType<CuImg::CuRGBA>
        {
            constexpr AVPixelFormat operator()() { return AV_PIX_FMT_RGBA; }
        };

        template <>
        struct CuImgTypeToFFmpegType<CuImg::CuRGBA16>
        {
            constexpr AVPixelFormat operator()() { return AV_PIX_FMT_RGBA64; }
        };

        template <>
        struct CuImgTypeToFFmpegType<CuImg::CuBGR>
        {
            constexpr AVPixelFormat operator()() { return AV_PIX_FMT_BGR24; }
        };

        /** @brief 封装 FFmpeg API `*GetCodec`；失败时抛出 @c CuVid::Exception 。 */
        inline const AVCodec *GetCodec(const CodecParamType &param)
        {
            return std::visit(CuUtil::Variant::Visitor{[](const AVCodecID id)
                                         { return AV::AvcodecFindEncoder(id); },
                                         [](const U8String &name)
                                         {
                                             return AV::AvcodecFindEncoderByName(reinterpret_cast<const char *>(name.c_str()));
                                         }},
                              param);
        }

        /** @brief 封装 FFmpeg API `*GetCString`；失败时抛出 @c CuVid::Exception 。 */
        inline const char *GetCString(const U8String &str)
        {
            return reinterpret_cast<const char *>(str.c_str());
        }
    }

    /**
     * @brief FFmpeg @c AVDictionary 的 RAII 包装，用于打开/读写时的选项与元数据。
     */
    struct FlagDictionary
    {
        /** @brief 底层字典指针；由本对象管理生命周期。 */
        AVDictionary *Dict = nullptr;

        /** @brief 构造空字典。 */
        FlagDictionary() = default;

        /** @brief 释放 @c Dict 。 */
        ~FlagDictionary()
        {
            av_dict_free(&Dict);
        }

        /**
         * @brief 深拷贝 @p dict 。
         * @param[in] dict 源对象。
         */
        FlagDictionary(const FlagDictionary &dict)
        {
            CopyFrom(dict);
        }

        /**
         * @brief 移动接管 @p dict 的字典所有权。
         * @param[in] dict 源对象（移后为空）。
         */
        FlagDictionary(FlagDictionary &&dict) noexcept
        {
            MoveFrom(std::move(dict));
        }

        /**
         * @brief 深拷贝赋值。
         * @param[in] dict 源对象。
         * @return 本对象引用。
         */
        FlagDictionary &operator=(const FlagDictionary &dict)
        {
            CopyFrom(dict);
            return *this;
        }

        /**
         * @brief 移动赋值。
         * @param[in] dict 源对象。
         * @return 本对象引用。
         */
        FlagDictionary &operator=(FlagDictionary &&dict) noexcept
        {
            MoveFrom(std::move(dict));
            return *this;
        }

        /**
         * @brief 从 FFmpeg 字典深拷贝键值。
         * @param[in] dict 源字典；可为 @c nullptr （等价于清空）。
         */
        void CopyFrom(const AVDictionary *dict)
        {
            Clear();
            av_dict_copy(&Dict, dict, 0);
        }

        /**
         * @brief 从另一 @c FlagDictionary 深拷贝。
         * @param[in] dict 源对象。
         */
        void CopyFrom(const FlagDictionary &dict)
        {
            CopyFrom(dict.Dict);
        }

        /**
         * @brief 接管 @p dict 指向的字典（调用后 *@p dict 置 @c nullptr ）。
         * @param[inout] dict 待移交的字典指针的地址。
         */
        void MoveFrom(AVDictionary **dict)
        {
            Clear();
            Dict = *dict;
            dict = nullptr;
        }

        /**
         * @brief 移动接管另一对象的字典。
         * @param[in] dict 源对象（移后 @c Dict 为空）。
         */
        void MoveFrom(FlagDictionary &&dict)
        {
            MoveFrom(&dict.Dict);
        }

        /** @return 当前字典的深拷贝副本。 */
        FlagDictionary Clone()
        {
            return FlagDictionary(*this);
        }

        /** @return 供 FFmpeg C API 使用的 @c AVDictionary** （通常为 @c &Dict ）。 */
        AVDictionary **AddressOf()
        {
            return &Dict;
        }

        /** @brief 释放并清空字典。 */
        void Clear()
        {
            if (Dict)
            {
                av_dict_free(&Dict);
                Dict = nullptr;
            }
        }

        /**
         * @brief 设置字符串键值。
         * @param[in] key 键（UTF-8）。
         * @param[in] value 值（UTF-8）。
         * @return 本对象引用（链式调用）。
         */
        FlagDictionary &Set(const U8StringView &key, const U8StringView &value)
        {
            AV::AvDictSet(&Dict, (const char *)key.data(), (const char *)value.data(), 0);
            return *this;
        }

        /**
         * @brief 设置整型键值。
         * @param[in] key 键（UTF-8）。
         * @param[in] value 整数值。
         * @return 本对象引用（链式调用）。
         */
        FlagDictionary &Set(const U8StringView &key, const int64_t value)
        {
            av_dict_set_int(&Dict, (const char *)key.data(), value, 0);
            return *this;
        }

        /**
         * @brief 按键读取字符串值。
         * @param[in] key 键名。
         * @return 存在且非空时返回 UTF-8 值，否则 @c std::nullopt 。
         */
        [[nodiscard]] std::optional<U8String> Get(const char *key) const
        {
            return AV::DictGetU8(Dict, key);
        }

        /**
         * @brief 按候选键列表顺序读取第一个命中的值。
         * @param[in] keys 候选键列表。
         * @return 首个非空 UTF-8 值，或 @c std::nullopt 。
         */
        [[nodiscard]] std::optional<U8String> GetFirst(std::initializer_list<const char *> keys) const
        {
            return AV::DictGetFirstU8(Dict, keys);
        }
    };

    /**
     * @brief 媒体流类型位标志；@c Read / @c RecvFrame 的返回值及 @c DecodeType / @c OutputStream 配置使用。
     */
    enum StreamType : int
    {
        StreamTypeNone = 0,           ///< 无匹配流或解码结束。
        StreamTypeVideo = (1 << 0),   ///< 视频流。
        StreamTypeAudio = (1 << 1),   ///< 音频流。
        StreamTypeSubtitle = (1 << 2),///< 字幕流（当前解码器未处理）。
        StreamTypeData = (1 << 3),    ///< 数据流（当前解码器未处理）。
    };

    /**
     * @brief 单平面像素视图；仅依赖 @c CuColor 像素类型 @c T ，不依赖 @c CuImg::Image 。
     * @tparam T 像素类型（如 @c CuImg::CuRGBA ）。
     */
    template <typename T>
    struct FrameView
    {
        /** @brief 像素类型别名（与模板参数 @c T 相同）。 */
        using Type = T;

        void *Data = nullptr; ///< [inout] 解码时由库填入；编码时由调用方提供像素首地址。
        size_t Size = 0;      ///< [inout] 像素缓冲总字节数（通常 @c Linesize * Height ）。
        size_t Linesize = 0;  ///< [inout] 一行字节跨度。
        size_t Width = 0;     ///< [inout] 图像宽度（像素）。
        size_t Height = 0;    ///< [inout] 图像高度（像素）。
    };

    /**
     * @brief 媒体文件或内存缓冲的解复用与解码；视频输出为 @c FrameView&lt;T&gt; ，音频为 PCM 字节向量。
     * @tparam Tc 目标视频像素类型，默认 @c CuImg::CuRGBA 。
     *
     * @par Usage
     * @code
     * CuVid::DecoderRGBA dec;
     * dec.Config.Input = std::filesystem::path(u8"clip.mp4");
     * dec.Config.DecodeType = CuVid::StreamTypeVideo;
     * dec.Config.VideoHandler = [](CuVid::DecoderRGBA::VideoFrameType& frame) {
     *     // 使用 frame.Data / Width / Height / Linesize
     * };
     * dec.LoadFile();
     * dec.FindStream();
     * while (!dec.Eof()) {
     *     if (dec.Read() == CuVid::StreamTypeVideo) { }
     * }
     * @endcode
     */
    template <typename Tc = CuImg::CuRGBA>
    class Decoder
    {
    private:
        using T = Tc;

    public:
        /** @brief 解码得到的视频帧视图类型。 */
        using VideoFrameType = FrameView<T>;
        /** @brief 解码得到的音频 PCM 原始字节。 */
        using AudioFrameType = std::vector<uint8_t>;

    private:
        struct Context
        {
            AVFormatContext *fmtCtx = nullptr;
            AVPacket *pkt = nullptr;

            AVCodecContext *videoCtx = nullptr;
            AVCodecContext *audioCtx = nullptr;
            AVCodecContext *currentCodecCtx = nullptr;

            AVFrame *frame = nullptr;
            AVFrame *frameBuf = nullptr;

            SwsContext *swsCtx = nullptr;

            bool fileEof_ = false;
            bool eof_ = false;
            bool packetPending_ = false; // pkt read but not yet accepted by avcodec_send_packet

            AV::MemoryStream *ms;
            AV::MemoryStreamIoContext *privCtx;
        } ctx_{};

    public:
        /**
         * @brief 解码器打开与流选择配置；在 @c LoadFile / @c FindStream 前由调用方填写，部分字段在 @c FindStream 后由库回写。
         */
        struct DecoderConfig
        {
            bool UseMultiThread = true; ///< [in] 视频解码是否启用 FFmpeg 帧/片线程。

            int DecodeType = StreamTypeVideo; ///< [in] 要打开的流类型位组合（ @c StreamTypeVideo | @c StreamTypeAudio 等）。

            using FilePath = std::filesystem::path;       ///< 磁盘文件路径输入。
            using MemoryFile = std::span<const uint8_t>;  ///< 内存只读字节缓冲输入。
            std::variant<FilePath, MemoryFile> Input{}; ///< [in] 文件路径或只读内存媒体数据。

            std::optional<U8String> FormatName{}; ///< [in] 强制输入封装短名（如 @c "mov" ）；缺省则自动探测。
            FlagDictionary Options{};               ///< [in] 传给 @c avformat_open_input / @c avcodec_open2 的选项。
            std::optional<std::variant<AVCodecID, U8String>> CodecIdOrName{}; ///< [in] 覆盖自动选择的解码器。

            std::optional<int> VideoHeight{}; ///< [in] 可选输出高度；缺省使用码流尺寸。
            std::optional<int> VideoWidth{};  ///< [in] 可选输出宽度；缺省使用码流尺寸。

            int VideoIndex = -1; ///< [inout] 视频流索引；@c -1 表示 @c FindStream 时自动选取，之后为实际索引。
            int AudioIndex = -1; ///< [inout] 音频流索引；@c -1 表示自动选取，之后为实际索引。

            std::function<void(VideoFrameType &)> VideoHandler = nullptr; ///< [in] 每帧视频解码并转换到 @c T 后调用。
            std::function<void(AudioFrameType)> AudioHandler = nullptr;   ///< [in] 每帧音频 PCM 就绪后调用。
        } Config{}; ///< 解码器配置与回调；@c Reset 时恢复默认。

        /** @brief 构造未打开媒体的解码器。 */
        Decoder()
        {
        }

        /** @brief 析构并 @c Reset 。 */
        ~Decoder()
        {
            Reset();
        }

        Decoder(const Decoder &) = delete;
        /**
         * @brief 移动构造；源对象置为空状态。
         * @param[in] dec 源解码器。
         */
        Decoder(Decoder &&dec) noexcept
        {
            ctx_ = std::move(dec.ctx_);
            Config = std::move(dec.Config);
            dec.ctx_ = {};
            dec.Config = {};
        }

        Decoder &operator=(const Decoder &) = delete;
        /**
         * @brief 移动赋值。
         * @param[in] dec 源解码器。
         * @return 本对象引用。
         */
        Decoder &operator=(Decoder &&dec) noexcept
        {
            Reset();
            ctx_ = std::move(dec.ctx_);
            Config = std::move(dec.Config);
            dec.ctx_ = {};
            dec.Config = {};
            return *this;
        }

        /** @return [out] 已打开的 @c AVFormatContext ，未 @c LoadFile 时为 @c nullptr 。 */
        AVFormatContext *GetFormatContext() const { return ctx_.fmtCtx; }
        /** @return [out] 视频 @c AVCodecContext ；未打开视频流时为 @c nullptr 。 */
        AVCodecContext *GetVideoCodecContext() const { return ctx_.videoCtx; }
        /** @return [out] 当前解码用的 @c AVFrame ；高级用途。 */
        AVFrame *GetCurrentFrame() const { return ctx_.frame; }
        /** @return [out] 当前读取的 @c AVPacket ；高级用途。 */
        AVPacket *GetCurrentPacket() const { return ctx_.pkt; }

        /**
         * @brief 按 @c Config.Input 打开输入并探测流信息（ @c avformat_find_stream_info ）。
         * @pre @c Config.Input 已设置。
         */
        void LoadFile()
        {
            using namespace Detail;
            
            std::optional<std::u8string> url{};

            std::visit(CuUtil::Variant::Visitor{[&](const typename DecoderConfig::FilePath &path)
                                  {
                                      url = path.u8string();
                                  },
                                  [&](typename DecoderConfig::MemoryFile &file)
                                  {
                                      ctx_.ms = new AV::MemoryStream(file.data(), file.size_bytes(), false);
                                      ctx_.privCtx = new AV::MemoryStreamIoContext(*ctx_.ms);
                                      ctx_.fmtCtx = avformat_alloc_context();
                                      if (!ctx_.fmtCtx)
                                          CuVid__ThrowEx("avformat_alloc_context failed");
                                      ctx_.fmtCtx->pb = ctx_.privCtx->GetAvio();
                                  }},
                       Config.Input);

            AV::AvformatOpenInput(
                &ctx_.fmtCtx,
                url ? reinterpret_cast<const char *>(url->c_str()) : nullptr,
                Config.FormatName ? AV::AvFindInputFormat(GetCString(*Config.FormatName)) : nullptr,
                Config.Options.Clone().AddressOf());
            AV::AvformatFindStreamInfo(ctx_.fmtCtx, nullptr);
        }

        /**
         * @brief 按 @c Config.DecodeType 打开音视频解码器并分配包/帧缓冲；回写 @c VideoIndex / @c AudioIndex 。
         * @pre 已 @c LoadFile 。
         */
        void FindStream()
        {
            using namespace Detail;

            if (Config.DecodeType & StreamTypeVideo)
            {
                Config.VideoIndex = openCodecContext(&ctx_.videoCtx, ctx_.fmtCtx, AVMEDIA_TYPE_VIDEO, Config.VideoIndex);
            }

            if (Config.DecodeType & StreamTypeAudio)
            {
                Config.AudioIndex = openCodecContext(&ctx_.audioCtx, ctx_.fmtCtx, AVMEDIA_TYPE_AUDIO, Config.AudioIndex);
            }

            ctx_.pkt = AV::AvPacketAlloc();
            ctx_.frame = AV::AvFrameAlloc();
            ctx_.frameBuf = AV::AvFrameAlloc();
        }

        /**
         * @brief 尝试向当前解码器送入一个包（或 EOF 冲刷）；非阻塞语义。
         * @return @c true 表示已送入或当前无需送入；@c false 表示包不属于目标流已跳过。
         */
        bool TrySendFrame()
        {
            using namespace Detail;

            if (!ctx_.packetPending_)
            {
                int ret = av_read_frame(ctx_.fmtCtx, ctx_.pkt);
                if (ret == AVERROR_EOF)
                {
                    ctx_.fileEof_ = true;
                }
                else if (ret < 0)
                {
                    CuVid__ThrowEx("[av_read_frame] {}", AV::AvStrError(ret));
                }

                ctx_.currentCodecCtx = nullptr;
                if (ctx_.pkt->stream_index == Config.VideoIndex)
                    ctx_.currentCodecCtx = ctx_.videoCtx;
                else if (ctx_.pkt->stream_index == Config.AudioIndex)
                    ctx_.currentCodecCtx = ctx_.audioCtx;

                if (!ctx_.currentCodecCtx && !ctx_.fileEof_)
                {
                    av_packet_unref(ctx_.pkt);
                    return false;
                }
                ctx_.packetPending_ = true;
            }

            if (!ctx_.currentCodecCtx)
            {
                ctx_.packetPending_ = false;
                return false;
            }

            const int ret = avcodec_send_packet(ctx_.currentCodecCtx, ctx_.fileEof_ ? nullptr : ctx_.pkt);
            if (ret == AVERROR(EAGAIN))
                return true;
            if (ret < 0)
                CuVid__ThrowEx("[avcodec_send_packet] {}", AV::AvStrError(ret));

            if (!ctx_.fileEof_)
                av_packet_unref(ctx_.pkt);
            ctx_.packetPending_ = false;
            return true;
        }

        /** @brief 循环 @c TrySendFrame 直至送入成功或到达文件 EOF。 */
        void SendFrame()
        {
            while (!TrySendFrame() && !ctx_.fileEof_)
            {
            }
        }

        /**
         * @brief 从当前解码器接收一帧并触发 @c VideoHandler / @c AudioHandler 。
         * @return 本帧媒体类型；无帧可收时返回 @c StreamTypeNone 。
         */
        StreamType RecvFrame()
        {
            using namespace Detail;

            StreamType result = StreamTypeNone;

            if (ctx_.currentCodecCtx)
            {
                auto ret = avcodec_receive_frame(ctx_.currentCodecCtx, ctx_.frame);
                if (ret < 0)
                {
                    if (ret == AVERROR_EOF)
                    {
                        ctx_.eof_ = true;
                        av_packet_unref(ctx_.pkt);
                        return StreamTypeNone;
                    }
                    if (ret == AVERROR(EAGAIN))
                    {
                        // Keep pkt if send has not accepted it yet (packetPending).
                        if (!ctx_.packetPending_)
                            av_packet_unref(ctx_.pkt);
                        return StreamTypeNone;
                    }

                    CuVid__ThrowEx("[avcodec_receive_frame] Error during decoding: {}", AV::AvStrError(ret));
                }

                if (ctx_.currentCodecCtx->codec->type == AVMEDIA_TYPE_VIDEO)
                {
                    constexpr auto DstPixFmt = Detail::CuImgTypeToFFmpegType<T>{}();

                    const auto w = Config.VideoWidth ? *Config.VideoWidth : ctx_.currentCodecCtx->width;
                    const auto h = Config.VideoHeight ? *Config.VideoHeight : ctx_.currentCodecCtx->height;
                  
                    ctx_.frameBuf->format = DstPixFmt;
                    ctx_.frameBuf->width = w;
                    ctx_.frameBuf->height = h;
                    ctx_.swsCtx = AV::SwsGetCachedContext(
                        ctx_.swsCtx, w, h, ctx_.currentCodecCtx->pix_fmt,
                        w, h, DstPixFmt, 0, nullptr, nullptr, nullptr);
                    const auto ret = sws_scale_frame(ctx_.swsCtx, ctx_.frameBuf, ctx_.frame);
                    if (ret < 0)
                        CuVid__ThrowEx("[sws_scale_frame] {}", AV::AvStrError(ret));

                    VideoFrameType buf{};
                    buf.Data = ctx_.frameBuf->data[0];
                    buf.Width = static_cast<size_t>(ctx_.frameBuf->width);
                    buf.Height = static_cast<size_t>(ctx_.frameBuf->height);
                    buf.Linesize = static_cast<size_t>(ctx_.frameBuf->linesize[0]);
                    buf.Size = buf.Linesize * buf.Height;

                    result = StreamTypeVideo;
                    if (Config.VideoHandler)
                        Config.VideoHandler(buf);
                }
                else if (ctx_.currentCodecCtx->codec->type == AVMEDIA_TYPE_AUDIO)
                {
                    result = StreamTypeAudio;
                    if (Config.AudioHandler)
                    {
                        AudioFrameType samples;
                        const auto linesize = ctx_.frame->linesize[0] > 0
                                                  ? static_cast<std::size_t>(ctx_.frame->linesize[0])
                                                  : static_cast<std::size_t>(ctx_.frame->nb_samples) *
                                                        static_cast<std::size_t>(av_get_bytes_per_sample(static_cast<AVSampleFormat>(ctx_.frame->format))) *
                                                        static_cast<std::size_t>(ctx_.frame->ch_layout.nb_channels);
                        if (ctx_.frame->data[0] && linesize > 0)
                            samples.assign(ctx_.frame->data[0], ctx_.frame->data[0] + linesize);
                        Config.AudioHandler(std::move(samples));
                    }
                }

                av_frame_unref(ctx_.frameBuf);
                av_frame_unref(ctx_.frame);
                av_packet_unref(ctx_.pkt);
            }
            else
            {
                if (ctx_.fileEof_)
                    ctx_.eof_ = true;
            }

            return result;
        }

        /** @return 解码循环是否已结束（含文件读完且解码器已冲刷）。 */
        bool Eof()
        {
            return ctx_.eof_;
        }

        /**
         * @brief 驱动读包、送包、收帧直至产出一路帧或 @c Eof 。
         * @return 本次读到的流类型，结束时常为 @c StreamTypeNone 。
         */
        StreamType Read()
        {
            using namespace Detail;

            while (!Eof())
            {
                if (!ctx_.fileEof_)
                    SendFrame();
                if (const auto t = RecvFrame(); t != StreamTypeNone)
                {
                    return t;
                }
            }

            return StreamTypeNone;
        }

        /** @brief 释放 FFmpeg 资源并重置 @c Config 为默认值。 */
        void Reset()
        {
            sws_freeContext(ctx_.swsCtx);

            av_frame_free(&ctx_.frameBuf);
            av_frame_free(&ctx_.frame);
            av_packet_free(&ctx_.pkt);

            avcodec_free_context(&ctx_.videoCtx);
            avcodec_free_context(&ctx_.audioCtx);
            avformat_close_input(&ctx_.fmtCtx);

            if (ctx_.ms)
                delete ctx_.ms;
            if (ctx_.privCtx)
                delete ctx_.privCtx;

            ctx_ = {};
            Config = {};
        }

    private:
        int openCodecContext(AVCodecContext **dec_ctx, AVFormatContext *fmt_ctx, enum AVMediaType type, int idx = -1)
        {
            using namespace AV;

            if (idx < 0)
                idx = AvFindBestStream(fmt_ctx, type, -1, -1, nullptr, 0);

            auto *st = fmt_ctx->streams[idx];
            auto *dec = Config.CodecIdOrName ? Detail::GetCodec(*Config.CodecIdOrName) : avcodec_find_decoder(st->codecpar->codec_id);
            if (!dec)
                CuVid__ThrowEx("[avcodec_find_decoder] Failed to find {} codec", av_get_media_type_string(type));

            *dec_ctx = AvcodecAllocContext3(dec);
            AvcodecParametersToContext(*dec_ctx, st->codecpar);
            if (type == AVMEDIA_TYPE_VIDEO && Config.UseMultiThread)
            {
                auto *ctx = *dec_ctx;
                ctx->thread_count = 0;
                if (dec->capabilities & AV_CODEC_CAP_FRAME_THREADS)
                {
                    ctx->thread_type = FF_THREAD_FRAME;
                }
                else if (dec->capabilities & AV_CODEC_CAP_SLICE_THREADS)
                {
                    ctx->thread_type = FF_THREAD_SLICE;
                }
            }

            AvcodecOpen2(*dec_ctx, dec, Config.Options.Clone().AddressOf());

            return idx;
        }
    };

    /** @brief @c CuGray 像素解码器别名。 */
    using DecoderGray = Decoder<CuImg::CuGray>;
    /** @brief @c CuGray16 像素解码器别名。 */
    using DecoderGray16 = Decoder<CuImg::CuGray16>;
    /** @brief @c CuRGB 像素解码器别名。 */
    using DecoderRGB = Decoder<CuImg::CuRGB>;
    /** @brief @c CuRGB16 像素解码器别名。 */
    using DecoderRGB16 = Decoder<CuImg::CuRGB16>;
    /** @brief @c CuRGB32f 像素解码器别名。 */
    using DecoderRGB32f = Decoder<CuImg::CuRGB32f>;
    /** @brief @c CuRGBA 像素解码器别名。 */
    using DecoderRGBA = Decoder<CuImg::CuRGBA>;
    /** @brief @c CuRGBA16 像素解码器别名。 */
    using DecoderRGBA16 = Decoder<CuImg::CuRGBA16>;
    /** @brief @c CuBGR 像素解码器别名。 */
    using DecoderBGR = Decoder<CuImg::CuBGR>;

    /**
     * @brief 将视频帧与音频 PCM 编码并写入输出文件或流。
     * @tparam Tc 输入视频像素类型，默认 @c CuImg::CuRGBA 。
     */
    template <typename Tc = CuImg::CuRGBA>
    class Encoder
    {
        using T = Tc;
        using VideoFrameType = FrameView<T>;

        struct Stream
        {
            AVStream *st = nullptr;
            AVCodecContext *enc = nullptr;

            AVFrame *frame = nullptr;
            AVFrame *tmp_frame = nullptr;

            AVPacket *tmp_pkt = nullptr;

            // int64_t next_pts = 0;
        };

        struct VideoStream : Stream
        {
            SwsContext *sws_ctx = nullptr;
        };

        struct AudioStream : Stream
        {
            float t = 0;
            float tincr = 0;
            float tincr2 = 0;

            SwrContext *swr_ctx = nullptr;
        };

        struct Context
        {
            VideoStream video_st{};
            AudioStream audio_st{};

            AVFormatContext *Oc = nullptr;
            const AVCodec *audio_codec = nullptr;
            const AVCodec *video_codec = nullptr;
            bool have_video = 0;
            bool have_audio = 0;
            int encode_video = 0;
            int encode_audio = 0;
        } ctx_{};

    public:
        /**
         * @brief 编码器输出路径、封装格式与音视频参数；在 @c Init 前由调用方填写。
         */
        struct EncodeConfig
        {
#define CuVid__ValidateCond(expr) \
    if (!(expr))           \
    CuVid__ThrowEx("assert(" #expr ")")
            /** @brief 视频轨编码尺寸与时间基等。 */
            struct VideoConfig
            {
                int Width = 0;  ///< [in] 帧宽（像素）。
                int Height = 0; ///< [in] 帧高（像素）。
                AVRational TimeBase{0, 0}; ///< [in] 流时间基（如 @c {1, 25} 表示 25 fps）。

                std::optional<std::variant<AVCodecID, U8String>> CodecIdOrName{}; ///< [in] 覆盖封装默认视频编码器。
                std::optional<AVPixelFormat> PixelFormat{}; ///< [in] 编码器像素格式；缺省取编码器首个支持的格式。

                std::optional<std::function<void(AVFrame *)>> SetParametersHandler = nullptr; ///< [in] 打开编码器后对 @c AVFrame 的额外设置（可选）。

                /** @brief 校验 @c Width / @c Height / @c TimeBase ；@c Init 前在启用视频轨时调用。 */
                void Validate() const
                {
                    CuVid__ValidateCond(Width > 0);
                    CuVid__ValidateCond(Height > 0);
                    CuVid__ValidateCond(TimeBase.num && TimeBase.den);
                }
            } Video; ///< [in] 视频轨参数（启用 @c StreamTypeVideo 时必填）。

            /** @brief 音频轨编码器选择。 */
            struct AudioConfig
            {
                AVCodecID CodecId = AV_CODEC_ID_NONE; ///< [in] 音频编码器 ID。

                /** @brief 校验 @c CodecId ；@c Init 前在启用音频轨时调用。 */
                void Validate() const
                {
                    CuVid__ValidateCond(CodecId != AV_CODEC_ID_NONE);
                }
            } Audio; ///< [in] 音频轨参数（启用 @c StreamTypeAudio 时必填）。

            std::optional<U8String> FormatName{}; ///< [in] 输出封装短名；缺省由扩展名推断。
            U8String OutputPath;                  ///< [in] 输出文件路径（UTF-8）。
            FlagDictionary Opt{};                 ///< [in]  muxer/codec 选项。

            int OutputStream = StreamTypeVideo; ///< [in] 要创建的输出流类型位组合。

            /** @return [out] @c OutputPath 的 UTF-8 C 字符串，供 FFmpeg API 使用。 */
            [[nodiscard]] const char *GetOutputPath() const
            {
                return reinterpret_cast<const char *>(OutputPath.c_str());
            }

            /** @return [out] 封装名 C 字符串；未设置时为 @c nullptr 。 */
            [[nodiscard]] const char *GetFormatName() const
            {
                return reinterpret_cast<const char *>(FormatName.has_value() ? FormatName->c_str() : NULL);
            }
#undef CuVid__ValidateCond
        } Config{}; ///< 编码器输出与轨道参数；@c Finish 后若再次编码需重新填写并 @c Init 。

        /** @brief 构造未初始化的编码器。 */
        Encoder() = default;

        /** @return [out] 输出 @c AVFormatContext ；未 @c Init 时可能为 @c nullptr 。 */
        AVFormatContext *GetAVFormatContext() { return ctx_.Oc; }

        /**
         * @brief 创建输出上下文、打开音视频编码器并写封装头。
         * @pre @c Config 中对应轨道的字段已按 @c OutputStream 填好。
         */
        void Init()
        {
            using namespace Detail;

            const bool hasVideo = Config.OutputStream & StreamTypeVideo;
            const bool hasAudio = Config.OutputStream & StreamTypeAudio;

            if (hasVideo)
                Config.Video.Validate();
            if (hasAudio)
                Config.Audio.Validate();

            AV::AvformatAllocOutputContext2(&ctx_.Oc, nullptr, Config.GetFormatName(), Config.GetOutputPath());

            const auto *fmt = ctx_.Oc;

            if (hasVideo)
            {
                addStream(&ctx_.video_st, ctx_.Oc, &ctx_.video_codec, AVMEDIA_TYPE_VIDEO);
            }

            if (hasAudio)
            {
                addStream(&ctx_.audio_st, ctx_.Oc, &ctx_.audio_codec, AVMEDIA_TYPE_AUDIO);
            }

            if (hasVideo)
            {
                openVideo(ctx_.Oc, ctx_.video_codec, &ctx_.video_st, Config.Opt.Dict);
            }

            if (hasAudio)
            {
                openAudio(ctx_.Oc, ctx_.audio_codec, &ctx_.audio_st, Config.Opt.Dict);
            }

            if (!(fmt->flags & AVFMT_NOFILE))
            {
                AV::AvioOpen2(&ctx_.Oc->pb, Config.GetOutputPath(), AVIO_FLAG_READ_WRITE, nullptr, Config.Opt.Clone().AddressOf());
            }

            AV::AvformatWriteHeader(ctx_.Oc, Config.Opt.Clone().AddressOf());
        }

        /**
         * @brief 编码并写入一帧视频。
         * @param[in] frame 与 @c Config.Video 宽高一致的 @c FrameView 。
         * @param[in] pts 以 @c Config.Video.TimeBase 为单位的显示时间戳。
         */
        void Write(const VideoFrameType &frame, const int64_t pts)
        {
            writeVideoFrame(ctx_.Oc, &ctx_.video_st, frame, pts);
        }

        /**
         * @brief 编码并写入一段交错 S16 PCM 音频。
         * @param[in] pcmS16 交错 16 位 PCM 数据。
         * @param[in] bytes 字节长度，须为 @c 2 * channels * samples 的整数倍。
         * @param[in] pts 以音频流 time_base 为单位的 PTS。
         */
        void WriteAudio(const std::uint8_t *pcmS16, const std::size_t bytes, const int64_t pts)
        {
            writeAudioFrame(ctx_.Oc, &ctx_.audio_st, pcmS16, bytes, pts);
        }

        /**
         * @brief 写封装尾、关闭编码器与输出 IO 并释放 @c AVFormatContext 。
         * @post 本对象不可再 @c Write ；需重新 @c Init 才能再次编码。
         */
        void Finish()
        {
            using namespace Detail;
            AV::AvWriteTrailer(ctx_.Oc);

            /* Close each codec. */
            if (Config.OutputStream & StreamTypeVideo)
                closeStream(ctx_.Oc, &ctx_.video_st);
            if (Config.OutputStream & StreamTypeAudio)
                closeStream(ctx_.Oc, &ctx_.audio_st);

            if (!(ctx_.Oc->oformat->flags & AVFMT_NOFILE))
                /* Close the output file. */
                avio_closep(&ctx_.Oc->pb);

            /* free the stream */
            avformat_free_context(ctx_.Oc);
        }

    private:
        const AVCodec *getVideoCodec() const
        {
            using namespace Detail;

            if (Config.Video.CodecIdOrName)
            {
                return std::visit(CuUtil::Variant::Visitor{[](const AVCodecID id)
                                             { return AV::AvcodecFindEncoder(id); },
                                             [](const U8String &name)
                                             {
                                                 return AV::AvcodecFindEncoderByName(reinterpret_cast<const char *>(name.c_str()));
                                             }},
                                  *Config.Video.CodecIdOrName);
            }

            return AV::AvcodecFindEncoder(ctx_.Oc->oformat->video_codec);
        }

        const AVCodec *getAudioCodec() const
        {
            using namespace Detail;
            if (Config.Audio.CodecId != AV_CODEC_ID_NONE)
                return AV::AvcodecFindEncoder(Config.Audio.CodecId);
            return AV::AvcodecFindEncoder(ctx_.Oc->oformat->audio_codec);
        }

        void addStream(Stream *ost, AVFormatContext *oc, const AVCodec **codec, const AVMediaType type)
        {
            using namespace Detail;

            *codec = (type == AVMEDIA_TYPE_AUDIO) ? getAudioCodec() : getVideoCodec();
            if (!*codec)
                CuVid__ThrowEx("encoder codec not found");
            ost->tmp_pkt = AV::AvPacketAlloc();
            ost->st = AV::AvformatNewStream(oc, nullptr);
            ost->st->id = oc->nb_streams - 1;

            auto *c = AV::AvcodecAllocContext3(*codec);
            ost->enc = c;

            switch ((*codec)->type)
            {
            case AVMEDIA_TYPE_AUDIO:
                c->sample_fmt = (*codec)->sample_fmts ? (*codec)->sample_fmts[0] : AV_SAMPLE_FMT_FLTP;
                c->bit_rate = 64000;
                c->sample_rate = 44100;
                if ((*codec)->supported_samplerates)
                {
                    c->sample_rate = (*codec)->supported_samplerates[0];
                    for (auto i = 0; (*codec)->supported_samplerates[i]; i++)
                    {
                        if ((*codec)->supported_samplerates[i] == 44100)
                            c->sample_rate = 44100;
                    }
                }
                {
                    constexpr AVChannelLayout chLayout AV_CHANNEL_LAYOUT_STEREO;
                    AV::AvChannelLayoutCopy(&c->ch_layout, &chLayout);
                }
                ost->st->time_base = AVRational{1, c->sample_rate};
                break;

            case AVMEDIA_TYPE_VIDEO:
                c->codec_id = (*codec)->id;
                c->width = Config.Video.Width;
                c->height = Config.Video.Height;
                /* timebase: This is the fundamental unit of time (in seconds) in terms
                 * of which frame timestamps are represented. For fixed-fps content,
                 * timebase should be 1/framerate and timestamp increments should be
                 * identical to 1. */
                ost->st->time_base = Config.Video.TimeBase;
                c->time_base = ost->st->time_base;
                c->pix_fmt = Config.Video.PixelFormat.value_or(*(*codec)->pix_fmts);
                ;
                break;

            default:
                break;
            }

            /* Some formats want stream headers to be separate. */
            if (oc->oformat->flags & AVFMT_GLOBALHEADER)
                c->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
        }

        static AVFrame *allocFrame(enum AVPixelFormat pix_fmt, int width, int height)
        {
            using namespace Detail;

            auto *frame = AV::AvFrameAlloc();

            frame->format = pix_fmt;
            frame->width = width;
            frame->height = height;

            AV::AvFrameGetBuffer(frame, 0);

            return frame;
        }

        static void openVideo(AVFormatContext *oc, const AVCodec *codec, Stream *ost, AVDictionary *optArg)
        {
            using namespace Detail;

            auto *c = ost->enc;

            FlagDictionary opt{};
            opt.CopyFrom(optArg);

            AV::AvcodecOpen2(c, codec, opt.AddressOf());

            ost->frame = allocFrame(c->pix_fmt, c->width, c->height);
            if (constexpr auto t = CuImgTypeToFFmpegType<T>{}(); t != c->pix_fmt)
            {
                ost->tmp_frame = allocFrame(t, c->width, c->height);
            }

            AV::AvcodecParametersFromContext(ost->st->codecpar, c);
        }

        static AVFrame *allocAudioFrame(enum AVSampleFormat sample_fmt, const AVChannelLayout *ch_layout, int sample_rate, int nb_samples)
        {
            using namespace Detail;
            auto *frame = AV::AvFrameAlloc();
            frame->format = sample_fmt;
            AV::AvChannelLayoutCopy(&frame->ch_layout, ch_layout);
            frame->sample_rate = sample_rate;
            frame->nb_samples = nb_samples;
            if (nb_samples)
            {
                if (const auto ret = av_frame_get_buffer(frame, 0); ret < 0)
                    CuVid__ThrowEx("[av_frame_get_buffer] {}", AV::AvStrError(ret));
            }
            return frame;
        }

        static void openAudio(AVFormatContext *oc, const AVCodec *codec, AudioStream *ost, AVDictionary *opt_arg)
        {
            using namespace Detail;
            (void)oc;

            auto *c = ost->enc;
            FlagDictionary opt{};
            opt.CopyFrom(opt_arg);
            AV::AvcodecOpen2(c, codec, opt.AddressOf());

            const int nb_samples = (c->codec->capabilities & AV_CODEC_CAP_VARIABLE_FRAME_SIZE) ? 1024 : c->frame_size;
            ost->frame = allocAudioFrame(c->sample_fmt, &c->ch_layout, c->sample_rate, nb_samples);
            ost->tmp_frame = allocAudioFrame(AV_SAMPLE_FMT_S16, &c->ch_layout, c->sample_rate, nb_samples);
            AV::AvcodecParametersFromContext(ost->st->codecpar, c);

            ost->swr_ctx = swr_alloc();
            if (!ost->swr_ctx)
                CuVid__ThrowEx("swr_alloc failed");

            av_opt_set_chlayout(ost->swr_ctx, "in_chlayout", &c->ch_layout, 0);
            av_opt_set_int(ost->swr_ctx, "in_sample_rate", c->sample_rate, 0);
            av_opt_set_sample_fmt(ost->swr_ctx, "in_sample_fmt", AV_SAMPLE_FMT_S16, 0);
            av_opt_set_chlayout(ost->swr_ctx, "out_chlayout", &c->ch_layout, 0);
            av_opt_set_int(ost->swr_ctx, "out_sample_rate", c->sample_rate, 0);
            av_opt_set_sample_fmt(ost->swr_ctx, "out_sample_fmt", c->sample_fmt, 0);

            if (const auto ret = swr_init(ost->swr_ctx); ret < 0)
                CuVid__ThrowEx("[swr_init] {}", AV::AvStrError(ret));
        }

        int writeVideoFrame(AVFormatContext *oc, VideoStream *ost, const VideoFrameType &frame, const int64_t pts)
        {
            return writeFrame(oc, ost->enc, ost->st, getVideoFrame(ost, frame, pts), ost->tmp_pkt);
        }

        int writeAudioFrame(AVFormatContext *oc, AudioStream *ost, const std::uint8_t *pcmS16, const std::size_t bytes, const int64_t pts)
        {
            using namespace Detail;
            auto *c = ost->enc;
            const auto channels = c->ch_layout.nb_channels;
            const auto bytesPerSample = 2 * channels;
            if (bytesPerSample <= 0 || bytes % static_cast<std::size_t>(bytesPerSample) != 0)
                CuVid__ThrowEx("WriteAudio: invalid PCM size");
            const auto nb_samples = static_cast<int>(bytes / static_cast<std::size_t>(bytesPerSample));

            AV::AvFrameMakeWritable(ost->tmp_frame);
            ost->tmp_frame->nb_samples = nb_samples;
            std::memcpy(ost->tmp_frame->data[0], pcmS16, bytes);

            AV::AvFrameMakeWritable(ost->frame);
            ost->frame->nb_samples = nb_samples;
            if (const auto ret = swr_convert(ost->swr_ctx, ost->frame->data, nb_samples,
                                             const_cast<const uint8_t **>(ost->tmp_frame->data), nb_samples);
                ret < 0)
                CuVid__ThrowEx("[swr_convert] {}", AV::AvStrError(ret));
            ost->frame->pts = pts;
            return writeFrame(oc, ost->enc, ost->st, ost->frame, ost->tmp_pkt);
        }

        static int writeFrame(AVFormatContext *fmt_ctx, AVCodecContext *c,
                              AVStream *st, AVFrame *frame, AVPacket *pkt)
        {
            using namespace Detail;

            // send the frame to the encoder
            AV::AvcodecSendFrame(c, frame);

            int ret = 0;
            while (ret >= 0)
            {
                ret = avcodec_receive_packet(c, pkt);
                if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF)
                {
                    break;
                }
                else if (ret < 0)
                {
                    CuVid__ThrowEx("[avcodec_receive_packet] {}", AV::AvStrError(ret));
                }

                /* rescale output packet timestamp values from codec to stream timebase */
                av_packet_rescale_ts(pkt, c->time_base, st->time_base);

                pkt->stream_index = st->index;

                /* Write the compressed frame to the media file. */
                AV::AvInterleavedWriteFrame(fmt_ctx, pkt);
                /* pkt is now blank (av_interleaved_write_frame() takes ownership of
                 * its contents and resets pkt), so that no unreferencing is necessary.
                 * This would be different if one used av_write_frame(). */
            }

            return ret == AVERROR_EOF ? 1 : 0;
        }

        static void fillImage(AVFrame *frame, const VideoFrameType &img)
        {
            if (!img.Data || !frame->data[0])
                CuVid__ThrowEx("fillImage: null frame data");
            if (static_cast<size_t>(frame->width) != img.Width || static_cast<size_t>(frame->height) != img.Height)
                CuVid__ThrowEx("fillImage: size mismatch");

            const auto rowBytes = img.Width * T::ColorSize();
            auto *dst = frame->data[0];
            const auto *src = static_cast<const uint8_t *>(img.Data);
            for (size_t y = 0; y < img.Height; ++y)
                std::memcpy(dst + y * frame->linesize[0], src + y * img.Linesize, rowBytes);
        }

        AVFrame *getVideoFrame(VideoStream *ost, const VideoFrameType &img, const int64_t pts)
        {
            using namespace Detail;

            const auto *c = ost->enc;

            /* when we pass a frame to the encoder, it may keep a reference to it
             * internally; make sure we do not overwrite it here */

            AV::AvFrameMakeWritable(ost->frame);

            if (constexpr auto t = CuImgTypeToFFmpegType<T>{}(); c->pix_fmt != t)
            {
                ost->sws_ctx = AV::SwsGetCachedContext(ost->sws_ctx, c->width, c->height, t,
                                                       c->width, c->height, c->pix_fmt, SWS_BICUBIC, nullptr, nullptr, nullptr);

                fillImage(ost->tmp_frame, img);
                sws_scale(ost->sws_ctx, (const uint8_t *const *)ost->tmp_frame->data,
                          ost->tmp_frame->linesize, 0, c->height, ost->frame->data,
                          ost->frame->linesize);
            }
            else
            {
                fillImage(ost->frame, img);
            }

            ost->frame->pts = pts;

            return ost->frame;
        }

        template <typename T = Stream>
        static void closeStream(AVFormatContext *oc, T *ost)
        {
            avcodec_free_context(&ost->enc);
            av_frame_free(&ost->frame);
            av_frame_free(&ost->tmp_frame);
            av_packet_free(&ost->tmp_pkt);

            if constexpr (std::is_same_v<T, VideoStream>)
            {
                sws_freeContext(ost->sws_ctx);
            }
            else if constexpr (std::is_same_v<T, AudioStream>)
            {
                swr_free(&ost->swr_ctx);
            }
        }
    };

    /** @brief @c CuGray 像素编码器别名。 */
    using EncoderGray = Encoder<CuImg::CuGray>;
    /** @brief @c CuGray16 像素编码器别名。 */
    using EncoderGray16 = Encoder<CuImg::CuGray16>;
    /** @brief @c CuRGB 像素编码器别名。 */
    using EncoderRGB = Encoder<CuImg::CuRGB>;
    /** @brief @c CuRGB16 像素编码器别名。 */
    using EncoderRGB16 = Encoder<CuImg::CuRGB16>;
    /** @brief @c CuRGB32f 像素编码器别名。 */
    using EncoderRGB32f = Encoder<CuImg::CuRGB32f>;
    /** @brief @c CuRGBA 像素编码器别名。 */
    using EncoderRGBA = Encoder<CuImg::CuRGBA>;
    /** @brief @c CuRGBA16 像素编码器别名。 */
    using EncoderRGBA16 = Encoder<CuImg::CuRGBA16>;
    /** @brief @c CuBGR 像素编码器别名。 */
    using EncoderBGR = Encoder<CuImg::CuBGR>;
};
