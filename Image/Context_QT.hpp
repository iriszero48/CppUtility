#pragma once

/**
 * @file Context_QT.hpp
 * @brief Qt @c QImage 连续图像上下文（单帧 / 多帧 / 子图）。
 * @par 启用宏
 * - @c CU_IMG_HAS_QT
 * @note 需 Qt Gui 模块；格式映射见 @c ToQtFormat 。行跨度用 @c bytesPerLine() 。
 * @note @c Format_RGBA64 与 @c CuRGBA16 在小端上按 R,G,B,A 的 @c uint16 布局对齐。
 * @note QImage 为隐式共享（COW），bits() 会 detach。
 */

#ifdef CU_IMG_HAS_QT
#include "IContext.hpp"
#include "ImageView.hpp"
#include "Exception.hpp"

#include "../Assert/Assert.hpp"

#include <cstring>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include <QImage>
#include <QTransform>

// Qt keywords collide with oneTBB profiling APIs when Parallel is included later.
#ifdef emit
#undef emit
#endif

namespace CuImg
{
    /** @brief Qt @c QImage::scaled 选项。 */
    struct QtResizeOptions
    {
        Qt::AspectRatioMode AspectRatioMode = Qt::IgnoreAspectRatio; /**< [in] 缩放时是否保持纵横比 */
        Qt::TransformationMode TransformMode = Qt::SmoothTransformation; /**< [in] 平滑或快速变换 */
    };

    /** @brief Qt Crop 选项（预留）。 */
    struct QtCropOptions
    {
    };

    /** @brief Qt Flip 选项（预留）。 */
    struct QtFlipOptions
    {
    };

    /** @brief Qt Rotate90 选项（预留）。 */
    struct QtRotate90Options
    {
    };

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
        std::string Format{};                           /**< [out] 容器格式名 */
        std::map<std::string, std::string> Text{};      /**< [out] 元数据键值 */
        bool SupportsAnimation = false;                 /**< [out] 是否支持动画 */
        int ImageCount = 0;                             /**< [out] 帧数 */
        int LoopCount = 0;                              /**< [out] 循环次数 */
        std::vector<int> FrameDelaysMs{};               /**< [out] 各帧延时（毫秒） */
        std::optional<int> SizeW{};                     /**< [out] 头信息宽度 */
        std::optional<int> SizeH{};                     /**< [out] 头信息高度 */
        std::optional<std::string> SubType{};           /**< [out] 子类型 */
        std::optional<int> ImageFormat{};               /**< [out] Qt 图像格式枚举值 */
        std::optional<int> Transformation{};            /**< [out] 变换标志 */
        bool AutoTransform = false;                     /**< [inout] 是否自动应用 EXIF 方向 */
    };

    /** @brief Qt 保存参数占位（具体选项在 File 实现中）。 */
    struct QtSaveParam
    {
    };

    template <typename T>
    /** @brief 以 @c QImage 为底层的连续图像上下文（单帧拥有）。 */
    struct QtImageContext : IImageContext<QtImageContext<T>, T>,
                            ICreateable<QtImageContext<T>>,
                            ICreateReferenceable<QtImageContext<T>>,
                            IResizeable<QtImageContext<T>>,
                            ICroppable<QtImageContext<T>>,
                            IFlippable<QtImageContext<T>>,
                            IRotate90able<QtImageContext<T>>
    {
        using LoadInfo = QtLoadInfo; /**< 加载信息类型 */
        using SaveParam = QtSaveParam; /**< 保存参数类型 */

        LoadInfo Info{}; /**< [inout] Qt 加载元数据 */
        SaveParam Param{}; /**< [inout] Qt 保存参数 */
        QImage Img{}; /**< [inout] 拥有型 @c QImage */

        /** @brief 默认构造空上下文。 */
        QtImageContext() = default;
        /** @brief 深拷贝 @c QImage 。 @param[in] other 源上下文 */
        QtImageContext(const QtImageContext &other) : Info(other.Info), Param(other.Param), Img(other.Img.copy()) {}
        /** @brief 深拷贝赋值。 @param[in] other 源上下文 @return *this */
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
        /** @brief 移动构造。 */
        QtImageContext(QtImageContext &&) noexcept = default;
        /** @brief 移动赋值。 @return *this */
        QtImageContext &operator=(QtImageContext &&) noexcept = default;

        /**
         * @brief 创建空白 @c QImage 。
         * @param[in] width 宽度
         * @param[in] height 高度
         */
		void Create(const size_t width, const size_t height)
		{
			CuAssert(width < std::numeric_limits<int>::max() && height < std::numeric_limits<int>::max());

			constexpr auto Format = Detail::QT::ToQtFormat<T>::Format();
			Img = QImage(static_cast<int>(width), static_cast<int>(height), Format);
		}

		/**
		 * @brief 绑定外部缓冲为非拥有 @c QImage 视图。
		 * @param[in] data 像素区
		 * @param[in] width 宽度
		 * @param[in] height 高度
		 * @param[in] linesize 行字节跨度
		 */
		void Create(std::uint8_t *data, const size_t width, const size_t height, const size_t linesize)
		{
			CuAssert(width < std::numeric_limits<int>::max() && height < std::numeric_limits<int>::max());
			constexpr auto Format = Detail::QT::ToQtFormat<T>::Format();
			Img = QImage(data, static_cast<int>(width), static_cast<int>(height), static_cast<int>(linesize), Format);
		}

		/** @brief 像素区起始字节指针。 @return 见 @brief 。 */
		[[nodiscard]] std::uint8_t *DataBytes() { return Img.bits(); }
        /** @brief 像素区起始字节指针。 @return 见 @brief 。 */
        [[nodiscard]] const std::uint8_t *DataBytes() const { return Img.constBits(); }
        /** @brief 图像宽度（像素）。 @return 见 @brief 。 */
        [[nodiscard]] size_t Width() const { return static_cast<size_t>(Img.width()); }
        /** @brief 图像高度（像素）。 @return 见 @brief 。 */
        [[nodiscard]] size_t Height() const { return static_cast<size_t>(Img.height()); }
        /** @brief 像素区总字节数。 @return 见 @brief 。 */
        [[nodiscard]] size_t Size() const { return static_cast<size_t>(Img.sizeInBytes()); }
        /** @brief 像素总数。 @return 见 @brief 。 */
        [[nodiscard]] size_t Count() const { return Width() * Height(); }
        /** @brief 单行字节跨度。 @return 见 @brief 。 */
        [[nodiscard]] size_t Linesize() const { return static_cast<size_t>(Img.bytesPerLine()); }
        /** @brief 是否无有效图像数据。 @return 见 @brief 。 */
        [[nodiscard]] bool Empty() const { return Img.isNull(); }

        /** @brief 后端原生对象。 @return 见 @brief 。 */
        [[nodiscard]] const QImage &Raw() const { return Img; }
        /** @brief 后端原生对象。 @return 见 @brief 。 */
        [[nodiscard]] QImage &Raw() { return Img; }

        /** @brief 加载侧信息。 @return 见 @brief 。 */
        [[nodiscard]] const LoadInfo &GetInfo() const { return Info; }
        /** @brief 加载侧信息。 @return 见 @brief 。 */
        [[nodiscard]] LoadInfo &GetInfo() { return Info; }
        /** @brief 保存参数。 @return 见 @brief 。 */
        [[nodiscard]] const SaveParam &GetParam() const { return Param; }
        /** @brief 保存参数。 @return 见 @brief 。 */
        [[nodiscard]] SaveParam &GetParam() { return Param; }

        /** @brief 以 @c *this 为源缩放到 @p w×@p h ，返回新上下文（默认选项；不修改 @c *this ）。 @param[in] w 目标宽度 @param[in] h 目标高度 @return 新 @c QtImageContext */
        [[nodiscard]] QtImageContext Resize(const size_t w, const size_t h) const
        {
            return Resize(w, h, QtResizeOptions{});
        }
        /**
         * @brief 以 @c *this 为源缩放，返回新上下文（不修改 @c *this ）。
         * @param[in] w 目标宽度
         * @param[in] h 目标高度
         * @param[in] opt @c QImage::scaled 选项
         * @return 新 @c QtImageContext
         */
        [[nodiscard]] QtImageContext Resize(const size_t w, const size_t h, const QtResizeOptions &opt) const
        {
            QtImageContext out{};
            Resize(out, w, h, opt);
            return out;
        }
        /** @brief 原地缩放 @c *this （源即自身，默认选项）。 @param[in] w 目标宽度 @param[in] h 目标高度 */
        void ResizeInplace(const size_t w, const size_t h) { ResizeInplace(w, h, QtResizeOptions{}); }
        /** @brief 原地缩放 @c *this （源即自身）。 @param[in] w 目标宽度 @param[in] h 目标高度 @param[in] opt 缩放选项 */
        void ResizeInplace(const size_t w, const size_t h, const QtResizeOptions &opt)
        {
            QtImageContext tmp{};
            Resize(tmp, w, h, opt);
            *this = std::move(tmp);
        }
        /** @brief 以 @c *this 为源缩放写入 @p dest （默认选项；不修改 @c *this ）。 @tparam DestCtx 可写目标上下文 */
        template <typename DestCtx>
        void Resize(DestCtx &dest, const size_t w, const size_t h) const
        {
            Resize(dest, w, h, QtResizeOptions{});
        }
        /**
         * @brief 以 @c *this 为源缩放写入 @p dest （不修改 @c *this ）。
         * @tparam DestCtx 可写连续缓冲或 @c QtImageContext
         * @param[out] dest 输出上下文
         * @param[in] w 目标宽度
         * @param[in] h 目标高度
         * @param[in] opt 缩放选项
         */
        template <typename DestCtx>
        void Resize(DestCtx &dest, const size_t w, const size_t h, const QtResizeOptions &opt) const
        {
            if (w == 0 || h == 0)
                throw CuImg_QtException(u8"QtImageContext::Resize: zero size");
            if constexpr (std::is_same_v<DestCtx, QtImageContext>)
                dest.Img = wrapSrc(*this).scaled(static_cast<int>(w), static_cast<int>(h), opt.AspectRatioMode,
                                                  opt.TransformMode);
            else
            {
                static_assert(Createable<DestCtx> && ContinuousBufferContext<DestCtx>,
                              "QtImageContext::Resize dest must be Createable continuous context");
                assignQImage(dest, w, h,
                             wrapSrc(*this).scaled(static_cast<int>(w), static_cast<int>(h), opt.AspectRatioMode,
                                                   opt.TransformMode));
            }
        }
        /**
         * @brief 以 @p src 为源缩放写入 @c *this 。
         * @tparam SrcCtx 连续缓冲源上下文
         * @param[in] src 源图像
         * @param[in] w 目标宽度
         * @param[in] h 目标高度
         * @param[in] opt 缩放选项
         */
        template <typename SrcCtx>
            requires ContinuousBufferContext<SrcCtx>
        void ResizeInplace(const SrcCtx &src, const size_t w, const size_t h, const QtResizeOptions &opt = {})
        {
            if (w == 0 || h == 0)
                throw CuImg_QtException(u8"QtImageContext::Resize: zero size");
            Img = wrapSrc(src).scaled(static_cast<int>(w), static_cast<int>(h), opt.AspectRatioMode, opt.TransformMode);
        }

        /** @brief 以 @c *this 为源裁剪 ROI，返回新上下文（默认选项；不修改 @c *this ）。 @return 新 @c QtImageContext */
        [[nodiscard]] QtImageContext Crop(const size_t x, const size_t y, const size_t w, const size_t h) const
        {
            return Crop(x, y, w, h, QtCropOptions{});
        }
        /** @brief 以 @c *this 为源裁剪 ROI，返回新上下文（不修改 @c *this ）。 @return 新 @c QtImageContext */
        [[nodiscard]] QtImageContext Crop(const size_t x, const size_t y, const size_t w, const size_t h,
                                          const QtCropOptions &opt) const
        {
            QtImageContext out{};
            Crop(out, x, y, w, h, opt);
            return out;
        }
        /** @brief 原地裁剪 @c *this （源即自身，默认选项）。 */
        void CropInplace(const size_t x, const size_t y, const size_t w, const size_t h)
        {
            CropInplace(x, y, w, h, QtCropOptions{});
        }
        /** @brief 原地裁剪 @c *this （源即自身）。 @param[in] opt 预留选项 */
        void CropInplace(const size_t x, const size_t y, const size_t w, const size_t h, const QtCropOptions &opt)
        {
            QtImageContext tmp{};
            Crop(tmp, x, y, w, h, opt);
            *this = std::move(tmp);
        }
        /** @brief 以 @c *this 为源裁剪写入 @p dest （默认选项；不修改 @c *this ）。 */
        template <typename DestCtx>
        void Crop(DestCtx &dest, const size_t x, const size_t y, const size_t w, const size_t h) const
        {
            Crop(dest, x, y, w, h, QtCropOptions{});
        }
        /**
         * @brief 以 @c *this 为源裁剪 ROI 写入 @p dest （不修改 @c *this ）。
         * @tparam DestCtx 可写目标上下文
         * @param[out] dest 输出上下文
         * @param[in] x 左上角列
         * @param[in] y 左上角行
         * @param[in] w 区域宽
         * @param[in] h 区域高
         */
        template <typename DestCtx>
        void Crop(DestCtx &dest, const size_t x, const size_t y, const size_t w, const size_t h,
                  const QtCropOptions &) const
        {
            if (w == 0 || h == 0 || x + w > Width() || y + h > Height())
                throw CuImg_QtException(u8"QtImageContext::Crop: ROI out of range");
            if constexpr (std::is_same_v<DestCtx, QtImageContext>)
                dest.Img = wrapSrc(*this).copy(static_cast<int>(x), static_cast<int>(y), static_cast<int>(w),
                                               static_cast<int>(h));
            else
            {
                static_assert(Createable<DestCtx> && ContinuousBufferContext<DestCtx>,
                              "QtImageContext::Crop dest must be Createable continuous context");
                assignQImage(dest, w, h, wrapSrc(*this).copy(static_cast<int>(x), static_cast<int>(y), static_cast<int>(w),
                                                             static_cast<int>(h)));
            }
        }
        /** @brief 以 @p src 为源裁剪 ROI 写入 @c *this 。 @tparam SrcCtx 连续缓冲源上下文 @param[in] src 源图像 */
        template <typename SrcCtx>
            requires ContinuousBufferContext<SrcCtx>
        void CropInplace(const SrcCtx &src, const size_t x, const size_t y, const size_t w, const size_t h,
                         const QtCropOptions & = {})
        {
            if (w == 0 || h == 0 || x + w > src.Width() || y + h > src.Height())
                throw CuImg_QtException(u8"QtImageContext::Crop: ROI out of range");
            Img = wrapSrc(src).copy(static_cast<int>(x), static_cast<int>(y), static_cast<int>(w), static_cast<int>(h));
        }

        /** @brief 以 @c *this 为源翻转，返回新上下文（默认选项；不修改 @c *this ）。 @param[in] axis 翻转轴 @return 新 @c QtImageContext */
        [[nodiscard]] QtImageContext Flip(const FlipAxis axis) const { return Flip(axis, QtFlipOptions{}); }
        /** @brief 以 @c *this 为源翻转，返回新上下文（不修改 @c *this ）。 @return 新 @c QtImageContext */
        [[nodiscard]] QtImageContext Flip(const FlipAxis axis, const QtFlipOptions &opt) const
        {
            QtImageContext out{};
            Flip(out, axis, opt);
            return out;
        }
        /** @brief 原地翻转 @c *this （源即自身，默认选项）。 @param[in] axis 翻转轴 */
        void FlipInplace(const FlipAxis axis) { FlipInplace(axis, QtFlipOptions{}); }
        /** @brief 原地翻转 @c *this （源即自身）。 @param[in] axis 翻转轴 @param[in] opt 预留选项 */
        void FlipInplace(const FlipAxis axis, const QtFlipOptions &opt)
        {
            QtImageContext tmp{};
            Flip(tmp, axis, opt);
            *this = std::move(tmp);
        }
        /** @brief 以 @c *this 为源翻转写入 @p dest （默认选项；不修改 @c *this ）。 */
        template <typename DestCtx>
        void Flip(DestCtx &dest, const FlipAxis axis) const
        {
            Flip(dest, axis, QtFlipOptions{});
        }
        /**
         * @brief 以 @c *this 为源翻转写入 @p dest （不修改 @c *this ）。
         * @tparam DestCtx 可写目标上下文
         * @param[out] dest 输出上下文
         * @param[in] axis 翻转轴
         */
        template <typename DestCtx>
        void Flip(DestCtx &dest, const FlipAxis axis, const QtFlipOptions &) const
        {
            const bool horiz = axis == FlipAxis::Horizontal || axis == FlipAxis::Both;
            const bool vert = axis == FlipAxis::Vertical || axis == FlipAxis::Both;
            if constexpr (std::is_same_v<DestCtx, QtImageContext>)
                dest.Img = wrapSrc(*this).mirrored(horiz, vert);
            else
            {
                static_assert(Createable<DestCtx> && ContinuousBufferContext<DestCtx>,
                              "QtImageContext::Flip dest must be Createable continuous context");
                assignQImage(dest, Width(), Height(), wrapSrc(*this).mirrored(horiz, vert));
            }
        }
        /** @brief 以 @p src 为源翻转写入 @c *this 。 @tparam SrcCtx 连续缓冲源上下文 @param[in] src 源图像 @param[in] axis 翻转轴 */
        template <typename SrcCtx>
            requires ContinuousBufferContext<SrcCtx>
        void FlipInplace(const SrcCtx &src, const FlipAxis axis, const QtFlipOptions & = {})
        {
            const bool horiz = axis == FlipAxis::Horizontal || axis == FlipAxis::Both;
            const bool vert = axis == FlipAxis::Vertical || axis == FlipAxis::Both;
            Img = wrapSrc(src).mirrored(horiz, vert);
        }

        /** @brief 以 @c *this 为源 90° 旋转，返回新上下文（默认选项；不修改 @c *this ）。 @param[in] dir 旋转方向 @return 新 @c QtImageContext */
        [[nodiscard]] QtImageContext Rotate90(const Rotate90Dir dir) const
        {
            return Rotate90(dir, QtRotate90Options{});
        }
        /** @brief 以 @c *this 为源 90° 旋转，返回新上下文（不修改 @c *this ）。 @return 新 @c QtImageContext */
        [[nodiscard]] QtImageContext Rotate90(const Rotate90Dir dir, const QtRotate90Options &opt) const
        {
            QtImageContext out{};
            Rotate90(out, dir, opt);
            return out;
        }
        /** @brief 原地 90° 旋转 @c *this （源即自身，默认选项）。 @param[in] dir 旋转方向 */
        void Rotate90Inplace(const Rotate90Dir dir) { Rotate90Inplace(dir, QtRotate90Options{}); }
        /** @brief 原地 90° 旋转 @c *this （源即自身）。 @param[in] dir 旋转方向 @param[in] opt 预留选项 */
        void Rotate90Inplace(const Rotate90Dir dir, const QtRotate90Options &opt)
        {
            QtImageContext tmp{};
            Rotate90(tmp, dir, opt);
            *this = std::move(tmp);
        }
        /** @brief 以 @c *this 为源 90° 旋转写入 @p dest （默认选项；不修改 @c *this ）。 */
        template <typename DestCtx>
        void Rotate90(DestCtx &dest, const Rotate90Dir dir) const
        {
            Rotate90(dest, dir, QtRotate90Options{});
        }
        /**
         * @brief 以 @c *this 为源 90° 旋转写入 @p dest （不修改 @c *this ）。
         * @tparam DestCtx 可写目标上下文
         * @param[out] dest 输出上下文
         * @param[in] dir 旋转方向
         */
        template <typename DestCtx>
        void Rotate90(DestCtx &dest, const Rotate90Dir dir, const QtRotate90Options &) const
        {
            QTransform xf;
            switch (dir)
            {
            case Rotate90Dir::CW:
                xf.rotate(90);
                break;
            case Rotate90Dir::CCW:
                xf.rotate(-90);
                break;
            case Rotate90Dir::Rotate180:
                xf.rotate(180);
                break;
            }
            const auto result = wrapSrc(*this).transformed(xf);
            if constexpr (std::is_same_v<DestCtx, QtImageContext>)
                dest.Img = result;
            else
            {
                static_assert(Createable<DestCtx> && ContinuousBufferContext<DestCtx>,
                              "QtImageContext::Rotate90 dest must be Createable continuous context");
                const size_t dw = static_cast<size_t>(result.width());
                const size_t dh = static_cast<size_t>(result.height());
                assignQImage(dest, dw, dh, result);
            }
        }
        /** @brief 以 @p src 为源 90° 旋转写入 @c *this 。 @tparam SrcCtx 连续缓冲源上下文 @param[in] src 源图像 @param[in] dir 旋转方向 */
        template <typename SrcCtx>
            requires ContinuousBufferContext<SrcCtx>
        void Rotate90Inplace(const SrcCtx &src, const Rotate90Dir dir, const QtRotate90Options & = {})
        {
            QTransform xf;
            switch (dir)
            {
            case Rotate90Dir::CW:
                xf.rotate(90);
                break;
            case Rotate90Dir::CCW:
                xf.rotate(-90);
                break;
            case Rotate90Dir::Rotate180:
                xf.rotate(180);
                break;
            }
            Img = wrapSrc(src).transformed(xf);
        }

    private:
        template <typename SrcCtx>
        static QImage wrapSrc(const SrcCtx &src)
        {
            if constexpr (std::is_same_v<SrcCtx, QtImageContext>)
                return src.Img;
            else
            {
                const auto fmt = Detail::QT::ToQtFormat<T>::Format();
                return QImage(src.DataBytes(), static_cast<int>(src.Width()), static_cast<int>(src.Height()),
                              static_cast<int>(src.Linesize()), fmt);
            }
        }
        template <typename DestCtx>
        static void assignQImage(DestCtx &dest, const size_t w, const size_t h, const QImage &img)
        {
            if (dest.Width() != w || dest.Height() != h)
                dest.Create(w, h);
            const size_t rowBytes = w * T::ColorSize();
            for (size_t y = 0; y < h; ++y)
                std::memcpy(dest.DataBytes() + y * dest.Linesize(), img.constScanLine(static_cast<int>(y)), rowBytes);
        }
    };

    template <typename T>
    /** @brief Qt 多帧容器（QImageReader 抽帧）。 */
    struct MultiQtContext : IMultiImageContext<MultiQtContext<T>, ImageView<T>>, IMultiCreateable<MultiQtContext<T>>
    {
        using LoadInfo = QtLoadInfo; /**< 加载信息类型 */
        using SaveParam = QtSaveParam; /**< 保存参数类型 */

        std::vector<QImage> Images{}; /**< [inout] 各帧 @c QImage */
        LoadInfo Info{}; /**< [inout] 加载信息 */
        SaveParam Param{}; /**< [inout] 保存参数 */

        /** @brief 默认构造空容器。 */
        MultiQtContext() = default;
        /** @brief 深拷贝各帧。 @param[in] other 源容器 */
        MultiQtContext(const MultiQtContext &other) { copyFrom(other); }
        /** @brief 深拷贝赋值。 @param[in] other 源容器 @return *this */
        MultiQtContext &operator=(const MultiQtContext &other)
        {
            if (this != &other)
                copyFrom(other);
            return *this;
        }
        /** @brief 移动构造。 */
        MultiQtContext(MultiQtContext &&) noexcept = default;
        /** @brief 移动赋值。 @return *this */
        MultiQtContext &operator=(MultiQtContext &&) noexcept = default;

        /**
         * @brief 创建 @p n 帧空白 @c QImage 。
         * @param[in] n 帧数
         * @param[in] width 单帧宽度
         * @param[in] height 单帧高度
         */
        void Create(const size_t n, const size_t width, const size_t height)
        {
            CuAssert(width < std::numeric_limits<int>::max() && height < std::numeric_limits<int>::max());
            constexpr auto Format = Detail::QT::ToQtFormat<T>::Format();
            Images.clear();
            Images.reserve(n);
            for (size_t i = 0; i < n; ++i)
                Images.emplace_back(static_cast<int>(width), static_cast<int>(height), Format);
        }

        /** @brief 帧数。 @return 见 @brief 。 */
        [[nodiscard]] size_t Size() const { return Images.size(); }
        /** @brief 是否无有效图像数据。 @return 见 @brief 。 */
        [[nodiscard]] bool Empty() const { return Images.empty(); }

        /** @brief 后端原生对象。 @return 见 @brief 。 */
        [[nodiscard]] const std::vector<QImage> &Raw() const { return Images; }
        /** @brief 后端原生对象。 @return 见 @brief 。 */
        [[nodiscard]] std::vector<QImage> &Raw() { return Images; }

        /** @brief 加载侧信息。 @return 见 @brief 。 */
        [[nodiscard]] const LoadInfo &GetInfo() const { return Info; }
        /** @brief 加载侧信息。 @return 见 @brief 。 */
        [[nodiscard]] LoadInfo &GetInfo() { return Info; }
        /** @brief 保存参数。 @return 见 @brief 。 */
        [[nodiscard]] const SaveParam &GetParam() const { return Param; }
        /** @brief 保存参数。 @return 见 @brief 。 */
        [[nodiscard]] SaveParam &GetParam() { return Param; }

        /**
         * @brief 取得第 @p index 帧子图。
         * @param[in] index 帧索引
         * @return @c ImageView
         */
        [[nodiscard]] ImageView<T> At(const size_t index)
        {
            if (index >= Images.size())
                throw CuImg_StdException(u8"MultiQtContext index out of range");
            auto &img = Images[index];
            if (img.isNull())
                return {};
            return ImageView<T>(img.bits(), static_cast<size_t>(img.width()), static_cast<size_t>(img.height()),
                               static_cast<size_t>(img.bytesPerLine()));
        }
        /** @brief 只读取得帧视图。 @param[in] index 帧索引 @return @c ConstImageView */
        [[nodiscard]] ConstImageView<T> At(const size_t index) const
        {
            if (index >= Images.size())
                throw CuImg_StdException(u8"MultiQtContext index out of range");
            const auto &img = Images[index];
            if (img.isNull())
                return {};
            return ConstImageView<T>(img.constBits(), static_cast<size_t>(img.width()), static_cast<size_t>(img.height()),
                                    static_cast<size_t>(img.bytesPerLine()));
        }

    private:
        void copyFrom(const MultiQtContext &other)
        {
            Info = other.Info;
            Param = other.Param;
            Images.clear();
            Images.reserve(other.Images.size());
            for (const auto &src : other.Images)
                Images.push_back(src.isNull() ? QImage{} : src.copy());
        }
    };
}
#endif
