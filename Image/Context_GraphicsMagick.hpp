#pragma once

/**
 * @file Context_GraphicsMagick.hpp
 * @brief GraphicsMagick Magick++ 离散图/多图上下文。
 *
 * @par 启用宏
 * - @c CU_IMG_HAS_GRAPHICSMAGICK
 * - 依 @c QuantumDepth 自动定义 @c CU_IMG_GM_USE_DEPTH_8 （8）或 @c CU_IMG_GM_USE_DEPTH_16 （16）
 *
 * @note 像素为 RGB+Opacity（非 RGBA）。包含 Magick 头后会取消可能冲突的 @c ssize_t / min / max 宏。
 * @warning 使用前需 Magick++ 运行时初始化（见 File 侧 EnsureMagickInit）。
 */

#ifdef CU_IMG_HAS_GRAPHICSMAGICK
#include "IContext.hpp"
#include "Exception.hpp"
#include "Context_None.hpp"

#include <cstdlib>
#include <cstdint>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>
#include <vector>

#include <Magick++.h>

#include "../Assert/Assert.hpp"
#include "../Utility/Utility.hpp"

// GraphicsMagick (Windows) may `#define ssize_t int`, which breaks wxWidgets'
// `typedef __int64 ssize_t`. Drop the macro after Magick headers.
#ifdef ssize_t
#undef ssize_t
#endif
#undef min
#undef max

// Magick PixelPacket is RGB+Opacity (not RGBA). One matte T per QuantumDepth:
// - 16: CuRGBOpacity16 (native Quantum)
// - 8: CuRGBOpacity (u8 scaled to/from Quantum)
#ifndef QuantumDepth
#error "GraphicsMagick: QuantumDepth is not defined (include Magick++ / magick headers first)"
#elif QuantumDepth == 16
#define CU_IMG_GM_USE_DEPTH_16 1
#elif QuantumDepth == 8
#define CU_IMG_GM_USE_DEPTH_8 1
#else
#error "GraphicsMagick: unsupported QuantumDepth (only 8 or 16)"
#endif

namespace CuImg
{
    namespace Detail::GraphicsMagick
    {
        inline void EnsureMagickInit()
        {
            static const bool inited = []()
            {
                const char *path = nullptr;
                if (const char *home = std::getenv("MAGICK_HOME"))
                    path = home;
                else if (const char *cfg = std::getenv("MAGICK_CONFIGURE_PATH"))
                    path = cfg;
                Magick::InitializeMagick(path);
                return true;
            }();
            (void)inited;
        }

        template <bool Const = true>
        struct IteratorPixelPacketPtr
        {
            using Type = const Magick::PixelPacket *;
        };
        template <>
        struct IteratorPixelPacketPtr<false>
        {
            using Type = Magick::PixelPacket *;
        };
    }

    namespace Detail::GraphicsMagick
    {
        template <typename T>
        T FromPacket(const Magick::PixelPacket &pix)
        {
#ifdef CU_IMG_GM_USE_DEPTH_16
            if constexpr (std::is_same_v<T, CuRGBOpacity16>)
            {
                return T{pix.red, pix.green, pix.blue, pix.opacity};
            }
            else
#endif
#ifdef CU_IMG_GM_USE_DEPTH_8
            if constexpr (std::is_same_v<T, CuRGBOpacity>)
            {
                return T{static_cast<uint8_t>(pix.red), static_cast<uint8_t>(pix.green),
                         static_cast<uint8_t>(pix.blue), static_cast<uint8_t>(pix.opacity)};
            }
            else
#endif
            {
                static_assert(sizeof(T) == 0, "unsupported GraphicsMagick pixel type");
            }
        }

        template <typename T>
        void ToPacket(Magick::PixelPacket &pix, const T &src)
        {
#ifdef CU_IMG_GM_USE_DEPTH_16
            if constexpr (std::is_same_v<T, CuRGBOpacity16>)
            {
                pix.red = src.R;
                pix.green = src.G;
                pix.blue = src.B;
                pix.opacity = src.Opacity;
            }
            else
#endif
#ifdef CU_IMG_GM_USE_DEPTH_8
            if constexpr (std::is_same_v<T, CuRGBOpacity>)
            {
                pix.red = src.R;
                pix.green = src.G;
                pix.blue = src.B;
                pix.opacity = src.Opacity;
            }
            else
#endif
            {
                static_assert(sizeof(T) == 0, "unsupported GraphicsMagick pixel type");
            }
        }

        template <typename T>
        inline constexpr bool IsSupportedPixelType()
        {
#ifdef CU_IMG_GM_USE_DEPTH_8
            if constexpr (std::is_same_v<T, CuRGBOpacity>)
                return true;
            else
#endif
#ifdef CU_IMG_GM_USE_DEPTH_16
            if constexpr (std::is_same_v<T, CuRGBOpacity16>)
                return true;
            else
#endif
                return false;
        }

        // Convert Magick image into TrueColorMatte matching T's channel width.
        template <typename T>
        inline void EnsureImageMatchesPixelType(Magick::Image &img)
        {
            static_assert(IsSupportedPixelType<T>(), "GraphicsMagick: pixel type not enabled for this Magick build");

            if (img.colorSpace() != Magick::RGBColorspace && img.colorSpace() != Magick::sRGBColorspace)
                img.colorSpace(Magick::RGBColorspace);

            img.type(Magick::TrueColorMatteType);
            if (!img.matte())
                img.matte(true);

#ifdef CU_IMG_GM_USE_DEPTH_16
            if constexpr (std::is_same_v<T, CuRGBOpacity16>)
            {
                if (img.depth() < 16)
                    img.depth(16);
            }
#endif
#ifdef CU_IMG_GM_USE_DEPTH_8
            if constexpr (std::is_same_v<T, CuRGBOpacity>)
            {
                if (img.depth() > 8)
                    img.depth(8);
            }
#endif
        }
    }

    /** @brief GraphicsMagick 加载侧可读信息。 */
    struct GraphicsMagickLoadInfo
    {
        std::string Magick{};
        std::string Comment{};
        std::string Label{};
        std::string Page{};
        double DensityX = 0;
        double DensityY = 0;
        int ResolutionUnits = 0;
        int Orientation = 0;
        int ColorSpace = 0;
        size_t Depth = 0;
        size_t Columns = 0;
        size_t Rows = 0;
        size_t Scene = 0;
        unsigned int AnimationDelay = 0;
        unsigned int AnimationIterations = 0;
        int ClassType = 0;
        std::map<std::string, std::string> Attributes{};
        std::map<std::string, std::vector<std::uint8_t>> Profiles{};
    };

    struct GraphicsMagickSaveParam
    {
    };

    template <typename T>
    /** @brief Magick::Image 离散像素上下文（RGBOpacity）。 */
    struct GraphicsMagickContext : IDiscreteImageContext<GraphicsMagickContext<T>, T>, ICreateable<GraphicsMagickContext<T>>
    {
        using LoadInfo = GraphicsMagickLoadInfo;
        using SaveParam = GraphicsMagickSaveParam;

        LoadInfo Info{};
        SaveParam Param{};

        template <bool Const = false, typename PixelPacketPtr = typename Detail::GraphicsMagick::IteratorPixelPacketPtr<Const>::Type>
        class iterator
        {
            struct Context
            {
                PixelPacketPtr Pixels = nullptr;
                size_t Size = 0;
                size_t Idx = Nop();

                static constexpr size_t Nop()
                {
                    return ~0ULL;
                }
            } ctx_;

            std::optional<Magick::Pixels> val_{};

            struct Proxy
            {
                PixelPacketPtr Ptr = nullptr;

                Proxy &operator=(const T &pix)
                {
                    Detail::GraphicsMagick::ToPacket<T>(*Ptr, pix);
                    return *this;
                }

                operator T() const
                {
                    return Detail::GraphicsMagick::FromPacket<T>(*Ptr);
                }
            };

            void clear()
            {
                if (!Const && val_)
                {
                    val_->sync();
                }
                val_.reset();
                ctx_ = {};
            }

        public:
            using iterator_category = std::random_access_iterator_tag;
            using value_type = T;
            using difference_type = std::int64_t;
            using pointer = T *;
            using reference = Proxy;

            iterator() {}
            iterator(Magick::Image &img)
            {
                if constexpr (!Const)
                    img.modifyImage();
                val_.emplace(img);
                const auto cs = img.columns();
                const auto rs = img.rows();
                ctx_.Pixels = val_->get(0, 0, cs, rs);
                ctx_.Size = cs * rs;
                if (cs && rs)
                    ctx_.Idx = 0;
            }
            iterator(const iterator &) = delete;
            iterator(iterator &&it) noexcept
            {
                clear();
                ctx_ = std::move(it.ctx_);
                val_ = std::move(it.val_);
                it.val_ = {};
                it.ctx_ = {};
            }
            ~iterator()
            {
                clear();
            }

            iterator &operator=(const iterator &) = delete;
            iterator &operator=(iterator &&it) noexcept
            {
                clear();
                ctx_ = std::move(it.ctx_);
                val_ = std::move(it.val_);
                it.val_ = {};
                it.ctx_ = {};
                return *this;
            }

            iterator &operator++()
            {
                ctx_.Idx += 1;
                if (ctx_.Idx >= ctx_.Size)
                    ctx_.Idx = Context::Nop();
                return *this;
            }

            bool operator==(const iterator &other) const { return ctx_.Idx == other.ctx_.Idx; }
            bool operator!=(const iterator &other) const { return !(*this == other); }

            reference operator*() const { return Proxy{ctx_.Pixels + ctx_.Idx}; }
        };

        Magick::Image Img;

        GraphicsMagickContext() : Img((Detail::GraphicsMagick::EnsureMagickInit(), Magick::Image{})) {}

        GraphicsMagickContext(const GraphicsMagickContext &other)
            : Info(other.Info), Param(other.Param), Img((Detail::GraphicsMagick::EnsureMagickInit(), other.Img))
        {
            Img.modifyImage();
        }

        GraphicsMagickContext &operator=(const GraphicsMagickContext &other)
        {
            if (this != &other)
            {
                Info = other.Info;
                Param = other.Param;
                Detail::GraphicsMagick::EnsureMagickInit();
                Img = other.Img;
                Img.modifyImage();
            }
            return *this;
        }

        GraphicsMagickContext(GraphicsMagickContext &&) noexcept = default;
        GraphicsMagickContext &operator=(GraphicsMagickContext &&) noexcept = default;

        void Create(const size_t width, const size_t height)
        {
            Detail::GraphicsMagick::EnsureMagickInit();
            CuAssert(width < std::numeric_limits<int>::max() && height < std::numeric_limits<int>::max());
            Img = Magick::Image(Magick::Geometry(static_cast<int>(width), static_cast<int>(height)), Magick::Color("black"));
            Detail::GraphicsMagick::EnsureImageMatchesPixelType<T>(Img);
        }

        [[nodiscard]] size_t Width() const { return Img.size().width(); }
        [[nodiscard]] size_t Height() const { return Img.size().height(); }
        [[nodiscard]] size_t Count() const { return Width() * Height(); }
        [[nodiscard]] bool Empty() const { return !Img.isValid(); }

        [[nodiscard]] const Magick::Image &Raw() const { return Img; }
        [[nodiscard]] Magick::Image &Raw() { return Img; }

        [[nodiscard]] const LoadInfo &GetInfo() const { return Info; }
        [[nodiscard]] LoadInfo &GetInfo() { return Info; }
        [[nodiscard]] const SaveParam &GetParam() const { return Param; }
        [[nodiscard]] SaveParam &GetParam() { return Param; }

        [[nodiscard]] iterator<false> begin() { return {Img}; }
        [[nodiscard]] iterator<true> begin() const { return {const_cast<Magick::Image &>(Img)}; }
        [[nodiscard]] iterator<false> end() { return {}; }
        [[nodiscard]] iterator<true> end() const { return {}; }

        [[nodiscard]] T At(const size_t row, const size_t col) const
        {
            CuAssert(col < std::min<size_t>(Width(), std::numeric_limits<int>::max()) && row < std::min<size_t>(Height(), std::numeric_limits<int>::max()));

            const auto *pix = getPixels().get(static_cast<int>(col), static_cast<int>(row), 1, 1);
            return Detail::GraphicsMagick::FromPacket<T>(*pix);
        }

        GraphicsMagickContext &Set(const size_t row, const size_t col, const T &pixel)
        {
            CuAssert(col < std::min<size_t>(Width(), std::numeric_limits<int>::max()) && row < std::min<size_t>(Height(), std::numeric_limits<int>::max()));

            auto pixels = getPixels();
            auto *pix = pixels.get(static_cast<int>(col), static_cast<int>(row), 1, 1);
            Detail::GraphicsMagick::ToPacket<T>(*pix, pixel);
            pixels.sync();
            return *this;
        }

    private:
        void ensureModifyImage()
        {
            Img.modifyImage();
        }

        [[nodiscard]] Magick::Pixels getPixels() const
        {
            return {const_cast<Magick::Image &>(Img)};
        }

        [[nodiscard]] Magick::Pixels getPixels()
        {
            ensureModifyImage();
            return {Img};
        }
    };

	template <typename T>
	/** @brief 多图中的单帧视图（非 @c ICreateable）；@c LoadInfo / @c SaveParam 与 Multi 共享。 */
	struct GraphicsMagickSubContext : IDiscreteImageContext<GraphicsMagickSubContext<T>, T>
	{
		using LoadInfo = GraphicsMagickLoadInfo;
		using SaveParam = GraphicsMagickSaveParam;

		struct Shared
		{
			LoadInfo Info{};
			SaveParam Param{};
		};

		std::shared_ptr<Magick::Image> img{};
		std::shared_ptr<Shared> shared{};

		void EnsureShared()
		{
			if (!shared)
				shared = std::make_shared<Shared>();
		}

		[[nodiscard]] std::shared_ptr<Magick::Image> &Raw() { return img; }
		[[nodiscard]] const std::shared_ptr<Magick::Image> &Raw() const { return img; }

		[[nodiscard]] size_t Width() const { return img ? img->size().width() : 0; }
		[[nodiscard]] size_t Height() const { return img ? img->size().height() : 0; }
		[[nodiscard]] size_t Count() const { return Width() * Height(); }
		[[nodiscard]] bool Empty() const { return !img || !img->isValid(); }

		[[nodiscard]] const LoadInfo &GetInfo() const
		{
			const_cast<GraphicsMagickSubContext *>(this)->EnsureShared();
			return shared->Info;
		}
		[[nodiscard]] LoadInfo &GetInfo()
		{
			EnsureShared();
			return shared->Info;
		}
		[[nodiscard]] const SaveParam &GetParam() const
		{
			const_cast<GraphicsMagickSubContext *>(this)->EnsureShared();
			return shared->Param;
		}
		[[nodiscard]] SaveParam &GetParam()
		{
			EnsureShared();
			return shared->Param;
		}

		[[nodiscard]] T At(const size_t row, const size_t col) const
		{
			Magick::Pixels view(*img);
			const auto *pix = view.get(static_cast<int>(col), static_cast<int>(row), 1, 1);
			return Detail::GraphicsMagick::FromPacket<T>(*pix);
		}

		GraphicsMagickSubContext &Set(const size_t row, const size_t col, const T &pixel)
		{
			img->modifyImage();
			Magick::Pixels view(*img);
			auto *pix = view.get(static_cast<int>(col), static_cast<int>(row), 1, 1);
			Detail::GraphicsMagick::ToPacket<T>(*pix, pixel);
			view.sync();
			return *this;
		}

		[[nodiscard]] typename GraphicsMagickContext<T>::template iterator<false> begin()
		{
			return {*img};
		}
		[[nodiscard]] typename GraphicsMagickContext<T>::template iterator<true> begin() const
		{
			return {const_cast<Magick::Image &>(*img)};
		}
		[[nodiscard]] typename GraphicsMagickContext<T>::template iterator<false> end() { return {}; }
		[[nodiscard]] typename GraphicsMagickContext<T>::template iterator<true> end() const { return {}; }
	};

	template <typename T>
	/** @brief GraphicsMagick 多图容器。 */
	struct MultiGraphicsMagickContext : IMultiImageContext<MultiGraphicsMagickContext<T>, GraphicsMagickSubContext<T>>,
										IMultiCreateable<MultiGraphicsMagickContext<T>>
	{
		using LoadInfo = typename GraphicsMagickSubContext<T>::LoadInfo;
		using SaveParam = typename GraphicsMagickSubContext<T>::SaveParam;

		std::vector<std::shared_ptr<Magick::Image>> Images{};
		std::shared_ptr<typename GraphicsMagickSubContext<T>::Shared> shared =
			std::make_shared<typename GraphicsMagickSubContext<T>::Shared>();

		MultiGraphicsMagickContext() = default;
		MultiGraphicsMagickContext(const MultiGraphicsMagickContext &other) { copyFrom(other); }
		MultiGraphicsMagickContext &operator=(const MultiGraphicsMagickContext &other)
		{
			if (this != &other)
				copyFrom(other);
			return *this;
		}
		MultiGraphicsMagickContext(MultiGraphicsMagickContext &&) noexcept = default;
		MultiGraphicsMagickContext &operator=(MultiGraphicsMagickContext &&) noexcept = default;

		void EnsureShared()
		{
			if (!shared)
				shared = std::make_shared<typename GraphicsMagickSubContext<T>::Shared>();
		}

		void Create(const size_t n, const size_t width, const size_t height)
		{
			Detail::GraphicsMagick::EnsureMagickInit();
			EnsureShared();
			CuAssert(width < std::numeric_limits<int>::max() && height < std::numeric_limits<int>::max());
			Images.clear();
			Images.reserve(n);
			const Magick::Geometry geom(static_cast<int>(width), static_cast<int>(height));
			for (size_t i = 0; i < n; ++i)
			{
				auto frame = std::make_shared<Magick::Image>(geom, Magick::Color("black"));
				Detail::GraphicsMagick::EnsureImageMatchesPixelType<T>(*frame);
				Images.push_back(std::move(frame));
			}
		}

		[[nodiscard]] size_t Size() const { return Images.size(); }
		[[nodiscard]] bool Empty() const { return Images.empty(); }

		[[nodiscard]] const std::vector<std::shared_ptr<Magick::Image>> &Raw() const { return Images; }
		[[nodiscard]] std::vector<std::shared_ptr<Magick::Image>> &Raw() { return Images; }

		[[nodiscard]] const LoadInfo &GetInfo() const
		{
			const_cast<MultiGraphicsMagickContext *>(this)->EnsureShared();
			return shared->Info;
		}
		[[nodiscard]] LoadInfo &GetInfo()
		{
			EnsureShared();
			return shared->Info;
		}
		[[nodiscard]] const SaveParam &GetParam() const
		{
			const_cast<MultiGraphicsMagickContext *>(this)->EnsureShared();
			return shared->Param;
		}
		[[nodiscard]] SaveParam &GetParam()
		{
			EnsureShared();
			return shared->Param;
		}

		[[nodiscard]] GraphicsMagickSubContext<T> At(const size_t index)
		{
			if (index >= Images.size())
				throw CuImg_StdException(u8"MultiGraphicsMagickContext index out of range");
			EnsureShared();
			GraphicsMagickSubContext<T> sub{};
			sub.img = Images[index];
			sub.shared = shared;
			return sub;
		}
		[[nodiscard]] GraphicsMagickSubContext<T> At(const size_t index) const
		{
			return const_cast<MultiGraphicsMagickContext *>(this)->At(index);
		}

	private:
		void copyFrom(const MultiGraphicsMagickContext &other)
		{
			Detail::GraphicsMagick::EnsureMagickInit();
			shared = other.shared ? std::make_shared<typename GraphicsMagickSubContext<T>::Shared>(*other.shared)
								 : std::make_shared<typename GraphicsMagickSubContext<T>::Shared>();
			Images.clear();
			Images.reserve(other.Images.size());
			for (const auto &src : other.Images)
			{
				if (!src)
				{
					Images.push_back(nullptr);
					continue;
				}
				auto frame = std::make_shared<Magick::Image>(*src);
				frame->modifyImage();
				Images.push_back(std::move(frame));
			}
		}
	};
}
#endif // CU_IMG_HAS_GRAPHICSMAGICK
