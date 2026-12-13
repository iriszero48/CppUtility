#pragma once

/**
 * @file Context_QT.hpp
 * @brief Qt @c QImage 连续图像上下文（单帧 / 多帧 / 子图）。
 * @par 启用宏
 * - @c CU_IMG_HAS_QT
 * @note 需 Qt Gui 模块；格式映射见 @c ToQtFormat 。行跨度用 @c bytesPerLine() 。
 * @note @c Format_RGBA64 与 @c CuRGBA16 在小端上按 R,G,B,A 的 @c uint16 布局对齐。
 * @note QImage 为隐式共享（COW），bits() 会 detach；多帧/子图用 shared_ptr<QImage> 做真共享。
 */

#ifdef CU_IMG_HAS_QT
#include "IContext.hpp"
#include "Exception.hpp"

#include "../Assert/Assert.hpp"

#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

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

    /** @brief Qt 加载侧可读信息（QImageReader / QImage 公开 API）。 */
    struct QtLoadInfo
    {
        std::string Format{};
        std::map<std::string, std::string> Text{};
        bool SupportsAnimation = false;
        int ImageCount = 0;
        int LoopCount = 0;
        std::vector<int> FrameDelaysMs{};
        std::optional<int> SizeW{};
        std::optional<int> SizeH{};
        std::optional<std::string> SubType{};
        std::optional<int> ImageFormat{};
        std::optional<int> Transformation{};
        bool AutoTransform = false;
    };

    struct QtSaveParam
    {
    };

    template <typename T>
    struct QtShared
    {
        using LoadInfo = QtLoadInfo;
        using SaveParam = QtSaveParam;
        LoadInfo Info{};
        SaveParam Param{};
    };

    template <typename T>
    /** @brief 以 @c QImage 为底层的连续图像上下文（单帧拥有）。 */
    struct QtImageContext : IImageContext<QtImageContext<T>, T>, ICreateable<QtImageContext<T>>
    {
        using LoadInfo = QtLoadInfo;
        using SaveParam = QtSaveParam;

        LoadInfo Info{};
        SaveParam Param{};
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
            Img = QImage(static_cast<int>(width), static_cast<int>(height), Format);
        }

        [[nodiscard]] std::uint8_t *DataBytes() { return Img.bits(); }
        [[nodiscard]] const std::uint8_t *DataBytes() const { return Img.constBits(); }
        [[nodiscard]] size_t Width() const { return static_cast<size_t>(Img.width()); }
        [[nodiscard]] size_t Height() const { return static_cast<size_t>(Img.height()); }
        [[nodiscard]] size_t Size() const { return static_cast<size_t>(Img.sizeInBytes()); }
        [[nodiscard]] size_t Count() const { return Width() * Height(); }
        [[nodiscard]] size_t Linesize() const { return static_cast<size_t>(Img.bytesPerLine()); }
        [[nodiscard]] bool Empty() const { return Img.isNull(); }

        [[nodiscard]] const QImage &Raw() const { return Img; }
        [[nodiscard]] QImage &Raw() { return Img; }

        [[nodiscard]] const LoadInfo &GetInfo() const { return Info; }
        [[nodiscard]] LoadInfo &GetInfo() { return Info; }
        [[nodiscard]] const SaveParam &GetParam() const { return Param; }
        [[nodiscard]] SaveParam &GetParam() { return Param; }
    };

    template <typename T>
    /** @brief Qt 多帧中的单帧视图（非 ICreateable）；与 Multi 共享同一 shared_ptr<QImage>。 */
    struct QtSubContext : IImageContext<QtSubContext<T>, T>
    {
        using LoadInfo = QtLoadInfo;
        using SaveParam = QtSaveParam;

        std::shared_ptr<QImage> Img{};
        std::shared_ptr<QtShared<T>> shared{};

        void EnsureShared()
        {
            if (!shared)
                shared = std::make_shared<QtShared<T>>();
        }

        [[nodiscard]] std::uint8_t *DataBytes() { return Img ? Img->bits() : nullptr; }
        [[nodiscard]] const std::uint8_t *DataBytes() const { return Img ? Img->constBits() : nullptr; }
        [[nodiscard]] size_t Width() const { return Img ? static_cast<size_t>(Img->width()) : 0; }
        [[nodiscard]] size_t Height() const { return Img ? static_cast<size_t>(Img->height()) : 0; }
        [[nodiscard]] size_t Size() const { return Img ? static_cast<size_t>(Img->sizeInBytes()) : 0; }
        [[nodiscard]] size_t Count() const { return Width() * Height(); }
        [[nodiscard]] size_t Linesize() const { return Img ? static_cast<size_t>(Img->bytesPerLine()) : 0; }
        [[nodiscard]] bool Empty() const { return !Img || Img->isNull(); }

        [[nodiscard]] std::shared_ptr<QImage> &Raw() { return Img; }
        [[nodiscard]] const std::shared_ptr<QImage> &Raw() const { return Img; }

        [[nodiscard]] const LoadInfo &GetInfo() const
        {
            const_cast<QtSubContext *>(this)->EnsureShared();
            return shared->Info;
        }
        [[nodiscard]] LoadInfo &GetInfo()
        {
            EnsureShared();
            return shared->Info;
        }
        [[nodiscard]] const SaveParam &GetParam() const
        {
            const_cast<QtSubContext *>(this)->EnsureShared();
            return shared->Param;
        }
        [[nodiscard]] SaveParam &GetParam()
        {
            EnsureShared();
            return shared->Param;
        }
    };

    template <typename T>
    /** @brief Qt 多帧容器（QImageReader 抽帧）。 */
    struct MultiQtContext : IMultiImageContext<MultiQtContext<T>, QtSubContext<T>>, IMultiCreateable<MultiQtContext<T>>
    {
        using LoadInfo = QtLoadInfo;
        using SaveParam = QtSaveParam;

        std::vector<std::shared_ptr<QImage>> Images{};
        std::shared_ptr<QtShared<T>> shared = std::make_shared<QtShared<T>>();

        MultiQtContext() = default;
        MultiQtContext(const MultiQtContext &other) { copyFrom(other); }
        MultiQtContext &operator=(const MultiQtContext &other)
        {
            if (this != &other)
                copyFrom(other);
            return *this;
        }
        MultiQtContext(MultiQtContext &&) noexcept = default;
        MultiQtContext &operator=(MultiQtContext &&) noexcept = default;

        void EnsureShared()
        {
            if (!shared)
                shared = std::make_shared<QtShared<T>>();
        }

        void Create(const size_t n, const size_t width, const size_t height)
        {
            CuAssert(width < std::numeric_limits<int>::max() && height < std::numeric_limits<int>::max());
            EnsureShared();
            constexpr auto Format = Detail::QT::ToQtFormat<T>::Format();
            Images.clear();
            Images.reserve(n);
            for (size_t i = 0; i < n; ++i)
                Images.push_back(std::make_shared<QImage>(static_cast<int>(width), static_cast<int>(height), Format));
        }

        [[nodiscard]] size_t Size() const { return Images.size(); }
        [[nodiscard]] bool Empty() const { return Images.empty(); }

        [[nodiscard]] const std::vector<std::shared_ptr<QImage>> &Raw() const { return Images; }
        [[nodiscard]] std::vector<std::shared_ptr<QImage>> &Raw() { return Images; }

        [[nodiscard]] const LoadInfo &GetInfo() const
        {
            const_cast<MultiQtContext *>(this)->EnsureShared();
            return shared->Info;
        }
        [[nodiscard]] LoadInfo &GetInfo()
        {
            EnsureShared();
            return shared->Info;
        }
        [[nodiscard]] const SaveParam &GetParam() const
        {
            const_cast<MultiQtContext *>(this)->EnsureShared();
            return shared->Param;
        }
        [[nodiscard]] SaveParam &GetParam()
        {
            EnsureShared();
            return shared->Param;
        }

        [[nodiscard]] QtSubContext<T> At(const size_t index)
        {
            if (index >= Images.size())
                throw CuImg_StdException(u8"MultiQtContext index out of range");
            EnsureShared();
            QtSubContext<T> sub{};
            sub.Img = Images[index];
            sub.shared = shared;
            return sub;
        }
        [[nodiscard]] QtSubContext<T> At(const size_t index) const
        {
            return const_cast<MultiQtContext *>(this)->At(index);
        }

    private:
        void copyFrom(const MultiQtContext &other)
        {
            shared = other.shared ? std::make_shared<QtShared<T>>(*other.shared) : std::make_shared<QtShared<T>>();
            Images.clear();
            Images.reserve(other.Images.size());
            for (const auto &src : other.Images)
            {
                if (src)
                    Images.push_back(std::make_shared<QImage>(src->copy()));
                else
                    Images.push_back(nullptr);
            }
        }
    };
}
#endif
