#pragma once

/**
 * @file BackendTraits.hpp
 * @brief 后端像素/Load/Save/算子能力表与 @c BackendSupports 查询。
 *
 * @warning 本文件是能力表的手写 SSOT 核对点（非 codegen）。下列处必须保持对齐：
 * - @c BackendTraits&lt;B&gt;::Pixels ↔ @c Image.hpp 中 @c Image*_B / @c DiscreteImage*_B /
 *   @c MultiImage*_B 别名，以及 @c Context.hpp 中对应 @c *ContextType 特化
 * - @c LoadPixels / @c SavePixels ↔ @c File.hpp（及 @c File_*.hpp）单帧 Load/Save 特化
 * - @c MultiLoadPixels / @c MultiSavePixels ↔ 多帧 Load/Save 特化
 * - @c ConvertEngine / @c Ops ↔ @c Convert.hpp / 各后端算子实现
 *
 * 改别名、File 特化或本表任一列时，须同步其余同步点；
 * @c tests/test_backend_supports.cpp 用 @c static_assert 校验别名 ↔ @c BackendSupports。
 */

/* Sync points (keep in lockstep — see file warning above):
 *   1) BackendTraits<B>::{Pixels,LoadPixels,SavePixels,MultiLoadPixels,MultiSavePixels,Ops,ConvertEngine}
 *   2) Image.hpp CuImg_Make{Image,DiscreteImage,MultiImage} aliases
 *   3) Context.hpp CuImg_Make*ContextType specializations
 *   4) File.hpp / File_*.hpp LoadFile & SaveFile specializations
 *   5) Convert.hpp / native convert engines / Context 算子 CRTP
 */

#include "Backend.hpp"
#include "Color.hpp"

#include <tuple>
#include <type_traits>

namespace CuImg
{
	/** @brief 目标后端原生跨像素转换引擎。 */
	enum class NativeConvertEngine
	{
		None,
		Sws,
		OpenCvCvt,
		DirectXTex,
		Qt,
		GraphicsMagick,
		Wx
	};

	/** @brief 同后端几何/滤镜算子种类（见 @c BackendTraits::Ops / @c BackendOpSupports）。 */
	enum class Op
	{
		Resize,
		Crop,
		Flip,
		Rotate90,
		GaussianBlur
	};

	namespace Detail
	{
		template <typename T, typename Tuple>
		struct TupleContains : std::false_type
		{
		};

		template <typename T, typename... Ts>
		struct TupleContains<T, std::tuple<Ts...>> : std::bool_constant<(std::is_same_v<T, Ts> || ...)>
		{
		};

		template <typename T, typename Tuple>
		inline constexpr bool TupleContainsV = TupleContains<T, Tuple>::value;

		template <Op O>
		using OpTag = std::integral_constant<Op, O>;

		using AllOps = std::tuple<OpTag<Op::Resize>, OpTag<Op::Crop>, OpTag<Op::Flip>, OpTag<Op::Rotate90>,
								  OpTag<Op::GaussianBlur>>;
	}

	/**
	 * @brief 某 @c Backend 的能力描述。
	 * @tparam B 后端
	 * @note 主模板表示未启用或不支持任何像素。
	 */
	template <Backend B>
	struct BackendTraits
	{
		using Pixels = std::tuple<>;
		using LoadPixels = std::tuple<>;
		using SavePixels = std::tuple<>;
		using MultiLoadPixels = std::tuple<>;
		using MultiSavePixels = std::tuple<>;
		using Ops = std::tuple<>;
		static constexpr NativeConvertEngine ConvertEngine = NativeConvertEngine::None;
	};

	/** @brief 后端 @p B 的 @c Pixels 是否包含 @p T（可图像化）。 */
	template <Backend B, typename T>
	inline constexpr bool BackendSupports = Detail::TupleContainsV<T, typename BackendTraits<B>::Pixels>;

	/** @brief 后端 @p B 单帧 Load 是否支持像素 @p T。 */
	template <Backend B, typename T>
	inline constexpr bool BackendLoadSupports = Detail::TupleContainsV<T, typename BackendTraits<B>::LoadPixels>;

	/** @brief 后端 @p B 单帧 Save 是否支持像素 @p T。 */
	template <Backend B, typename T>
	inline constexpr bool BackendSaveSupports = Detail::TupleContainsV<T, typename BackendTraits<B>::SavePixels>;

	/** @brief 后端 @p B 多帧 Load 是否支持像素 @p T。 */
	template <Backend B, typename T>
	inline constexpr bool BackendMultiLoadSupports = Detail::TupleContainsV<T, typename BackendTraits<B>::MultiLoadPixels>;

	/** @brief 后端 @p B 多帧 Save 是否支持像素 @p T。 */
	template <Backend B, typename T>
	inline constexpr bool BackendMultiSaveSupports = Detail::TupleContainsV<T, typename BackendTraits<B>::MultiSavePixels>;

	/** @brief 后端 @p B 是否提供原生算子 @p O（无则对应 API 编译失败）。 */
	template <Backend B, Op O>
	inline constexpr bool BackendOpSupports =
		Detail::TupleContainsV<Detail::OpTag<O>, typename BackendTraits<B>::Ops>;

	namespace Detail
	{
		using NonePixels = std::tuple<CuGray, CuGray16, CuRGB, CuRGB16, CuRGB32f, CuRGBA, CuRGBA16, CuBGR, CuRGBOpacity, CuRGBOpacity16>;
	}

	/** @brief @c Backend::None 能力表：仅通用像素，无 Load/Save/算子。 */
	template <>
	struct BackendTraits<Backend::None>
	{
		using Pixels = Detail::NonePixels;
		using LoadPixels = std::tuple<>;
		using SavePixels = std::tuple<>;
		using MultiLoadPixels = std::tuple<>;
		using MultiSavePixels = std::tuple<>;
		using Ops = std::tuple<>;
		static constexpr NativeConvertEngine ConvertEngine = NativeConvertEngine::None;
	};

#ifdef CU_IMG_HAS_STB
	/** @brief @c Backend::STB 能力表：支持单帧 Load/Save、部分多帧 Load 与 Resize。 */
	template <>
	struct BackendTraits<Backend::STB>
	{
		using Pixels = std::tuple<CuGray, CuGray16, CuRGB, CuRGB16, CuRGB32f, CuRGBA, CuRGBA16>;
		using LoadPixels = std::tuple<CuGray, CuGray16, CuRGB, CuRGB16, CuRGB32f, CuRGBA, CuRGBA16>;
		using SavePixels = std::tuple<CuGray, CuRGB, CuRGB32f, CuRGBA>;
		using MultiLoadPixels = std::tuple<CuGray, CuRGB, CuRGBA>;
		using MultiSavePixels = std::tuple<>;
		using Ops = std::tuple<Detail::OpTag<Op::Resize>>;
		static constexpr NativeConvertEngine ConvertEngine = NativeConvertEngine::None;
	};

#endif

#ifdef CU_IMG_HAS_DIRECTXTEX
	/** @brief @c Backend::DirectXTex 能力表：仅 @c CuRGBA，含多帧 Load/Save 与 Resize。 */
	template <>
	struct BackendTraits<Backend::DirectXTex>
	{
		using Pixels = std::tuple<CuRGBA>;
		using LoadPixels = std::tuple<CuRGBA>;
		using SavePixels = std::tuple<CuRGBA>;
		using MultiLoadPixels = std::tuple<CuRGBA>;
		using MultiSavePixels = std::tuple<CuRGBA>;
		using Ops = std::tuple<Detail::OpTag<Op::Resize>>;
		static constexpr NativeConvertEngine ConvertEngine = NativeConvertEngine::DirectXTex;
	};

#endif

#ifdef CU_IMG_HAS_QT
	/** @brief @c Backend::QT 能力表：支持单帧/多帧 Load/Save 与 Resize/Crop/Flip/Rotate90。 */
	template <>
	struct BackendTraits<Backend::QT>
	{
		using Pixels = std::tuple<CuGray, CuGray16, CuRGB, CuBGR, CuRGBA, CuRGBA16>;
		using LoadPixels = std::tuple<CuGray, CuGray16, CuRGB, CuBGR, CuRGBA, CuRGBA16>;
		using SavePixels = std::tuple<CuGray, CuGray16, CuRGB, CuBGR, CuRGBA, CuRGBA16>;
		using MultiLoadPixels = std::tuple<CuGray, CuGray16, CuRGB, CuBGR, CuRGBA, CuRGBA16>;
		using MultiSavePixels = std::tuple<CuGray, CuGray16, CuRGB, CuBGR, CuRGBA, CuRGBA16>;
		using Ops = std::tuple<Detail::OpTag<Op::Resize>, Detail::OpTag<Op::Crop>, Detail::OpTag<Op::Flip>,
							   Detail::OpTag<Op::Rotate90>>;
		static constexpr NativeConvertEngine ConvertEngine = NativeConvertEngine::Qt;
	};

#endif

#ifdef CU_IMG_HAS_OPENCV
	/** @brief @c Backend::OpenCV 能力表：支持单帧/多帧 Load/Save 与全部算子。 */
	template <>
	struct BackendTraits<Backend::OpenCV>
	{
		using Pixels = std::tuple<CuGray, CuGray16, CuRGB, CuRGB16, CuRGB32f, CuRGBA, CuBGR>;
		using LoadPixels = std::tuple<CuGray, CuGray16, CuRGB, CuRGB16, CuRGB32f, CuRGBA, CuBGR>;
		using SavePixels = std::tuple<CuGray, CuGray16, CuRGB, CuRGB16, CuRGB32f, CuRGBA, CuBGR>;
		using MultiLoadPixels = std::tuple<CuGray, CuGray16, CuRGB, CuRGBA, CuBGR>;
		using MultiSavePixels = std::tuple<CuGray, CuGray16, CuRGB, CuRGBA, CuBGR>;
		using Ops = Detail::AllOps;
		static constexpr NativeConvertEngine ConvertEngine = NativeConvertEngine::OpenCvCvt;
	};

#endif

#ifdef CU_IMG_HAS_WXWIDGETS
	/** @brief @c Backend::wxWidgets 能力表：仅 @c CuRGBA，仅单帧 Load/Save，支持全部算子。 */
	template <>
	struct BackendTraits<Backend::wxWidgets>
	{
		using Pixels = std::tuple<CuRGBA>;
		using LoadPixels = std::tuple<CuRGBA>;
		using SavePixels = std::tuple<CuRGBA>;
		using MultiLoadPixels = std::tuple<>;
		using MultiSavePixels = std::tuple<>;
		using Ops = Detail::AllOps;
		static constexpr NativeConvertEngine ConvertEngine = NativeConvertEngine::Wx;
	};
#endif

#ifdef CU_IMG_HAS_GRAPHICSMAGICK
	/** @brief @c Backend::GraphicsMagick 能力表：像素深度由 @c CU_IMG_GM_USE_DEPTH_8/16 决定，支持全部算子。 */
	template <>
	struct BackendTraits<Backend::GraphicsMagick>
	{
#if defined(CU_IMG_GM_USE_DEPTH_16)
		using Pixels = std::tuple<CuRGBOpacity16>;
		using LoadPixels = std::tuple<CuRGBOpacity16>;
		using SavePixels = std::tuple<CuRGBOpacity16>;
		using MultiLoadPixels = std::tuple<CuRGBOpacity16>;
		using MultiSavePixels = std::tuple<CuRGBOpacity16>;
#elif defined(CU_IMG_GM_USE_DEPTH_8)
		using Pixels = std::tuple<CuRGBOpacity>;
		using LoadPixels = std::tuple<CuRGBOpacity>;
		using SavePixels = std::tuple<CuRGBOpacity>;
		using MultiLoadPixels = std::tuple<CuRGBOpacity>;
		using MultiSavePixels = std::tuple<CuRGBOpacity>;
#else
		using Pixels = std::tuple<>;
		using LoadPixels = std::tuple<>;
		using SavePixels = std::tuple<>;
		using MultiLoadPixels = std::tuple<>;
		using MultiSavePixels = std::tuple<>;
#endif
		using Ops = Detail::AllOps;
		static constexpr NativeConvertEngine ConvertEngine = NativeConvertEngine::GraphicsMagick;
	};

#endif

#ifdef CU_IMG_HAS_LIBRAW
	/** @brief @c Backend::LibRaw 能力表：仅单帧 Load（无 Save/算子）。 */
	template <>
	struct BackendTraits<Backend::LibRaw>
	{
		using Pixels = std::tuple<CuRGB, CuRGB16>;
		using LoadPixels = std::tuple<CuRGB, CuRGB16>;
		using SavePixels = std::tuple<>;
		using MultiLoadPixels = std::tuple<>;
		using MultiSavePixels = std::tuple<>;
		using Ops = std::tuple<>;
		static constexpr NativeConvertEngine ConvertEngine = NativeConvertEngine::None;
	};
#endif

#ifdef CU_IMG_HAS_ADOBE_DNG
	/** @brief @c Backend::AdobeDng 能力表：仅单帧 Load/Save（无多帧/算子）。 */
	template <>
	struct BackendTraits<Backend::AdobeDng>
	{
		using Pixels = std::tuple<CuGray, CuGray16, CuRGB, CuRGB16, CuRGB32f, CuRGBA, CuRGBA16>;
		using LoadPixels = std::tuple<CuGray, CuGray16, CuRGB, CuRGB16, CuRGB32f, CuRGBA, CuRGBA16>;
		using SavePixels = std::tuple<CuGray, CuGray16, CuRGB, CuRGB16, CuRGB32f, CuRGBA, CuRGBA16>;
		using MultiLoadPixels = std::tuple<>;
		using MultiSavePixels = std::tuple<>;
		using Ops = std::tuple<>;
		static constexpr NativeConvertEngine ConvertEngine = NativeConvertEngine::None;
	};
#endif

#ifdef CU_IMG_HAS_FFMPEG
	namespace Detail
	{
		using FFmpegPixels = std::tuple<CuGray, CuGray16, CuRGB, CuRGB16, CuRGB32f, CuRGBA, CuRGBA16, CuBGR>;
	}

	/** @brief @c Backend::FFmpeg 能力表：支持单帧/多帧 Load/Save、Resize/GaussianBlur 与 Sws 转换引擎。 */
	template <>
	struct BackendTraits<Backend::FFmpeg>
	{
		using Pixels = Detail::FFmpegPixels;
		using LoadPixels = Detail::FFmpegPixels;
		using SavePixels = Detail::FFmpegPixels;
		using MultiLoadPixels = Detail::FFmpegPixels;
		using MultiSavePixels = Detail::FFmpegPixels;
		using Ops = std::tuple<Detail::OpTag<Op::Resize>, Detail::OpTag<Op::GaussianBlur>>;
		static constexpr NativeConvertEngine ConvertEngine = NativeConvertEngine::Sws;
	};

#endif
}
