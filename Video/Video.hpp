#pragma once

/**
 * @file Video.hpp
 * @brief 基于 FFmpeg 的音视频编解码（命名空间 @c CuVid ：@c AV / Decoder/Encoder 等）。
 *
 * @par 依赖
 * - 需链接 libavdevice / libav* / swscale / swresample。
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

namespace CuVid
{
    CuExcept_MakeException(Exception, CuExcept, U8Exception);
    
#define CuVid__Except(...) Exception(CuStr::FormatU8(__VA_ARGS__))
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

    namespace AV
    {
            [[maybe_unused]] static bool Inited = []()
            {
#if defined(LIBAVDEVICE_VERSION_MAJOR) && (LIBAVDEVICE_VERSION_MAJOR < 60)
                avdevice_register_all();
#elif defined(FF_API_NEXT)
                avdevice_register_all();
#endif
                return true;
            }();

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

            inline int AvformatOpenInput(AVFormatContext **ps, const char *url, const AVInputFormat *fmt, AVDictionary **options)
            {
                CuVid__FfApiLess0(avformat_open_input, ps, url, fmt, options);
            }

            inline const AVInputFormat *AvFindInputFormat(const char *short_name)
            {
                const auto *fmt = av_find_input_format(short_name);
                if (fmt == nullptr)
                    CuVid__ThrowEx("[av_find_input_format] the format<", short_name, "> cannot be find");
                return fmt;
            }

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

            inline void *AvMalloc(size_t size)
            {
                CuVid__FfApiEqNullAlloc(av_malloc, "buffer", size);
            }

            inline AVFormatContext *AvformatAllocContext()
            {
                CuVid__FfApiEqNullAlloc(avformat_alloc_context, "AVFormat");
            }

            inline void AvformatCloseInput(AVFormatContext **s)
            {
                avformat_close_input(s);
            }

            inline int AvformatFindStreamInfo(AVFormatContext *ic, AVDictionary **options)
            {
                CuVid__FfApiLess0(avformat_find_stream_info, ic, options);
            }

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

            inline AVCodecContext *AvcodecAllocContext3(const AVCodec *codec)
            {
                CuVid__FfApiEqNullAlloc(avcodec_alloc_context3, "AVCodec", codec);
            }

            inline int AvcodecParametersToContext(AVCodecContext *codec,
                                                  const AVCodecParameters *par)
            {
                CuVid__FfApiLess0(avcodec_parameters_to_context, codec, par);
            }

            inline int AvcodecOpen2(AVCodecContext *avctx, const AVCodec *codec, AVDictionary **options)
            {
                CuVid__FfApiLess0(avcodec_open2, avctx, codec, options);
            }

            inline struct SwsContext *SwsGetCachedContext(struct SwsContext *context,
                                                          int srcW, int srcH, enum AVPixelFormat srcFormat,
                                                          int dstW, int dstH, enum AVPixelFormat dstFormat,
                                                          int flags, SwsFilter *srcFilter,
                                                          SwsFilter *dstFilter, const double *param)
            {
                CuVid__FfApiEqNullAlloc(sws_getCachedContext, "SWS", context, srcW, srcH, srcFormat, dstW, dstH, dstFormat, flags, srcFilter, dstFilter, param);
            }

            inline AVFrame *AvFrameAlloc()
            {
                CuVid__FfApiEqNullAlloc(av_frame_alloc, "AVFrame", );
            }

            inline int AvImageGetBufferSize(enum AVPixelFormat pix_fmt, int width, int height, int align)
            {
                CuVid__FfApiLess0(av_image_get_buffer_size, pix_fmt, width, height, align);
            }

            inline int AvImageFillArrays(uint8_t *dst_data[4], int dst_linesize[4],
                                         const uint8_t *src, enum AVPixelFormat pix_fmt, int width, int height, int align)
            {
                CuVid__FfApiLess0(av_image_fill_arrays, dst_data, dst_linesize, src, pix_fmt, width, height, align);
            }

            inline AVPacket *AvPacketAlloc()
            {
                CuVid__FfApiEqNullAlloc(av_packet_alloc, "AVPacket");
            }

            inline int AvcodecSendPacket(AVCodecContext *avctx, const AVPacket *avpkt)
            {
                CuVid__FfApiLess0(avcodec_send_packet, avctx, avpkt);
            }

            inline int SwsGetColorspaceDetails(struct SwsContext *c, const int inv_table[4],
                                               int srcRange, const int table[4], int dstRange,
                                               int brightness, int contrast, int saturation)
            {
                CuVid__FfApiLess0(sws_setColorspaceDetails, c, inv_table, srcRange, table, dstRange, brightness, contrast, saturation);
            }

            inline int AvReadFrame(AVFormatContext *s, AVPacket *pkt)
            {
                CuVid__FfApiLess0(av_read_frame, s, pkt);
            }

            inline int AvformatAllocOutputContext2(AVFormatContext **ctx, const AVOutputFormat *oformat,
                                                   const char *format_name, const char *filename)
            {
                CuVid__FfApiLess0(avformat_alloc_output_context2, ctx, oformat, format_name, filename);
            }

            inline const AVCodec *AvcodecFindEncoder(enum AVCodecID id)
            {
                const auto ctx = avcodec_find_encoder(id);
                if (ctx == nullptr)
                    CuVid__ThrowEx("[avcodec_find_encoder] the encoder<{}> cannot be find", avcodec_get_name(id));
                return ctx;
            }

            inline const AVCodec *AvcodecFindEncoderByName(const char *name)
            {
                const auto ctx = avcodec_find_encoder_by_name(name);
                if (ctx == nullptr)
                    CuVid__ThrowEx("[avcodec_find_encoder_by_name] the encoder<{}> cannot be find", name);
                return ctx;
            }

            inline AVStream *AvformatNewStream(AVFormatContext *s, const AVCodec *c)
            {
                CuVid__FfApiEqNullAlloc(avformat_new_stream, "Stream", s, c);
            }

            inline int AvChannelLayoutCopy(AVChannelLayout *dst, const AVChannelLayout *src)
            {
                CuVid__FfApiLess0(av_channel_layout_copy, dst, src);
            }

            inline int AvDictCopy(AVDictionary **dst, const AVDictionary *src, int flags)
            {
                CuVid__FfApiLess0(av_dict_copy, dst, src, flags);
            }

            inline int AvFrameGetBuffer(AVFrame *frame, int align)
            {
                CuVid__FfApiLess0(av_frame_get_buffer, frame, align);
            }

            inline int AvcodecParametersFromContext(AVCodecParameters *par,
                                                    const AVCodecContext *codec)
            {
                CuVid__FfApiLess0(avcodec_parameters_from_context, par, codec);
            }

            inline int AvioOpen(AVIOContext **s, const char *url, int flags)
            {
                CuVid__FfApiLess0(avio_open, s, url, flags);
            }

            inline int AvioOpen2(AVIOContext **s, const char *url, int flags, const AVIOInterruptCB *int_cb, AVDictionary **options)
            {
                CuVid__FfApiLess0(avio_open2, s, url, flags, int_cb, options);
            }

            inline int AvformatWriteHeader(AVFormatContext *s, AVDictionary **options)
            {
                CuVid__FfApiLess0(avformat_write_header, s, options);
            }

            inline int AvWriteTrailer(AVFormatContext *s)
            {
                CuVid__FfApiLess0(av_write_trailer, s);
            }

            inline int AvcodecSendFrame(AVCodecContext *avctx, const AVFrame *frame)
            {
                CuVid__FfApiLess0(avcodec_send_frame, avctx, frame);
            }

            inline int AvFrameMakeWritable(AVFrame *frame)
            {
                CuVid__FfApiLess0(av_frame_make_writable, frame);
            }

            inline int AvcodecReceivePacket(AVCodecContext *avctx, AVPacket *avpkt)
            {
                CuVid__FfApiLess0(avcodec_receive_packet, avctx, avpkt);
            }

            inline int AvInterleavedWriteFrame(AVFormatContext *s, AVPacket *pkt)
            {
                CuVid__FfApiLess0(av_interleaved_write_frame, s, pkt);
            }

            inline int AvDictSet(AVDictionary **pm, const char *key, const char *value, const int flags)
            {
                CuVid__FfApiLess0(av_dict_set, pm, key, value, flags);
            }

            inline int AvDictSetInt(AVDictionary **pm, const char *key, int64_t value, int flags)
            {
                CuVid__FfApiLess0(av_dict_set_int, pm, key, value, flags);
            }

            inline AVDictionaryEntry *AvDictGet(AVDictionary *dict, const char *key, const AVDictionaryEntry *prev, const int flags)
            {
                return av_dict_get(dict, key, prev, flags);
            }

            class MemoryStream
            {
            public:
                MemoryStream() = delete;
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

                MemoryStream(MemoryStream &&ms) noexcept
                {
                    this->size_ = ms.size_;
                    this->data_ = ms.data_;
                    ms.data_ = nullptr;
                    this->keep_ = ms.keep_;
                    this->index_ = ms.index_;
                }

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

                ~MemoryStream()
                {
                    if (keep_)
                        delete[] data_;
                }

                [[nodiscard]] uint64_t Size() const
                {
                    return size_;
                }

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

            class MemoryStreamIoContext
            {
                static constexpr auto bufferSize_ = 4096;

            public:
                MemoryStreamIoContext(MemoryStreamIoContext const &) = delete;
                MemoryStreamIoContext &operator=(MemoryStreamIoContext const &) = delete;
                MemoryStreamIoContext(MemoryStreamIoContext &&) = delete;
                MemoryStreamIoContext &operator=(MemoryStreamIoContext &&) = delete;

                MemoryStreamIoContext(MemoryStream inputStream) : inputStream_(std::move(inputStream)),
                                                                  buffer_(static_cast<unsigned char *>(AvMalloc(bufferSize_))),
                                                                  ctx_(AvioAllocContext(buffer_, bufferSize_, 0, this,
                                                                                       &MemoryStreamIoContext::Read, nullptr, &MemoryStreamIoContext::Seek)) {}

                ~MemoryStreamIoContext()
                {
                    av_free(ctx_);
                }

                void ResetInnerContext()
                {
                    ctx_ = nullptr;
                    buffer_ = nullptr;
                }

                static int Read(void *opaque, unsigned char *buf, const int bufSize)
                {
                    auto h = static_cast<MemoryStreamIoContext *>(opaque);
                    return h->inputStream_.Read(buf, bufSize);
                }

                static int64_t Seek(void *opaque, const int64_t offset, const int whence)
                {
                    auto h = static_cast<MemoryStreamIoContext *>(opaque);

                    if (0x10000 == whence)
                        return h->inputStream_.Size();

                    return h->inputStream_.Seek(offset, whence);
                }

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

    using U8String = decltype(std::filesystem::path{}.u8string());
    using U8StringView = std::basic_string_view<U8String::value_type>;
    using CodecParamType = std::variant<AVCodecID, U8String>;

    namespace AV
    {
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
        struct CuImgTypeToFFmpegType<CuImg::CuRGB>
        {
            constexpr AVPixelFormat operator()() { return AV_PIX_FMT_RGB24; }
        };

        template <>
        struct CuImgTypeToFFmpegType<CuImg::CuRGBA>
        {
            constexpr AVPixelFormat operator()() { return AV_PIX_FMT_RGBA; }
        };

        template <>
        struct CuImgTypeToFFmpegType<CuImg::CuBGR>
        {
            constexpr AVPixelFormat operator()() { return AV_PIX_FMT_BGR24; }
        };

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

        inline const char *GetCString(const U8String &str)
        {
            return reinterpret_cast<const char *>(str.c_str());
        }
    }

    struct FlagDictionary
    {
        AVDictionary *Dict = nullptr;

        FlagDictionary() = default;

        ~FlagDictionary()
        {
            av_dict_free(&Dict);
        }

        FlagDictionary(const FlagDictionary &dict)
        {
            CopyFrom(dict);
        }

        FlagDictionary(FlagDictionary &&dict) noexcept
        {
            MoveFrom(std::move(dict));
        }

        FlagDictionary &operator=(const FlagDictionary &dict)
        {
            CopyFrom(dict);
            return *this;
        }

        FlagDictionary &operator=(FlagDictionary &&dict) noexcept
        {
            MoveFrom(std::move(dict));
            return *this;
        }

        void CopyFrom(const AVDictionary *dict)
        {
            Clear();
            av_dict_copy(&Dict, dict, 0);
        }

        void CopyFrom(const FlagDictionary &dict)
        {
            CopyFrom(dict.Dict);
        }

        void MoveFrom(AVDictionary **dict)
        {
            Clear();
            Dict = *dict;
            dict = nullptr;
        }

        void MoveFrom(FlagDictionary &&dict)
        {
            MoveFrom(&dict.Dict);
        }

        FlagDictionary Clone()
        {
            return FlagDictionary(*this);
        }

        AVDictionary **AddressOf()
        {
            return &Dict;
        }

        void Clear()
        {
            if (Dict)
            {
                av_dict_free(&Dict);
                Dict = nullptr;
            }
        }

        FlagDictionary &Set(const U8StringView &key, const U8StringView &value)
        {
            AV::AvDictSet(&Dict, (const char *)key.data(), (const char *)value.data(), 0);
            return *this;
        }

        FlagDictionary &Set(const U8StringView &key, const int64_t value)
        {
            av_dict_set_int(&Dict, (const char *)key.data(), value, 0);
            return *this;
        }

        [[nodiscard]] std::optional<U8String> Get(const char *key) const
        {
            return AV::DictGetU8(Dict, key);
        }

        [[nodiscard]] std::optional<U8String> GetFirst(std::initializer_list<const char *> keys) const
        {
            return AV::DictGetFirstU8(Dict, keys);
        }
    };

    enum StreamType : int
    {
        StreamTypeNone = 0,
        StreamTypeVideo = (1 << 0),
        StreamTypeAudio = (1 << 1),
        StreamTypeSubtitle = (1 << 2),
        StreamTypeData = (1 << 3),
    };

    /// Plane view over decoded/encoded pixels; depends only on CuColor `T`, not CuImg::Image.
    template <typename T>
    struct FrameView
    {
        using Type = T;

        void *Data = nullptr;
        size_t Size = 0;
        size_t Linesize = 0;
        size_t Width = 0;
        size_t Height = 0;
    };

    template <typename Tc = CuImg::CuRGBA>
    class Decoder
    {
    private:
        using T = Tc;

    public:
        using VideoFrameType = FrameView<T>;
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

            bool FileEof = false;
            bool Eof = false;
            bool packetPending = false; // pkt read but not yet accepted by avcodec_send_packet

            AV::MemoryStream *ms;
            AV::MemoryStreamIoContext *privCtx;
        } ctx_{};

    public:
        struct DecoderConfig
        {
            bool UseMultiThread = true;

            int DecodeType = StreamTypeVideo;

            using FilePath = std::filesystem::path;
            using MemoryFile = std::span<const uint8_t>;
            std::variant<FilePath, MemoryFile> Input{};

            std::optional<U8String> FormatName{};
            FlagDictionary Options{};
            std::optional<std::variant<AVCodecID, U8String>> CodecIdOrName{};

            std::optional<int> VideoHeight{};
            std::optional<int> VideoWidth{};

            int VideoIndex = -1;
            int AudioIndex = -1;

            std::function<void(VideoFrameType &)> VideoHandler = nullptr;
            std::function<void(AudioFrameType)> AudioHandler = nullptr;
        } Config{};

        Decoder()
        {
        }

        ~Decoder()
        {
            Reset();
        }

        Decoder(const Decoder &) = delete;
        Decoder(Decoder &&dec) noexcept
        {
            ctx_ = std::move(dec.ctx_);
            Config = std::move(dec.Config);
            dec.ctx_ = {};
            dec.Config = {};
        }

        Decoder &operator=(const Decoder &) = delete;
        Decoder &operator=(Decoder &&dec) noexcept
        {
            Reset();
            ctx_ = std::move(dec.ctx_);
            Config = std::move(dec.Config);
            dec.ctx_ = {};
            dec.Config = {};
            return *this;
        }

        AVFormatContext *GetFormatContext() const { return ctx_.fmtCtx; }
        AVCodecContext *GetVideoCodecContext() const { return ctx_.videoCtx; }
        AVFrame *GetCurrentFrame() const { return ctx_.frame; }
        AVPacket *GetCurrentPacket() const { return ctx_.pkt; }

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

        bool TrySendFrame()
        {
            using namespace Detail;

            if (!ctx_.packetPending)
            {
                int ret = av_read_frame(ctx_.fmtCtx, ctx_.pkt);
                if (ret == AVERROR_EOF)
                {
                    ctx_.FileEof = true;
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

                if (!ctx_.currentCodecCtx && !ctx_.FileEof)
                {
                    av_packet_unref(ctx_.pkt);
                    return false;
                }
                ctx_.packetPending = true;
            }

            if (!ctx_.currentCodecCtx)
            {
                ctx_.packetPending = false;
                return false;
            }

            const int ret = avcodec_send_packet(ctx_.currentCodecCtx, ctx_.FileEof ? nullptr : ctx_.pkt);
            if (ret == AVERROR(EAGAIN))
                return true;
            if (ret < 0)
                CuVid__ThrowEx("[avcodec_send_packet] {}", AV::AvStrError(ret));

            if (!ctx_.FileEof)
                av_packet_unref(ctx_.pkt);
            ctx_.packetPending = false;
            return true;
        }

        void SendFrame()
        {
            while (!TrySendFrame() && !ctx_.FileEof)
            {
            }
        }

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
                        ctx_.Eof = true;
                        av_packet_unref(ctx_.pkt);
                        return StreamTypeNone;
                    }
                    if (ret == AVERROR(EAGAIN))
                    {
                        // Keep pkt if send has not accepted it yet (packetPending).
                        if (!ctx_.packetPending)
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
                if (ctx_.FileEof)
                    ctx_.Eof = true;
            }

            return result;
        }

        bool Eof()
        {
            return ctx_.Eof;
        }

        StreamType Read()
        {
            using namespace Detail;

            while (!Eof())
            {
                if (!ctx_.FileEof)
                    SendFrame();
                if (const auto t = RecvFrame(); t != StreamTypeNone)
                {
                    return t;
                }
            }

            return StreamTypeNone;
        }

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

    using DecoderRGB = Decoder<CuImg::CuRGB>;
    using DecoderRGBA = Decoder<CuImg::CuRGBA>;
    using DecoderBGR = Decoder<CuImg::CuBGR>;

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
        struct EncodeConfig
        {
#define CuVid__ValidateCond(expr) \
    if (!(expr))           \
    CuVid__ThrowEx("assert(" #expr ")")
            struct VideoConfig
            {
                int Width = 0;
                int Height = 0;
                AVRational TimeBase{0, 0};

                std::optional<std::variant<AVCodecID, U8String>> CodecIdOrName{};
                std::optional<AVPixelFormat> PixelFormat{};

                std::optional<std::function<void(AVFrame *)>> SetParametersHandler = nullptr;

                void Validate() const
                {
                    CuVid__ValidateCond(Width > 0);
                    CuVid__ValidateCond(Height > 0);
                    CuVid__ValidateCond(TimeBase.num && TimeBase.den);
                }
            } Video;

            struct AudioConfig
            {
                AVCodecID CodecId = AV_CODEC_ID_NONE;

                void Validate() const
                {
                    CuVid__ValidateCond(CodecId != AV_CODEC_ID_NONE);
                }
            } Audio;

            std::optional<U8String> FormatName{};
            U8String OutputPath;
            FlagDictionary Opt{};

            int OutputStream = StreamTypeVideo;

            [[nodiscard]] const char *GetOutputPath() const
            {
                return reinterpret_cast<const char *>(OutputPath.c_str());
            }

            [[nodiscard]] const char *GetFormatName() const
            {
                return reinterpret_cast<const char *>(FormatName.has_value() ? FormatName->c_str() : NULL);
            }
#undef CuVid__ValidateCond
        } Config{};

        Encoder() = default;

        AVFormatContext *GetAVFormatContext() { return ctx_.Oc; }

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

        void Write(const VideoFrameType &frame, const int64_t pts)
        {
            writeVideoFrame(ctx_.Oc, &ctx_.video_st, frame, pts);
        }

        void WriteAudio(const std::uint8_t *pcmS16, const std::size_t bytes, const int64_t pts)
        {
            writeAudioFrame(ctx_.Oc, &ctx_.audio_st, pcmS16, bytes, pts);
        }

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

    using EncoderRGB = Encoder<CuImg::CuRGB>;
    using EncoderRGBA = Encoder<CuImg::CuRGBA>;
    using EncoderBGR = Encoder<CuImg::CuBGR>;
};
