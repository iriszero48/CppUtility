#pragma once

/**
 * @file File_Utility.hpp
 * @brief 图像扩展名与 @c ImageType 位标志映射，以及 @c IsPNG / @c IsJPEG 等判定辅助。
 */

#include <string_view>
#include <bitset>
#include <assert.h>

#include "../Enum/Enum.hpp"

namespace CuImg
{
    /** @brief 图像容器/格式位标志（可按扩展名组合，如 RAW|DNG）。 */
    enum ImageType : uint64_t
    {
        Unknown = 0,           /**< 未知格式 */
        BMP = 1ULL << 0,       /**< BMP/DIB */
        JPEG = 1ULL << 1,      /**< JPEG */
        PNG = 1ULL << 2,       /**< PNG */
        TIFF = 1ULL << 3,      /**< TIFF */
        GIF = 1ULL << 4,       /**< GIF */
        ICO = 1ULL << 5,       /**< ICO/CUR */
        HDR = 1ULL << 6,       /**< Radiance HDR */
        TGA = 1ULL << 7,       /**< TGA */
        JPEG2000 = 1ULL << 8,  /**< JPEG 2000 */
        JPEG_XR = 1ULL << 9,   /**< JPEG XR */
        WMP = 1ULL << 10,      /**< HD Photo / WMP */
        DDS = 1ULL << 11,      /**< DirectDraw Surface */
        HEIF = 1ULL << 12,     /**< HEIF */
        DNG = 1ULL << 13,      /**< Adobe DNG */
        PSD = 1ULL << 14,      /**< Photoshop PSD */
        PIC = 1ULL << 15,      /**< PICT */
        PNM = 1ULL << 16,      /**< PNM 家族 */
        WEBP = 1ULL << 17,     /**< WebP */
        AVIF = 1ULL << 18,     /**< AVIF */
        XBM = 1ULL << 19,      /**< XBM */
        XPM = 1ULL << 20,      /**< XPM */
        PCX = 1ULL << 21,      /**< PCX */
        ANI = 1ULL << 22,      /**< 动画光标 ANI */
        IFF = 1ULL << 23,      /**< IFF */
        RAW = 1ULL << 24,      /**< 相机 RAW（含多种扩展名） */
        /** @brief 已知格式位掩码（bit0..bit24）。组合标志如 @c TIFF|RAW 必须落在此掩码内。 */
        ImageTypeMask = (1ULL << 25) - 1,
        ImageTypeMax = ImageTypeMask
    };

    namespace Detail
    {
        static auto ImageExtensions = []()
        {
            std::map<std::string, uint64_t, std::less<>> ret{};
#define CuImg__MakeExt(ext, type)            \
    {                                 \
        constexpr auto es = "." #ext; \
        assert(!ret.contains(es));    \
        ret[es] = ImageType::type;    \
    }

            CuImg__MakeExt(bmp, BMP);
            CuImg__MakeExt(dib, BMP);

            CuImg__MakeExt(jpg, JPEG);
            CuImg__MakeExt(jpeg, JPEG);
            CuImg__MakeExt(jpe, JPEG);
            CuImg__MakeExt(jif, JPEG);
            CuImg__MakeExt(jfif, JPEG);
            CuImg__MakeExt(jfi, JPEG);

            CuImg__MakeExt(png, PNG);

            CuImg__MakeExt(tif, TIFF | RAW);
            CuImg__MakeExt(tiff, TIFF);

            CuImg__MakeExt(gif, GIF);

            CuImg__MakeExt(ico, ICO);
            CuImg__MakeExt(cur, ICO);

            CuImg__MakeExt(hdr, HDR);

            CuImg__MakeExt(tga, TGA);
            CuImg__MakeExt(icb, TGA);
            CuImg__MakeExt(vda, TGA);
            CuImg__MakeExt(vst, TGA);

            CuImg__MakeExt(jp2, JPEG2000);
            CuImg__MakeExt(j2k, JPEG2000);
            CuImg__MakeExt(jpf, JPEG2000);
            CuImg__MakeExt(jpm, JPEG2000);
            CuImg__MakeExt(jpg2, JPEG2000);
            CuImg__MakeExt(j2c, JPEG2000);
            CuImg__MakeExt(jpc, JPEG2000);
            CuImg__MakeExt(jpx, JPEG2000);
            CuImg__MakeExt(mj2, JPEG2000);

            CuImg__MakeExt(jxr, JPEG_XR);

            CuImg__MakeExt(hdp, WMP);
            CuImg__MakeExt(wdp, WMP);

            CuImg__MakeExt(dds, DDS);

            CuImg__MakeExt(heif, HEIF);
            CuImg__MakeExt(heifs, HEIF);

            CuImg__MakeExt(dng, DNG | RAW);

            CuImg__MakeExt(psd, PSD);
            CuImg__MakeExt(psb, PSD);

            CuImg__MakeExt(pic, PIC);
            CuImg__MakeExt(pict, PIC);
            CuImg__MakeExt(pct, PIC);

            CuImg__MakeExt(ppm, PNM);
            CuImg__MakeExt(pgm, PNM);
            CuImg__MakeExt(pbm, PNM);

            CuImg__MakeExt(webp, WEBP);

            CuImg__MakeExt(avif, AVIF);

            CuImg__MakeExt(xbm, XBM);

            CuImg__MakeExt(xpm, XPM);

            CuImg__MakeExt(pcx, PCX);

            CuImg__MakeExt(ani, ANI);

            CuImg__MakeExt(iff, IFF);

            CuImg__MakeExt(3fr, RAW);
            CuImg__MakeExt(ari, RAW);
            CuImg__MakeExt(arw, RAW);
            CuImg__MakeExt(bay, RAW);
            CuImg__MakeExt(braw, RAW);
            CuImg__MakeExt(crw, RAW);
            CuImg__MakeExt(cr2, RAW);
            CuImg__MakeExt(cr3, RAW);
            CuImg__MakeExt(cap, RAW);
            CuImg__MakeExt(data, RAW);
            CuImg__MakeExt(dcs, RAW);
            CuImg__MakeExt(dcr, RAW);
            CuImg__MakeExt(drf, RAW);
            CuImg__MakeExt(eip, RAW);
            CuImg__MakeExt(erf, RAW);
            CuImg__MakeExt(fff, RAW);
            CuImg__MakeExt(gpr, RAW);
            CuImg__MakeExt(iiq, RAW);
            CuImg__MakeExt(k25, RAW);
            CuImg__MakeExt(kdc, RAW);
            CuImg__MakeExt(mdc, RAW);
            CuImg__MakeExt(mef, RAW);
            CuImg__MakeExt(mos, RAW);
            CuImg__MakeExt(mrw, RAW);
            CuImg__MakeExt(nef, RAW);
            CuImg__MakeExt(nrw, RAW);
            CuImg__MakeExt(obm, RAW);
            CuImg__MakeExt(orf, RAW);
            CuImg__MakeExt(pef, RAW);
            CuImg__MakeExt(ptx, RAW);
            CuImg__MakeExt(pxn, RAW);
            CuImg__MakeExt(r3d, RAW);
            CuImg__MakeExt(raf, RAW);
            CuImg__MakeExt(raw, RAW);
            CuImg__MakeExt(rwl, RAW);
            CuImg__MakeExt(rw2, RAW);
            CuImg__MakeExt(rwz, RAW);
            CuImg__MakeExt(sr2, RAW);
            CuImg__MakeExt(srf, RAW);
            CuImg__MakeExt(srw, RAW);
            CuImg__MakeExt(x3f, RAW);

            return ret;
        }();
    }

    /**
     * @brief 小写扩展名（含前导点）到 @c ImageType 位组合的映射表。
     * @return 只读映射（如 @c ".png" → @c PNG ）
     */
    inline const auto &GetImageExtensions()
    {
        return Detail::ImageExtensions;
    }

    /**
     * @brief 根据小写扩展名猜测格式位掩码（可多 bit 组合）。
     * @param[in] lowerExt 扩展名，如 @c ".jpg"
     * @return 位或后的 @c ImageType 值；未知为 @c Unknown
     */
    inline uint64_t GuessType(const std::string_view &lowerExt)
    {
        const auto it = GetImageExtensions().find(lowerExt);
        const auto val = it != GetImageExtensions().end() ? it->second : Unknown;
        assert((val & ~static_cast<uint64_t>(ImageTypeMask)) == 0);
        return val;
    }

    /**
     * @brief 将位掩码拆成单一 @c ImageType 枚举列表。
     * @param[in] lowerExt 小写扩展名
     * @return 所有置位格式；未知扩展名为空向量
     */
    inline std::vector<ImageType> GuessTypes(const std::string_view &lowerExt)
    {
        std::vector<ImageType> res{};
        const auto ts = GuessType(lowerExt);
        if (ts == Unknown)
            return res;

        for (size_t i = 0; i < 64; ++i)
        {
            if (const auto b = ts & (1ULL << i); b)
            {
                res.push_back((ImageType)b);
            }
        }

        return res;
    }

    /**
     * @brief 返回扩展名对应的「首个」置位格式（优先级按最低 bit）。
     * @param[in] lowerExt 小写扩展名
     * @return 单一 @c ImageType 或 @c Unknown
     */
    inline ImageType GuessAType(const std::string_view &lowerExt)
    {
        if (const auto ts = GuessType(lowerExt); ts != Unknown)
        {
            for (size_t i = 0; i < 64; ++i)
            {
                if (const auto b = ts & (1ULL << i); b)
                {
                    return (ImageType)b;
                }
            }
        }

        return Unknown;
    }

/** @def CuImg__MakeTypeQ
 *  @brief 定义 @c Is##type(lowerExt) ：扩展名是否匹配指定格式位。
 *  @hideinitializer
 */
#define CuImg__MakeTypeQ(type)                                    \
    /** @brief 扩展名是否属于 @c ImageType::type 。 */                    \
    inline bool Is##type(const std::string_view &lowerExt) \
    {                                                      \
        return GuessType(lowerExt) & ImageType::type;      \
    }

    CuImg__MakeTypeQ(BMP);
    CuImg__MakeTypeQ(JPEG);
    CuImg__MakeTypeQ(PNG);
    CuImg__MakeTypeQ(TIFF);
    CuImg__MakeTypeQ(GIF);
    CuImg__MakeTypeQ(ICO);
    CuImg__MakeTypeQ(HDR);
    CuImg__MakeTypeQ(TGA);
    CuImg__MakeTypeQ(JPEG2000);
    CuImg__MakeTypeQ(JPEG_XR);
    CuImg__MakeTypeQ(WMP);
    CuImg__MakeTypeQ(DDS);
    CuImg__MakeTypeQ(HEIF);
    CuImg__MakeTypeQ(DNG);
    CuImg__MakeTypeQ(PSD);
    CuImg__MakeTypeQ(PIC);
    CuImg__MakeTypeQ(PNM);
    CuImg__MakeTypeQ(WEBP);
    CuImg__MakeTypeQ(AVIF);
    CuImg__MakeTypeQ(XBM);
    CuImg__MakeTypeQ(XPM);
    CuImg__MakeTypeQ(PCX);
    CuImg__MakeTypeQ(ANI);
    CuImg__MakeTypeQ(IFF);
    CuImg__MakeTypeQ(RAW);

};
