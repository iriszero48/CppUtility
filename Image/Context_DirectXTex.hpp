#pragma once

/**
 * @file Context_DirectXTex.hpp
 * @brief DirectXTex 多图/子图上下文。
 *
 * @par 启用宏
 * - @c CU_IMG_HAS_DIRECTXTEX
 * - Windows 下默认定义 @c CU_IMG_DIRECTXTEX_USE_WIC ；可用 @c CU_IMG_DIRECTXTEX_DISABLE_WIC 关闭 WIC。
 *
 * @note 依赖 DirectXTex 头/库；WIC 路径还需 Windows 编解码组件。
 */

// CU_IMG_DIRECTXTEX_DISABLE_WIC

#ifdef CU_IMG_HAS_DIRECTXTEX

#include "IContext.hpp"
#include "ImageView.hpp"
#include "Exception.hpp"

#include <chrono>
#include <cstring>
#include <set>
#include <string_view>
#include <variant>

#ifdef CU_UTIL_PLATFORM_WINDOWS
#define CU_IMG_DIRECTXTEX_USE_WIC
#endif

#ifdef CU_IMG_DIRECTXTEX_DISABLE_WIC
#undef CU_IMG_DIRECTXTEX_USE_WIC
#endif

#ifdef CU_IMG_DIRECTXTEX_USE_WIC

#ifdef CU_UTIL_PLATFORM_WINDOWS
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#endif
#include <wincodec.h>
#endif

#include <DirectXTex.h>

// vcpkg DirectX/SAL 在非分析构建下将 `__pre`/`__post` 定义为空宏，会破坏 libstdc++ `<regex>`（`auto& __pre = ...`）。
#ifdef __pre
#undef __pre
#endif
#ifdef __post
#undef __post
#endif

#include "../Enum/Enum.hpp"
#include "../String/String.hpp"
#include "../Assert/Assert.hpp"

namespace CuImg
{
    /** @brief WIC/元数据语言标识（Win32 @c LANGID ）。 */
    enum class DirectXTexLang : DWORD
    {
        Default = 0,   /**< 默认语言 */
        EN_US = 0x0409 /**< 美式英语 */
    };

    /** @brief DirectXTex 全局配置（进程内单例式变量）。 */
	static struct DirectXTexConfigData
	{
        DirectXTexLang LangId = DirectXTexLang::Default; /**< [inout] WIC 属性读取语言 */
	} DirectXTexConfig; /**< [inout] 进程内 DirectXTex/WIC 选项 */

    namespace Detail::DxTex
    {
#pragma region WicPhotoProp
        CuEnum_MakeEnumDef(WicPhotoProp,
                    Aperture,
                    ApertureDenominator,
                    ApertureNumerator,
                    Brightness,
                    BrightnessDenominator,
                    BrightnessNumerator,
                    CameraManufacturer,
                    CameraModel,
                    CameraSerialNumber,
                    Contrast,
                    ContrastText,
                    DateTaken,
                    DigitalZoom,
                    DigitalZoomDenominator,
                    DigitalZoomNumerator,
                    EXIFVersion,
                    Event,
                    ExposureBias,
                    ExposureBiasDenominator,
                    ExposureBiasNumerator,
                    ExposureIndex,
                    ExposureIndexDenominator,
                    ExposureIndexNumerator,
                    ExposureProgram,
                    ExposureProgramText,
                    ExposureTime,
                    ExposureTimeDenominator,
                    ExposureTimeNumerator,
                    FNumber,
                    FNumberDenominator,
                    FNumberNumerator,
                    Flash,
                    FlashEnergy,
                    FlashEnergyDenominator,
                    FlashEnergyNumerator,
                    FlashManufacturer,
                    FlashModel,
                    FlashText,
                    FocalLength,
                    FocalLengthDenominator,
                    FocalLengthInFilm,
                    FocalLengthNumerator,
                    FocalPlaneXResolution,
                    FocalPlaneXResolutionDenominator,
                    FocalPlaneXResolutionNumerator,
                    FocalPlaneYResolution,
                    FocalPlaneYResolutionDenominator,
                    FocalPlaneYResolutionNumerator,
                    GainControl,
                    GainControlDenominator,
                    GainControlNumerator,
                    GainControlText,
                    ISOSpeed,
                    LensManufacturer,
                    LensModel,
                    LightSource,
                    MakerNote,
                    MakerNoteOffset,
                    MaxAperture,
                    MaxApertureDenominator,
                    MaxApertureNumerator,
                    MeteringMode,
                    MeteringModeText,
                    Orientation,
                    OrientationText,
                    PeopleNames,
                    PhotometricInterpretation,
                    PhotometricInterpretationText,
                    ProgramMode,
                    ProgramModeText,
                    RelatedSoundFile,
                    Saturation,
                    SaturationText,
                    Sharpness,
                    SharpnessText,
                    ShutterSpeed,
                    ShutterSpeedDenominator,
                    ShutterSpeedNumerator,
                    SubjectDistance,
                    SubjectDistanceDenominator,
                    SubjectDistanceNumerator,
                    TagViewAggregate,
                    TranscodedForSync,
                    WhiteBalance,
                    WhiteBalanceText);
#pragma endregion WicPhotoProp

	    inline std::u8string ErrStr(const HRESULT hr)
	    {
#ifdef CU_IMG_DIRECTXTEX_USE_WIC
		    std::wstring err = CuStr::CombineW("Error 0x", std::hex, static_cast<uint32_t>(hr), ": ");

		    LPWSTR errorText = nullptr;

		    FormatMessageW(
			    FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_IGNORE_INSERTS,
			    nullptr,
			    hr,
			    CuUtil::ToUnderlying(DirectXTexConfig.LangId),
			    reinterpret_cast<LPWSTR>(&errorText),
			    0,
			    nullptr);

		    if (nullptr != errorText)
		    {
			    err.append(errorText);

			    LocalFree(errorText);

			    return CuStr::ToU8String(err);
		    }

            return CuStr::FormatU8("{}unknown error(FormatMessage got an error: 0x{})", err,
                CuStr::Combine(std::hex, std::setw(8), std::setfill('0'), GetLastError()));
#else
            return CuStr::ToU8String(CuStr::Combine("Error 0x", std::hex, static_cast<uint32_t>(hr)));
#endif
	    }

        template <size_t S>
        constexpr std::array<char8_t, S> GetFunctionName(const std::array<char, S>& str)
        {
            size_t pos = 0;
            for (; pos < S - 1; ++pos)
            {
                if (str[pos] == '(') break;
            }

            std::array<char8_t, S> buf{};
            for (size_t i = 0; i < pos; ++i)
            {
                buf[i] = static_cast<char8_t>(str[i]);
            }
            buf[pos] = 0;

            return buf;
        }

        namespace Api
        {
#define CuImg__DxTex_WIN_API(expr)              \
    if (const auto hr = expr; FAILED(hr))       \
    throw CuImg_DirectXTexException(std::u8string_view(GetFunctionName(CuUtil::String::ToBuffer(#expr)).data()), u8": ", ErrStr(hr))

#ifdef CU_IMG_DIRECTXTEX_USE_WIC
            inline void CoInitializeEx(LPVOID pvReserved, DWORD dwCoInit)
            {
                CuImg__DxTex_WIN_API(::CoInitializeEx(pvReserved, dwCoInit));
            }
#endif
        }

        [[maybe_unused]] static bool Init = []()
        {
#ifdef CU_IMG_DIRECTXTEX_USE_WIC
            Api::CoInitializeEx(nullptr, COINIT_MULTITHREADED);
#endif
            return true;
        }();
    }
}

/** @cond CuImgDxTexEnumMacro */
CuEnum_MakeEnumSpec(CuImg::Detail::DxTex, WicPhotoProp);
/** @endcond */

#include <algorithm>
#include <memory>
#include <type_traits>
#include <utility>

namespace CuImg
{
	/** @brief DirectXTex WIC 元数据与多帧 ScratchImage 存储类型。 */
	struct DirectXTexWicTypes
	{
		using VtI1 = std::int8_t; /**< WIC 属性标量类型 */
		using VtUi1 = std::uint8_t; /**< WIC 无符号 8 位 */
		using VtI2 = std::int16_t; /**< WIC 16 位有符号 */
		using VtUi2 = std::uint16_t; /**< WIC 16 位无符号 */
		using VtI4 = std::int32_t; /**< WIC 32 位有符号 */
		using VtUi4 = std::uint32_t; /**< WIC 32 位无符号 */
		using VtI8 = std::int64_t; /**< WIC 64 位有符号 */
		using VtUi8 = std::uint64_t; /**< WIC 64 位无符号 */
		using VtR4 = float; /**< WIC 单精度 */
		using VtR8 = double; /**< WIC 双精度 */
		using VtUi1Array = std::vector<VtUi1>; /**< WIC 字节数组属性 */
		using VtWStr = std::wstring; /**< WIC 宽字符串 */
		using VtWStrArray = std::vector<VtWStr>; /**< WIC 宽字符串数组 */
		using VtBool = bool; /**< WIC 布尔属性 */
		using VtTime = std::chrono::file_clock::time_point; /**< WIC 时间属性 */

		using PhotoProp = Detail::DxTex::WicPhotoProp; /**< WIC 照片属性键 */
		using PropType = std::variant<
			VtI1, VtUi1, VtI2, VtUi2, VtI4, VtUi4, VtI8, VtUi8, VtR4, VtR8, VtUi1Array, VtWStr, VtWStrArray, VtBool, VtTime>; /**< WIC 属性值联合 */

		/** @brief DirectXTex 加载侧元数据与格式。 */
		struct LoadInfo
		{
			bool SkipLoadWicProps = false; /**< [in] 为 true 时不读取 WIC 照片属性 */
			DXGI_FORMAT SrcFmt = DXGI_FORMAT_R8G8B8A8_UNORM; /**< [out] 源纹理格式 */
			std::unordered_map<PhotoProp, PropType> WicProps{}; /**< [out] WIC 照片属性表 */
		};

		/** @brief DirectXTex 保存与压缩选项。 */
		struct SaveParam
		{
			DXGI_FORMAT DestFmt = DXGI_FORMAT_R8G8B8A8_UNORM; /**< [in] 目标 DXGI 格式 */
			bool TexAlphaModePremultiplied = false;           /**< [in] Alpha 是否预乘 */
#ifdef CU_IMG_DIRECTXTEX_USE_WIC
			ID3D11Device *CompressDevice = nullptr; /**< [in] WIC 压缩用 D3D 设备 */
#endif
			GUID *WicFmt = nullptr; /**< [in] WIC 容器 GUID；空则按扩展名 */
#ifdef CU_IMG_DIRECTXTEX_USE_WIC
			/** @brief JPEG 编码器选项（保存前由调用方填写）。 */
			struct WicJPEG
			{
				float ImageQuality = 0.9f; /**< [in] 图像质量 0–1 */
				WICBitmapTransformOptions BitmapTransform = WICBitmapTransformRotate0; /**< [in] 旋转变换 */
				std::optional<std::array<std::uint32_t, 64>> Luminance{}; /**< [in] 可选亮度量化表 */
				std::optional<std::array<std::uint32_t, 64>> Chrominance{}; /**< [in] 可选色度量化表 */
				WICJpegYCrCbSubsamplingOption JpegYCrCbSubsampling = WICJpegYCrCbSubsampling420; /**< [in] 色度抽样 */
				bool SuppressApp0 = false; /**< [in] 是否抑制 APP0 */
			} JPEG{}; /**< [in] JPEG 保存选项 */

			/** @brief JPEG XR 编码器选项。 */
			struct WicJPEGXR
			{
				std::optional<std::uint8_t> AlphaDataDiscard{}; /**< [in] Alpha 数据丢弃级别 */
				std::uint8_t AlphaQuality = 1; /**< [in] Alpha 质量 */
				WICBitmapTransformOptions BitmapTransform = WICBitmapTransformRotate0; /**< [in] 旋转变换 */
				bool CompressedDomainTranscode = true; /**< [in] 压缩域转码 */
				bool FrequencyOrder = true; /**< [in] 频率优先 */
				std::optional<std::uint16_t> HorizontalTileSlices{}; /**< [in] 水平分片 */
				bool IgnoreOverlap = false; /**< [in] 忽略重叠 */
				std::uint8_t ImageDataDiscard = 0; /**< [in] 图像数据丢弃级别 */
				float ImageQuality = 0.9f; /**< [in] 图像质量 */
				bool InterleavedAlpha = false; /**< [in] 交错 Alpha */
				bool Lossless = false; /**< [in] 无损 */
				std::uint8_t Overlap = 1; /**< [in] 重叠级别 */
				bool ProgressiveMode = false; /**< [in] 渐进模式 */
				std::uint8_t Quality = 1; /**< [in] 质量档 */
				bool StreamOnly = false; /**< [in] 仅流式 */
				std::optional<std::uint8_t> Subsampling{}; /**< [in] 抽样 */
				bool UseCodecOptions = false; /**< [in] 使用编解码器选项 */
				std::optional<std::uint16_t> VerticalTileSlices{}; /**< [in] 垂直分片 */
			} JPEGXR{}; /**< [in] JPEG XR 保存选项 */

			/** @brief HD Photo 编码器选项。 */
			struct WicHDPhoto
			{
				float ImageQuality = 0.9f; /**< [in] 图像质量 */
				bool Lossless = false; /**< [in] 无损 */
				WICBitmapTransformOptions BitmapTransform = WICBitmapTransformRotate0; /**< [in] 旋转变换 */
				bool UseCodecOptions = false; /**< [in] 使用编解码器选项 */
				std::uint8_t Quality = 10; /**< [in] 质量档 */
				std::uint8_t Overlap = 1; /**< [in] 重叠级别 */
				std::optional<std::uint8_t> Subsampling{}; /**< [in] 抽样 */
				std::optional<std::uint16_t> HorizontalTileSlices{}; /**< [in] 水平分片 */
				std::optional<std::uint16_t> VerticalTileSlices{}; /**< [in] 垂直分片 */
				bool FrequencyOrder = true; /**< [in] 频率优先 */
				bool InterleavedAlpha = false; /**< [in] 交错 Alpha */
				std::uint8_t AlphaQuality = 1; /**< [in] Alpha 质量 */
				bool CompressedDomainTranscode = true; /**< [in] 压缩域转码 */
				std::uint8_t ImageDataDiscard = 0; /**< [in] 图像数据丢弃 */
				std::optional<std::uint8_t> AlphaDataDiscard{}; /**< [in] Alpha 数据丢弃 */
				bool IgnoreOverlap = false; /**< [in] 忽略重叠 */
			} HDPhoto{}; /**< [in] HD Photo 保存选项 */

			/** @brief TIFF 编码器选项。 */
			struct WicTIFF
			{
				float CompressionQuality = 0.0; /**< [in] 压缩质量 */
				WICTiffCompressionOption TiffCompressionMethod = WICTiffCompressionDontCare; /**< [in] 压缩方法 */
			} TIFF{}; /**< [in] TIFF 保存选项 */

			/** @brief PNG 编码器选项。 */
			struct WicPNG
			{
				bool InterlaceOption = false; /**< [in] 是否交错 */
				WICPngFilterOption FilterOption = WICPngFilterUnspecified; /**< [in] 滤波 */
			} PNG{}; /**< [in] PNG 保存选项 */

			/** @brief BMP 编码器选项。 */
			struct WicBMP
			{
				bool EnableV5Header32bppBGRA = false; /**< [in] 是否写 V5 头 32bpp BGRA */
			} BMP{}; /**< [in] BMP 保存选项 */
#endif
			std::unordered_map<PhotoProp, PropType> WicProps{}; /**< [in] 保存时写入的 WIC 照片属性 */
		};

		/** @brief 多帧共享 @c ScratchImage 与 Info/Param 。 */
		struct RawData
		{
			DirectX::ScratchImage Image{}; /**< [inout] DirectXTex 图像栈 */
			LoadInfo Info{}; /**< [inout] 加载元数据 */
			SaveParam Param{}; /**< [inout] 保存参数 */
		};

	};

	/** @brief DirectXTex @c DirectX::Resize 选项（单图）。 */
	struct DirectXTexResizeOptions
	{
		DirectX::TEX_FILTER_FLAGS Filter = DirectX::TEX_FILTER_DEFAULT; /**< [in] @c DirectX::Resize 滤波标志 */
	};

	/**
	 * @brief DirectXTex 拥有型单图上下文（固定 1 张；多图数据经 @c AdoptFirstOnly 只保留第一张）。
	 */
	struct DirectXTexImageContext : IImageContext<DirectXTexImageContext, CuRGBA>,
									ICreateable<DirectXTexImageContext>,
									IResizeable<DirectXTexImageContext>
	{
		using LoadInfo = DirectXTexWicTypes::LoadInfo; /**< 加载信息类型 */
		using SaveParam = DirectXTexWicTypes::SaveParam; /**< 保存参数类型 */
		using VtI1 = DirectXTexWicTypes::VtI1;
		using VtUi1 = DirectXTexWicTypes::VtUi1;
		using VtI2 = DirectXTexWicTypes::VtI2;
		using VtUi2 = DirectXTexWicTypes::VtUi2;
		using VtI4 = DirectXTexWicTypes::VtI4;
		using VtUi4 = DirectXTexWicTypes::VtUi4;
		using VtI8 = DirectXTexWicTypes::VtI8;
		using VtUi8 = DirectXTexWicTypes::VtUi8;
		using VtR4 = DirectXTexWicTypes::VtR4;
		using VtR8 = DirectXTexWicTypes::VtR8;
		using VtUi1Array = DirectXTexWicTypes::VtUi1Array;
		using VtWStr = DirectXTexWicTypes::VtWStr;
		using VtWStrArray = DirectXTexWicTypes::VtWStrArray;
		using VtBool = DirectXTexWicTypes::VtBool;
		using VtTime = DirectXTexWicTypes::VtTime;
		using PhotoProp = DirectXTexWicTypes::PhotoProp;
		using PropType = DirectXTexWicTypes::PropType;

		DirectX::ScratchImage Image{}; /**< [inout] 单帧 ScratchImage */
		LoadInfo Info{}; /**< [inout] 加载元数据 */
		SaveParam Param{}; /**< [inout] 保存参数 */

		/** @brief 默认构造空上下文。 */
		DirectXTexImageContext() = default;
		/** @brief 深拷贝（仅保留第一张）。 @param[in] other 源上下文 */
		DirectXTexImageContext(const DirectXTexImageContext &other) { copyFrom(other); }
		/** @brief 深拷贝赋值。 @param[in] other 源上下文 @return *this */
		DirectXTexImageContext &operator=(const DirectXTexImageContext &other)
		{
			if (this != &other)
				copyFrom(other);
			return *this;
		}
		/** @brief 移动构造。 */
		DirectXTexImageContext(DirectXTexImageContext &&) noexcept = default;
		/** @brief 移动赋值。 @return *this */
		DirectXTexImageContext &operator=(DirectXTexImageContext &&) noexcept = default;

		/**
		 * @brief 分配空白单帧 RGBA8。
		 * @param[in] width 宽度
		 * @param[in] height 高度
		 */
		void Create(const size_t width, const size_t height)
		{
			if (const auto hr = Image.Initialize2D(DXGI_FORMAT_R8G8B8A8_UNORM, width, height, 1, 1); FAILED(hr))
				throw CuImg_DirectXTexException(u8"[ScratchImage::Initialize2D] ", Detail::DxTex::ErrStr(hr));
		}

		/**
		 * @brief 接管 ScratchImage；若多于一张则只拷贝第一张。
		 * @param[in] src 源 ScratchImage（可多帧）
		 */
		void AdoptFirstOnly(DirectX::ScratchImage &&src)
		{
			const auto *imgs = src.GetImages();
			const auto count = src.GetImageCount();
			if (!imgs || count == 0)
			{
				Image = DirectX::ScratchImage{};
				return;
			}
			if (count == 1)
			{
				Image = std::move(src);
				return;
			}
			const auto &first = imgs[0];
			DirectX::ScratchImage one{};
			if (const auto hr = one.Initialize2D(first.format, first.width, first.height, 1, 1); FAILED(hr))
				throw CuImg_DirectXTexException(u8"AdoptFirstOnly: Initialize2D failed ", Detail::DxTex::ErrStr(hr));
			auto *dst = one.GetImages();
			if (!dst || !dst->pixels || !first.pixels)
				throw CuImg_DirectXTexException(u8"AdoptFirstOnly: empty pixels");
			const auto rowBytes = first.width * CuRGBA::ColorSize();
			for (size_t y = 0; y < first.height; ++y)
				std::memcpy(dst->pixels + y * dst->rowPitch, first.pixels + y * first.rowPitch, rowBytes);
			Image = std::move(one);
		}

		/** @brief 后端原生 ScratchImage。 @return 见 @brief 。 */
		[[nodiscard]] const DirectX::ScratchImage &Raw() const { return Image; }
		/** @brief 后端原生 ScratchImage。 @return 见 @brief 。 */
		[[nodiscard]] DirectX::ScratchImage &Raw() { return Image; }

		/** @brief 加载侧信息。 @return 见 @brief 。 */
		[[nodiscard]] const LoadInfo &GetInfo() const { return Info; }
		/** @brief 加载侧信息。 @return 见 @brief 。 */
		[[nodiscard]] LoadInfo &GetInfo() { return Info; }
		/** @brief 保存参数。 @return 见 @brief 。 */
		[[nodiscard]] const SaveParam &GetParam() const { return Param; }
		/** @brief 保存参数。 @return 见 @brief 。 */
		[[nodiscard]] SaveParam &GetParam() { return Param; }

		/** @brief 首张 @c DirectX::Image 指针（空图返回 @c nullptr ）。 @return 见 @brief 。 */
		[[nodiscard]] const DirectX::Image *GetDxImage() const
		{
			return Image.GetImageCount() > 0 ? Image.GetImages() : nullptr;
		}

		/** @brief 像素区起始字节指针（只读）。 @return 见 @brief 。 */
		[[nodiscard]] const std::uint8_t *DataBytes() const
		{
			const auto *img = GetDxImage();
			return img ? img->pixels : nullptr;
		}
		/** @brief 像素区起始字节指针（可写）。 @return 见 @brief 。 */
		[[nodiscard]] std::uint8_t *DataBytes()
		{
			const auto *img = GetDxImage();
			return img ? const_cast<std::uint8_t *>(img->pixels) : nullptr;
		}
		/** @brief 图像宽度（像素）。 @return 见 @brief 。 */
		[[nodiscard]] size_t Width() const
		{
			const auto *img = GetDxImage();
			return img ? img->width : 0;
		}
		/** @brief 图像高度（像素）。 @return 见 @brief 。 */
		[[nodiscard]] size_t Height() const
		{
			const auto *img = GetDxImage();
			return img ? img->height : 0;
		}
		/** @brief 单行字节跨度（ @c rowPitch ）。 @return 见 @brief 。 */
		[[nodiscard]] size_t Linesize() const
		{
			const auto *img = GetDxImage();
			return img ? img->rowPitch : 0;
		}
		/** @brief 像素区总字节数。 @return 见 @brief 。 */
		[[nodiscard]] size_t Size() const { return Linesize() * Height(); }
		/** @brief 像素总数。 @return 见 @brief 。 */
		[[nodiscard]] size_t Count() const { return Width() * Height(); }
		/** @brief 是否无有效图像数据。 @return 见 @brief 。 */
		[[nodiscard]] bool Empty() const { return GetDxImage() == nullptr; }

		/**
		 * @brief 以 @c *this 为源缩放到 @p w×@p h ，返回新上下文（默认选项；不修改 @c *this ）。
		 * @param[in] w 目标宽度
		 * @param[in] h 目标高度
		 * @return 新单图上下文
		 */
		[[nodiscard]] DirectXTexImageContext Resize(const size_t w, const size_t h) const
		{
			return Resize(w, h, DirectXTexResizeOptions{});
		}
		/**
		 * @brief 以 @c *this 为源缩放，返回新上下文（不修改 @c *this ）。
		 * @param[in] w 目标宽度
		 * @param[in] h 目标高度
		 * @param[in] opt 滤波选项
		 * @return 新单图上下文
		 */
		[[nodiscard]] DirectXTexImageContext Resize(const size_t w, const size_t h, const DirectXTexResizeOptions &opt) const
		{
			DirectXTexImageContext out{};
			Resize(out, w, h, opt);
			return out;
		}
		/** @brief 原地缩放 @c *this （源即自身，默认选项）。 @param[in] w 目标宽度 @param[in] h 目标高度 */
		void ResizeInplace(const size_t w, const size_t h) { ResizeInplace(w, h, DirectXTexResizeOptions{}); }
		/** @brief 原地缩放 @c *this 。 @param[in] w 目标宽度 @param[in] h 目标高度 @param[in] opt 缩放选项 */
		void ResizeInplace(const size_t w, const size_t h, const DirectXTexResizeOptions &opt)
		{
			DirectXTexImageContext tmp{};
			Resize(tmp, w, h, opt);
			*this = std::move(tmp);
		}
		/** @brief 以 @c *this 为源缩放写入 @p dest （默认选项；不修改 @c *this ）。 */
		template <typename DestCtx>
		void Resize(DestCtx &dest, const size_t w, const size_t h) const
		{
			Resize(dest, w, h, DirectXTexResizeOptions{});
		}
		/**
		 * @brief 以 @c *this 为源缩放写入 @p dest （不修改 @c *this ）；目标须为 @c DirectXTexImageContext 。
		 * @tparam DestCtx 目标上下文
		 * @param[out] dest 输出上下文
		 * @param[in] w 目标宽度
		 * @param[in] h 目标高度
		 * @param[in] opt 缩放选项
		 */
		template <typename DestCtx>
		void Resize(DestCtx &dest, const size_t w, const size_t h, const DirectXTexResizeOptions &opt) const
		{
			static_assert(std::is_same_v<DestCtx, DirectXTexImageContext>,
						  "DirectXTexImageContext::Resize dest must be DirectXTexImageContext");
			resizeInto(*this, dest, w, h, opt);
		}
		/**
		 * @brief 以连续缓冲 @p src 为源缩放写入 @c *this 。
		 * @tparam SrcCtx 连续源上下文
		 * @param[in] src 源图像
		 * @param[in] w 目标宽度
		 * @param[in] h 目标高度
		 * @param[in] opt 缩放选项
		 */
		template <typename SrcCtx>
			requires ContinuousBufferContext<SrcCtx>
		void ResizeInplace(const SrcCtx &src, const size_t w, const size_t h, const DirectXTexResizeOptions &opt = {})
		{
			if (w == 0 || h == 0)
				throw CuImg_DirectXTexException(u8"DirectXTexImageContext::Resize: zero size");
			DirectXTexImageContext tmpSrc{};
			tmpSrc.Create(src.Width(), src.Height());
			const auto rowBytes = src.Width() * CuRGBA::ColorSize();
			for (size_t y = 0; y < src.Height(); ++y)
				std::memcpy(tmpSrc.DataBytes() + y * tmpSrc.Linesize(), src.DataBytes() + y * src.Linesize(), rowBytes);
			resizeInto(tmpSrc, *this, w, h, opt);
		}

	private:
		static void resizeInto(const DirectXTexImageContext &src, DirectXTexImageContext &dest, const size_t w,
							   const size_t h, const DirectXTexResizeOptions &opt)
		{
			if (w == 0 || h == 0)
				throw CuImg_DirectXTexException(u8"DirectXTexImageContext::Resize: zero size");
			const auto *images = src.Image.GetImages();
			const auto &meta = src.Image.GetMetadata();
			if (!images || src.Image.GetImageCount() == 0)
				throw CuImg_DirectXTexException(u8"DirectXTexImageContext::Resize: empty ScratchImage");

			DirectX::ScratchImage resized{};
			const auto hr = DirectX::Resize(images, src.Image.GetImageCount(), meta, w, h, opt.Filter, resized);
			if (FAILED(hr))
				throw CuImg_DirectXTexException(u8"DirectXTexImageContext::Resize: DirectX::Resize failed");
			dest.AdoptFirstOnly(std::move(resized));
		}

		void copyFrom(const DirectXTexImageContext &other)
		{
			Info = other.Info;
			Param = other.Param;
			if (other.Empty())
			{
				Image = DirectX::ScratchImage{};
				return;
			}
			const auto *imgs = other.Image.GetImages();
			DirectX::ScratchImage multi{};
			const auto &meta = other.Image.GetMetadata();
			if (const auto hr = multi.Initialize(meta); FAILED(hr))
				throw CuImg_DirectXTexException(u8"[ScratchImage::Initialize] ", Detail::DxTex::ErrStr(hr));
			const auto n = other.Image.GetImageCount();
			auto *dstImages = multi.GetImages();
			for (size_t i = 0; i < n; ++i)
			{
				if (!imgs[i].pixels || !dstImages[i].pixels)
					continue;
				std::memcpy(dstImages[i].pixels, imgs[i].pixels, imgs[i].slicePitch);
			}
			AdoptFirstOnly(std::move(multi));
		}
	};

	/** @brief DirectXTex 多图容器（ScratchImage 等）。 */
	struct MultiDirectXTexContext : IMultiImageContext<MultiDirectXTexContext, ImageView<CuRGBA>>,
							   IMultiCreateable<MultiDirectXTexContext>
	{
		using LoadInfo = DirectXTexWicTypes::LoadInfo; /**< 加载信息类型 */
		using SaveParam = DirectXTexWicTypes::SaveParam; /**< 保存参数类型 */

		/** @brief 默认构造空容器。 */
		MultiDirectXTexContext() = default;
		/** @brief 深拷贝 ScratchImage 。 @param[in] other 源容器 */
		MultiDirectXTexContext(const MultiDirectXTexContext &other) { copyFrom(other); }
		/** @brief 深拷贝赋值。 @param[in] other 源容器 @return *this */
		MultiDirectXTexContext &operator=(const MultiDirectXTexContext &other)
		{
			if (this != &other)
				copyFrom(other);
			return *this;
		}
		/** @brief 移动构造。 */
		MultiDirectXTexContext(MultiDirectXTexContext &&) noexcept = default;
		/** @brief 移动赋值。 @return *this */
		MultiDirectXTexContext &operator=(MultiDirectXTexContext &&) noexcept = default;

		/** @brief 可写多图 @c RawData 。 @return 见 @brief 。 */
		[[nodiscard]] DirectXTexWicTypes::RawData &Raw() { return raw_; }
		/** @brief 只读多图 @c RawData 。 @return 见 @brief 。 */
		[[nodiscard]] const DirectXTexWicTypes::RawData &Raw() const { return raw_; }

		/** @brief 加载侧信息。 @return 见 @brief 。 */
		[[nodiscard]] const LoadInfo &GetInfo() const { return raw_.Info; }
		/** @brief 加载侧信息。 @return 见 @brief 。 */
		[[nodiscard]] LoadInfo &GetInfo() { return raw_.Info; }
		/** @brief 保存参数。 @return 见 @brief 。 */
		[[nodiscard]] const SaveParam &GetParam() const { return raw_.Param; }
		/** @brief 保存参数。 @return 见 @brief 。 */
		[[nodiscard]] SaveParam &GetParam() { return raw_.Param; }

		/**
		 * @brief 初始化 @p n 层 RGBA8 @c ScratchImage 。
		 * @param[in] n 纹理层/帧数
		 * @param[in] width 宽度
		 * @param[in] height 高度
		 */
		void Create(const size_t n, const size_t width, const size_t height)
		{
			if (const auto hr = raw_.Image.Initialize2D(DXGI_FORMAT_R8G8B8A8_UNORM, width, height, n, 1); FAILED(hr))
				throw CuImg_DirectXTexException(u8"[ScratchImage::Initialize2D] ", Detail::DxTex::ErrStr(hr));
		}

		/** @brief 帧/层数。 @return 见 @brief 。 */
		[[nodiscard]] size_t Size() const { return raw_.Image.GetImageCount(); }
		/** @brief 是否无有效图像数据。 @return 见 @brief 。 */
		[[nodiscard]] bool Empty() const { return Size() == 0; }

		/**
		 * @brief 取得第 @p index 层/帧子图。
		 * @param[in] index 子图索引
		 * @return @c ImageView
		 */
		[[nodiscard]] ImageView<CuRGBA> At(const size_t index)
		{
			if (index >= Size())
				throw CuImg_StdException(u8"MultiDirectXTexContext index out of range");
			const auto *imgs = raw_.Image.GetImages();
			if (!imgs)
				return {};
			const auto &img = imgs[index];
			if (!img.pixels)
				return {};
			return ImageView<CuRGBA>(const_cast<std::uint8_t *>(img.pixels), img.width, img.height, img.rowPitch);
		}
		/** @brief 只读取得帧视图。 @param[in] index 索引 @return @c ConstImageView */
		[[nodiscard]] ConstImageView<CuRGBA> At(const size_t index) const
		{
			if (index >= Size())
				throw CuImg_StdException(u8"MultiDirectXTexContext index out of range");
			const auto *imgs = raw_.Image.GetImages();
			if (!imgs)
				return {};
			const auto &img = imgs[index];
			if (!img.pixels)
				return {};
			return ConstImageView<CuRGBA>(img.pixels, img.width, img.height, img.rowPitch);
		}

	private:
		DirectXTexWicTypes::RawData raw_{};

		void copyFrom(const MultiDirectXTexContext &other)
		{
			if (other.Empty())
			{
				raw_ = {};
				return;
			}
			raw_.Info = other.raw_.Info;
			raw_.Param = other.raw_.Param;
			const auto &meta = other.raw_.Image.GetMetadata();
			if (const auto hr = raw_.Image.Initialize(meta); FAILED(hr))
				throw CuImg_DirectXTexException(u8"[ScratchImage::Initialize] ", Detail::DxTex::ErrStr(hr));
			const auto *srcImages = other.raw_.Image.GetImages();
			auto *dstImages = raw_.Image.GetImages();
			const auto n = other.raw_.Image.GetImageCount();
			for (size_t i = 0; i < n; ++i)
			{
				if (!srcImages[i].pixels || !dstImages[i].pixels)
					continue;
				std::memcpy(dstImages[i].pixels, srcImages[i].pixels, srcImages[i].slicePitch);
			}
		}
	};
}
#endif // CU_IMG_HAS_DIRECTXTEX
