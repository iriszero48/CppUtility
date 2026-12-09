#pragma once

/**
 * @file Context_QT.hpp
 * @brief Qt @c QImage 连续图像上下文（Gray/Gray16/RGB/BGR/RGBA/RGBA16）。
 * @par 启用宏
 * - @c CU_IMG_HAS_QT
 * @note 需 Qt Gui 模块；格式映射见 @c ToQtFormat 。行跨度用 @c bytesPerLine() 。
 * @note @c Format_RGBA64 与 @c CuRGBA16 在小端上按 R,G,B,A 的 @c uint16 布局对齐。
 */

#ifdef CU_IMG_HAS_QT
#include "IContext.hpp"

#include "../Assert/Assert.hpp"

#include <limits>

#include <QImage>

namespace CuImg
{
    namespace Detail::QT
    {
        template <typename T>
        struct ToQtFormat
        {
        };
        template <>
        struct ToQtFormat<CuGray>
        {
            static constexpr QImage::Format Format() { return QImage::Format::Format_Grayscale8; }
        };
        template <>
        struct ToQtFormat<CuGray16>
        {
            static constexpr QImage::Format Format() { return QImage::Format::Format_Grayscale16; }
        };
        template <>
        struct ToQtFormat<CuRGB>
        {
            static constexpr QImage::Format Format() { return QImage::Format::Format_RGB888; }
        };
        template <>
        struct ToQtFormat<CuBGR>
        {
            static constexpr QImage::Format Format() { return QImage::Format::Format_BGR888; }
        };
        template <>
        struct ToQtFormat<CuRGBA>
        {
            static constexpr QImage::Format Format() { return QImage::Format::Format_RGBA8888; }
        };
        template <>
        struct ToQtFormat<CuRGBA16>
        {
            static constexpr QImage::Format Format() { return QImage::Format::Format_RGBA64; }
        };
    }

    template <typename T>
    /** @brief 以 @c QImage 为底层的连续图像上下文。 */
    struct QtImageContext : IImageContext<QtImageContext<T>, T>, ICreateable<QtImageContext<T>>
    {
        struct LoadInfo
        {

        } Info{};

        struct SaveParam
        {

        } Param{};

        QImage Img{};

        QtImageContext() = default;
        QtImageContext(const QtImageContext &other) : Info(other.Info), Param(other.Param), Img(other.Img.copy()) {}
        QtImageContext &operator=(const QtImageContext &other)
        {
            if (this != &other)
            {
                Info = other.Info;
                Param = other.Param;
                Img = other.Img.copy();
            }
            return *this;
        }
        QtImageContext(QtImageContext &&) noexcept = default;
        QtImageContext &operator=(QtImageContext &&) noexcept = default;

        void Create(const size_t width, const size_t height)
        {
            CuAssert(width < std::numeric_limits<int>::max() && height < std::numeric_limits<int>::max());

            constexpr auto Format = Detail::QT::ToQtFormat<T>::Format();
            Img = QImage(width, height, Format);
        }

        [[nodiscard]] std::uint8_t *DataBytes() { return Img.bits(); }
        [[nodiscard]] const std::uint8_t *DataBytes() const { return Img.bits(); }
        [[nodiscard]] size_t Width() const { return Img.width(); }
        [[nodiscard]] size_t Height() const { return Img.height(); }
        [[nodiscard]] size_t Size() const { return Img.sizeInBytes(); }
        [[nodiscard]] size_t Count() const { return Width() * Height(); }
        [[nodiscard]] size_t Linesize() const { return Img.bytesPerLine(); }
        [[nodiscard]] bool Empty() const { return Img.isNull(); }

        [[nodiscard]] const QImage &Raw() const { return Img; }
        [[nodiscard]] QImage &Raw() { return Img; }

        [[nodiscard]] const LoadInfo &GetInfo() const { return Info; }
        [[nodiscard]] LoadInfo &GetInfo() { return Info; }
        [[nodiscard]] const SaveParam &GetParam() const { return Param; }
        [[nodiscard]] SaveParam &GetParam() { return Param; }
    };
}
#endif
