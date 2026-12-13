#pragma once

/**
 * @file Context_wxWidgets.hpp
 * @brief wxWidgets @c wxImage 离散 RGBA 上下文。
 * @par 启用宏
 * - @c CU_IMG_HAS_WXWIDGETS
 * @note 默认通过 @c std::call_once 调用 @c wxInitAllImageHandlers ；可用 @c Config::DoNotInit 跳过。
 */

#ifdef CU_IMG_HAS_WXWIDGETS

#include "IContext.hpp"
#include "Color.hpp"

#include "wx/image.h"

#include "../Assert/Assert.hpp"
#include "../Utility/Utility.hpp"

#include <map>
#include <mutex>
#include <string>

namespace CuImg
{
	namespace Detail::WxImage
	{
        static std::once_flag InitFlag{};

        /** @brief wx 图像处理器初始化配置。 */
        struct Config
        {
	        bool DoNotInit = false; /**< 为 true 时不自动 InitAllImageHandlers */
        };

        template <bool C = true>
        struct Ptr
        {
            using Value = const uint8_t *;
        };

        template <>
        struct Ptr<false>
        {
            using Value = uint8_t *;
        };
	}

    /** @brief wxImage 离散 RGBA 上下文。 */
    struct WxImageDiscreteContext : IDiscreteImageContext<WxImageDiscreteContext, CuRGBA>, ICreateable<WxImageDiscreteContext>
    {
        struct LoadInfo
        {
            int Width = 0;
            int Height = 0;
            bool IsOk = false;
            bool HasAlpha = false;
            bool HasMask = false;
            int MaskR = 0;
            int MaskG = 0;
            int MaskB = 0;
            int Type = 0; // wxBitmapType
            std::map<std::string, std::string> Options{};
        } Info{};

        struct SaveParam
        {

        } Param{};

        wxImage Img{};

        inline static Detail::WxImage::Config InitConfig{};

        static void Init()
        {
            std::call_once(Detail::WxImage::InitFlag, []() { if (!InitConfig.DoNotInit) wxInitAllImageHandlers(); });
        }

        WxImageDiscreteContext()
        {
            Init();
        }

        WxImageDiscreteContext(const WxImageDiscreteContext &other) : Info(other.Info), Param(other.Param)
        {
            Init();
            Img = other.Img.Copy();
        }

        WxImageDiscreteContext &operator=(const WxImageDiscreteContext &other)
        {
            if (this != &other)
            {
                Info = other.Info;
                Param = other.Param;
                Img = other.Img.Copy();
            }
            return *this;
        }

        WxImageDiscreteContext(WxImageDiscreteContext &&) noexcept = default;
        WxImageDiscreteContext &operator=(WxImageDiscreteContext &&) noexcept = default;

        template <bool Const = false>
        class iterator
        {
            constexpr static size_t nop()
            {
                return ~0ULL;
            }

            struct Context
            {
                typename Detail::WxImage::Ptr<Const>::Value Rgb = nullptr;
                typename Detail::WxImage::Ptr<Const>::Value A = nullptr;
                size_t Count = 0;
                size_t Idx = nop();
            } ctx_;

            struct Proxy
            {
                typename Detail::WxImage::Ptr<Const>::Value Rgb = nullptr;
                typename Detail::WxImage::Ptr<Const>::Value a = nullptr;

                Proxy &operator=(const CuRGBA &pix)
                {
                    Rgb[0] = pix.R;
                    Rgb[1] = pix.G;
                    Rgb[2] = pix.B;
                    a[0] = pix.A;
                    return *this;
                }

                operator CuRGBA() const
                {
                    return {
                        Rgb[0],
                        Rgb[1],
                        Rgb[2],
                        a[0]};
                }
            };

        public:
            using iterator_category = std::random_access_iterator_tag;
            using value_type = CuRGBOpacity16;
            using difference_type = std::int64_t;
            using pointer = const CuRGBOpacity16 *;
            using reference = Proxy;

            iterator() {}

            iterator(wxImage &img)
            {
                if (img.IsOk())
                {
                    ctx_.Rgb = img.GetData();
                    ctx_.A = img.GetAlpha();
                    ctx_.Count = img.GetWidth() * img.GetHeight();
                    ctx_.Idx = 0;
                }
            }

            iterator &operator++()
            {
                ++ctx_.Idx;
                if (ctx_.Idx >= ctx_.Count)
                    ctx_.Idx = nop();
                return *this;
            }

            bool operator==(iterator other) const { return ctx_.Idx == other.ctx_.Idx; }
            bool operator!=(iterator other) const { return !(*this == other); }
            // bool operator<(iterator other) const { return idx < other.idx; }

            reference operator*() { return Proxy{ctx_.Rgb + ctx_.Idx * 3, ctx_.A + ctx_.Idx}; }
        };

        void Create(const size_t width, const size_t height)
        {
            CuAssert(width <= std::numeric_limits<int>::max() && height <= std::numeric_limits<int>::max());

            Img = {};
            Img.Create(static_cast<int>(width), static_cast<int>(height));
            Img.InitAlpha();
        }

        [[nodiscard]] size_t Width() const { return Empty() ? 0 : Img.GetWidth(); }
        [[nodiscard]] size_t Height() const { return Empty() ? 0 : Img.GetHeight(); }
        [[nodiscard]] size_t Count() const { return Empty() ? 0 : Img.GetWidth() * Img.GetHeight(); }
        [[nodiscard]] bool Empty() const { return !Img.Ok(); }

        [[nodiscard]] const wxImage &Raw() const { return Img; }
        [[nodiscard]] wxImage &Raw() { return Img; }

        [[nodiscard]] const LoadInfo &GetInfo() const { return Info; }
        [[nodiscard]] LoadInfo &GetInfo() { return Info; }
        [[nodiscard]] const SaveParam &GetParam() const { return Param; }
        [[nodiscard]] SaveParam &GetParam() { return Param; }

        [[nodiscard]] iterator<false> begin() { return {Img}; }
        [[nodiscard]] iterator<true> begin() const { return {const_cast<wxImage &>(Img)}; }
        [[nodiscard]] iterator<false> end() { return {}; }
        [[nodiscard]] iterator<true> end() const { return {}; }

        [[nodiscard]] CuRGBA At(const size_t row, const size_t col) const
        {
            CuAssert(row < Height() && col < Width());

            const auto *rgb = Img.GetData() + row * Width() * 3 * 1 + col * 3 * 1;
            return {
                rgb[0],
                rgb[1],
                rgb[2],
                Img.GetAlpha()[row * Width() * 1 * 1 + col * 1 * 1]};
        }

        decltype(auto) Set(const size_t row, const size_t col, const CuRGBA &pix)
        {
            CuAssert(row < Height() && col < Width());

            auto *rgb = Img.GetData() + row * Width() * 3 * 1 + col * 3 * 1;
            auto *a = Img.GetAlpha() + row * Width() * 1 * 1 + col * 1 * 1;
            rgb[0] = pix.R;
            rgb[1] = pix.G;
            rgb[2] = pix.B;
            a[0] = pix.A;
            return *this;
        }
    };
}
#endif