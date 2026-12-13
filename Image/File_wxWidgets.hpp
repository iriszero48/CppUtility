#pragma once

#include "Image.hpp"

#include <wx/log.h>
#include <wx/image.h>

#include <string>

namespace CuImg::Detail::WxWidgets
{
    inline std::string WxToStd(const wxString &s)
    {
        const auto u8 = s.ToUTF8();
        return std::string(u8.data(), u8.length());
    }

    inline void FillLoadInfo(const wxImage &img, WxImageDiscreteContext::LoadInfo &info)
    {
        info = {};
        info.Width = img.GetWidth();
        info.Height = img.GetHeight();
        info.IsOk = img.IsOk();
        info.HasAlpha = img.HasAlpha();
        info.HasMask = img.HasMask();
        if (info.HasMask)
        {
            info.MaskR = img.GetMaskRed();
            info.MaskG = img.GetMaskGreen();
            info.MaskB = img.GetMaskBlue();
        }
        info.Type = static_cast<int>(img.GetType());

        static const wxString kOptionKeys[] = {
            wxIMAGE_OPTION_FILENAME,
            wxIMAGE_OPTION_RESOLUTION,
            wxIMAGE_OPTION_RESOLUTIONX,
            wxIMAGE_OPTION_RESOLUTIONY,
            wxIMAGE_OPTION_RESOLUTIONUNIT,
            wxIMAGE_OPTION_QUALITY,
            wxIMAGE_OPTION_MAX_WIDTH,
            wxIMAGE_OPTION_MAX_HEIGHT,
            wxIMAGE_OPTION_ORIGINAL_WIDTH,
            wxIMAGE_OPTION_ORIGINAL_HEIGHT,
            wxIMAGE_OPTION_GIF_COMMENT,
#ifdef wxIMAGE_OPTION_BMP_FORMAT
            wxIMAGE_OPTION_BMP_FORMAT,
#endif
#ifdef wxIMAGE_OPTION_CUR_HOTSPOT_X
            wxIMAGE_OPTION_CUR_HOTSPOT_X,
            wxIMAGE_OPTION_CUR_HOTSPOT_Y,
#endif
#ifdef wxIMAGE_OPTION_PNG_FORMAT
            wxIMAGE_OPTION_PNG_FORMAT,
            wxIMAGE_OPTION_PNG_BITDEPTH,
            wxIMAGE_OPTION_PNG_FILTER,
            wxIMAGE_OPTION_PNG_COMPRESSION_LEVEL,
            wxIMAGE_OPTION_PNG_COMPRESSION_MEM_LEVEL,
            wxIMAGE_OPTION_PNG_COMPRESSION_STRATEGY,
            wxIMAGE_OPTION_PNG_COMPRESSION_BUFFER_SIZE,
#endif
#ifdef wxIMAGE_OPTION_PNG_DESCRIPTION
            wxIMAGE_OPTION_PNG_DESCRIPTION,
#endif
#ifdef wxIMAGE_OPTION_TIFF_BITSPERSAMPLE
            wxIMAGE_OPTION_TIFF_BITSPERSAMPLE,
            wxIMAGE_OPTION_TIFF_SAMPLESPERPIXEL,
            wxIMAGE_OPTION_TIFF_COMPRESSION,
            wxIMAGE_OPTION_TIFF_PHOTOMETRIC,
            wxIMAGE_OPTION_TIFF_IMAGEDESCRIPTOR,
#endif
#ifdef wxIMAGE_OPTION_WEBP_QUALITY
            wxIMAGE_OPTION_WEBP_QUALITY,
            wxIMAGE_OPTION_WEBP_FORMAT,
#endif
        };

        for (const auto &key : kOptionKeys)
        {
            if (!img.HasOption(key))
                continue;
            info.Options.emplace(WxToStd(key), WxToStd(img.GetOption(key)));
        }
    }

    inline void WxImageLoadFileImpl(const std::filesystem::path &path, DiscreteImageRGBA_wxWidgets &img)
    {
        // Suppress wx GUI message boxes ("Unknown image data format", etc.) during load.
        wxLogNull quiet;
        const auto u8P = path.u8string();
        if (!img.GetContext().Raw().LoadFile(wxString::FromUTF8(reinterpret_cast<const char *>(u8P.c_str()), u8P.length())))
            throw CuImg_WxImageException(u8"[wxImage::LoadFile] return false");
        if (!img.GetContext().Raw().HasAlpha())
            img.GetContext().Raw().InitAlpha();
        FillLoadInfo(img.GetContext().Raw(), img.GetContext().GetInfo());
    }

    inline void WxImageSaveFileImpl(const std::filesystem::path &path, const DiscreteImageRGBA_wxWidgets &img)
    {
        wxLogNull quiet;
        const auto u8P = path.u8string();
        if (!img.GetContext().Raw().SaveFile(wxString::FromUTF8(reinterpret_cast<const char *>(u8P.c_str()), u8P.length())))
            throw CuImg_WxImageException(u8"[wxImage::SaveFile] return false");
    }
}
