#pragma once

#include "Image.hpp"
#include "Exception.hpp"

#include "File/File.hpp"

#include <list>
#include <memory>
#include <optional>
#include <sstream>
#include <string>

namespace CuImg::Detail::GraphicsMagick
{
    inline void FillLoadInfo(const Magick::Image &cim, GraphicsMagickLoadInfo &info)
    {
        // Magick++ getters for attributes/profiles are often non-const.
        auto &im = const_cast<Magick::Image &>(cim);
        info = {};
        try
        {
            info.Magick = im.magick();
            info.Comment = im.comment();
            info.Label = im.label();
            info.Columns = im.columns();
            info.Rows = im.rows();
            info.Depth = im.depth();
            info.Scene = im.scene();
            info.AnimationDelay = im.animationDelay();
            info.AnimationIterations = im.animationIterations();
            info.Orientation = static_cast<int>(im.orientation());
            info.ColorSpace = static_cast<int>(im.colorSpace());
            info.ClassType = static_cast<int>(im.classType());
            info.ResolutionUnits = static_cast<int>(im.resolutionUnits());
            {
                const auto d = im.density();
                info.DensityX = static_cast<double>(d.width());
                info.DensityY = static_cast<double>(d.height());
            }
            {
                const auto p = im.page();
                std::ostringstream oss;
                oss << p.width() << 'x' << p.height() << '+' << p.xOff() << '+' << p.yOff();
                info.Page = oss.str();
            }
        }
        catch (...)
        {
        }

        // Named attributes via formatExpression dump when available.
        try
        {
            auto dump = im.formatExpression("%[*]");
            std::istringstream iss(dump);
            std::string line;
            while (std::getline(iss, line))
            {
                if (line.empty())
                    continue;
                const auto eq = line.find('=');
                if (eq == std::string::npos)
                {
                    const auto sp = line.find(' ');
                    if (sp == std::string::npos)
                        continue;
                    info.Attributes.emplace(line.substr(0, sp), line.substr(sp + 1));
                }
                else
                {
                    info.Attributes.emplace(line.substr(0, eq), line.substr(eq + 1));
                }
            }
        }
        catch (...)
        {
        }

        static const char *kAttrKeys[] = {"comment", "label", "EXIF:Orientation", "EXIF:DateTime",
                                          "EXIF:Make", "EXIF:Model", "EXIF:Software", nullptr};
        for (auto **p = kAttrKeys; *p; ++p)
        {
            try
            {
                const auto v = im.attribute(*p);
                if (!v.empty())
                    info.Attributes.emplace(*p, v);
            }
            catch (...)
            {
            }
        }

        static const char *kProfiles[] = {"ICM", "ICC", "IPTC", "8BIM", "EXIF", "APP1", "XMP", "iptc",
                                          "icc", "exif", "xmp", nullptr};
        for (auto **p = kProfiles; *p; ++p)
        {
            try
            {
                const Magick::Blob blob = im.profile(*p);
                if (blob.data() && blob.length() > 0)
                {
                    const auto *bytes = static_cast<const std::uint8_t *>(blob.data());
                    info.Profiles.emplace(
                        *p, std::vector<std::uint8_t>(bytes, bytes + static_cast<size_t>(blob.length())));
                }
            }
            catch (...)
            {
            }
        }

        try
        {
            auto *iter = MagickLib::AllocateImageProfileIterator(im.constImage());
            if (iter)
            {
                const char *name = nullptr;
                const unsigned char *datum = nullptr;
                size_t length = 0;
                while (MagickLib::NextImageProfile(iter, &name, &datum, &length))
                {
                    if (name && datum && length > 0 && info.Profiles.find(name) == info.Profiles.end())
                        info.Profiles.emplace(name, std::vector<std::uint8_t>(datum, datum + length));
                }
                MagickLib::DeallocateImageProfileIterator(iter);
            }
        }
        catch (...)
        {
        }
    }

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
        FillLoadInfo(img.GetContext().Img, img.GetContext().GetInfo());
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
        if (!ctx.Images.empty() && ctx.Images.front())
            FillLoadInfo(*ctx.Images.front(), ctx.GetInfo());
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
