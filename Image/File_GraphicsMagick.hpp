#pragma once

#include "Image.hpp"
#include "Exception.hpp"

#include "File/File.hpp"

#include <list>
#include <memory>
#include <optional>

namespace CuImg::Detail::GraphicsMagick
{
    template <typename T>
    inline void GraphicsMagickLoadFile(const std::filesystem::path &path, DiscreteImage<T, Backend::GraphicsMagick> &img)
    {
        CuImg::Detail::GraphicsMagick::EnsureMagickInit();
        std::optional<std::string> pathBuf{};
        try
        {
            pathBuf = path.string();
        }
        catch (...)
        {
        }

        if (pathBuf)
        {
            img.GetContext().Img.read(*pathBuf);
        }
        else
        {
            Magick::Blob data{};
            const auto bytes = CuFile::ReadAllBytes(path);
            data.update(bytes.data(), bytes.size());
            img.GetContext().Img.read(data);
        }
        EnsureImageMatchesPixelType<T>(img.GetContext().Img);
    }

    template <typename T>
    inline void GraphicsMagickLoadMultiImage(const std::filesystem::path &path, MultiImage<T, Backend::GraphicsMagick> &imgs)
    {
        EnsureMagickInit();
        auto &ctx = imgs.GetContext();
        ctx.Images.clear();
        std::list<Magick::Image> loaded{};
        Magick::readImages(&loaded, path.string());
        ctx.Images.reserve(loaded.size());
        for (auto &im : loaded)
        {
            EnsureImageMatchesPixelType<T>(im);
            ctx.Images.push_back(std::make_shared<Magick::Image>(std::move(im)));
        }
    }

    template <typename T>
    inline void GraphicsMagickSaveFile(const std::filesystem::path &path, const DiscreteImage<T, Backend::GraphicsMagick> &img)
    {
        EnsureMagickInit();
        std::optional<std::string> pathBuf{};
        try
        {
            pathBuf = path.string();
        }
        catch (...)
        {
        }

        auto i = img.GetContext().Img;
        if (pathBuf)
        {
            i.write(*pathBuf);
        }
        else
        {
            Magick::Blob data{};
            i.write(&data, path.extension().string().substr(1));
            CuFile::WriteAllBytes(path, static_cast<const uint8_t *>(data.data()), data.length());
        }
    }

    template <typename T>
    inline void GraphicsMagickSaveMultiImage(const std::filesystem::path &path, const MultiImage<T, Backend::GraphicsMagick> &imgs)
    {
        EnsureMagickInit();
        const auto &frames = imgs.GetContext().Images;
        if (frames.empty())
            throw CuImg_StdException(u8"GraphicsMagick save multi: empty frames");

        std::list<Magick::Image> out{};
        for (const auto &frame : frames)
        {
            if (!frame)
                throw CuImg_StdException(u8"GraphicsMagick save multi: null frame");
            out.push_back(*frame);
        }

        std::optional<std::string> pathBuf{};
        try
        {
            pathBuf = path.string();
        }
        catch (...)
        {
        }

        if (pathBuf)
        {
            Magick::writeImages(out.begin(), out.end(), *pathBuf);
        }
        else
        {
            Magick::Blob data{};
            Magick::writeImages(out.begin(), out.end(), &data, true);
            CuFile::WriteAllBytes(path, static_cast<const uint8_t *>(data.data()), data.length());
        }
    }

#ifdef CU_IMG_GM_USE_DEPTH_8
    inline void GraphicsMagickLoadFile(const std::filesystem::path &path, DiscreteImageRGBOpacity_GraphicsMagick &img)
    {
        GraphicsMagickLoadFile<CuRGBOpacity>(path, img);
    }

    inline void GraphicsMagickSaveFile(const std::filesystem::path &path, const DiscreteImageRGBOpacity_GraphicsMagick &img)
    {
        GraphicsMagickSaveFile<CuRGBOpacity>(path, img);
    }
#endif

#ifdef CU_IMG_GM_USE_DEPTH_16
    inline void GraphicsMagickLoadFile(const std::filesystem::path &path, DiscreteImageRGBOpacity16_GraphicsMagick &img)
    {
        GraphicsMagickLoadFile<CuRGBOpacity16>(path, img);
    }

    inline void GraphicsMagickSaveFile(const std::filesystem::path &path, const DiscreteImageRGBOpacity16_GraphicsMagick &img)
    {
        GraphicsMagickSaveFile<CuRGBOpacity16>(path, img);
    }
#endif
}
