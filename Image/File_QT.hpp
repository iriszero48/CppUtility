#pragma once

#ifdef CU_IMG_HAS_QT
#include <QImageReader>
#include <QImageWriter>
#include <QImageIOHandler>

#include "Image.hpp"
#include "Exception.hpp"

#include <string>

namespace CuImg::Detail::QT
{
    inline std::string QByteArrayToStd(const QByteArray &ba)
    {
        return std::string(ba.constData(), static_cast<size_t>(ba.size()));
    }

    inline std::string QStringToStd(const QString &s)
    {
        const auto u8 = s.toUtf8();
        return QByteArrayToStd(u8);
    }

    inline void MergeTextFromImage(const QImage &img, QtLoadInfo &info)
    {
        const auto keys = img.textKeys();
        for (const auto &k : keys)
        {
            const auto key = QStringToStd(k);
            if (info.Text.find(key) != info.Text.end())
                continue;
            info.Text.emplace(key, QStringToStd(img.text(k)));
        }
    }

    inline void FillLoadInfoFromReader(QImageReader &reader, QtLoadInfo &info, const bool keepFrameDelays)
    {
        if (!keepFrameDelays)
            info = {};
        else
        {
            // Keep FrameDelaysMs; refresh the rest.
            auto delays = std::move(info.FrameDelaysMs);
            info = {};
            info.FrameDelaysMs = std::move(delays);
        }

        info.Format = QByteArrayToStd(reader.format());
        info.SupportsAnimation = reader.supportsAnimation();
        info.ImageCount = reader.imageCount();
        info.LoopCount = reader.loopCount();
        info.AutoTransform = reader.autoTransform();

        const auto keys = reader.textKeys();
        for (const auto &k : keys)
            info.Text.emplace(QStringToStd(k), QStringToStd(reader.text(k)));

        if (reader.supportsOption(QImageIOHandler::Size))
        {
            const auto sz = reader.size();
            if (sz.isValid())
            {
                info.SizeW = sz.width();
                info.SizeH = sz.height();
            }
        }
        if (reader.supportsOption(QImageIOHandler::SubType))
        {
            const auto st = reader.subType();
            if (!st.isEmpty())
                info.SubType = QByteArrayToStd(st);
        }
        if (reader.supportsOption(QImageIOHandler::ImageFormat))
            info.ImageFormat = static_cast<int>(reader.imageFormat());
        if (reader.supportsOption(QImageIOHandler::ImageTransformation))
            info.Transformation = static_cast<int>(reader.transformation());
    }

    template <typename T, QImage::Format F>
    decltype(auto) QtLoadFile(const std::filesystem::path &path, Image<T, Backend::QT> &img)
    {
        using CtxType = typename Image<T, Backend::QT>::ContextType;

        CtxType ctx{};
        QImageReader reader;
        reader.setFileName(QString::fromUtf8(reinterpret_cast<const char *>(path.u8string().c_str())));
        FillLoadInfoFromReader(reader, ctx.Info, false);
        if (!reader.read(&ctx.Img))
        {
            const auto err = reader.errorString().toUtf8();
            throw CuImg_QtException(u8"[QImageReader::read] ",
                                    std::u8string_view(reinterpret_cast<const char8_t *>(err.data()),
                                                       static_cast<size_t>(err.size())));
        }

        if (auto &i = ctx.Img; i.format() != F)
            i = i.convertToFormat(F);
        MergeTextFromImage(ctx.Img, ctx.Info);
        const int delay = reader.nextImageDelay();
        if (delay >= 0)
            ctx.Info.FrameDelaysMs.push_back(delay);
        img.GetContext() = std::move(ctx);
    }

    template <typename T>
    void QtSaveFile(const std::filesystem::path &path, const Image<T, Backend::QT> &img)
    {
        QImageWriter writer;
        writer.setFileName(QString::fromUtf8(reinterpret_cast<const char *>(path.u8string().c_str())));
        if (!writer.write(img.GetContext().Img))
        {
            const auto err = writer.errorString().toUtf8();
            throw CuImg_QtException(u8"[QImageWriter::write] ",
                                    std::u8string_view(reinterpret_cast<const char8_t *>(err.data()),
                                                       static_cast<size_t>(err.size())));
        }
    }

    template <typename T>
    void QtLoadMultiImage(const std::filesystem::path &path, MultiImage<T, Backend::QT> &imgs)
    {
        constexpr auto F = ToQtFormat<T>::Format();
        auto &ctx = imgs.GetContext();
        ctx.EnsureShared();
        ctx.Images.clear();
        ctx.GetInfo() = {};

        QImageReader reader;
        reader.setFileName(QString::fromUtf8(reinterpret_cast<const char *>(path.u8string().c_str())));
        FillLoadInfoFromReader(reader, ctx.GetInfo(), false);

        const int hint = reader.imageCount();
        if (hint > 0)
            ctx.Images.reserve(static_cast<size_t>(hint));

        while (reader.canRead())
        {
            QImage frame;
            if (!reader.read(&frame) || frame.isNull())
                break;
            if (frame.format() != F)
                frame = frame.convertToFormat(F);
            MergeTextFromImage(frame, ctx.GetInfo());
            ctx.GetInfo().FrameDelaysMs.push_back(reader.nextImageDelay());
            ctx.Images.push_back(std::make_shared<QImage>(std::move(frame)));
        }

        if (ctx.Images.empty())
            throw CuImg_QtException(u8"[QImageReader] no frames");
        if (ctx.GetInfo().ImageCount <= 0)
            ctx.GetInfo().ImageCount = static_cast<int>(ctx.Images.size());
    }

    template <typename T>
    void QtSaveMultiImage(const std::filesystem::path &path, const MultiImage<T, Backend::QT> &imgs)
    {
        const auto &frames = imgs.GetContext().Images;
        if (frames.empty() || !frames.front())
            throw CuImg_QtException(u8"[QImageWriter] empty frames");

        QImageWriter writer;
        writer.setFileName(QString::fromUtf8(reinterpret_cast<const char *>(path.u8string().c_str())));
        // Qt writers generally do not reliably write multi-frame animations via QImageWriter.
        if (frames.size() > 1)
            throw CuImg_QtException(u8"[QImageWriter] multi-frame save not supported");
        if (!writer.write(*frames.front()))
        {
            const auto err = writer.errorString().toUtf8();
            throw CuImg_QtException(u8"[QImageWriter::write] ",
                                    std::u8string_view(reinterpret_cast<const char8_t *>(err.data()),
                                                       static_cast<size_t>(err.size())));
        }
    }
}
#endif
