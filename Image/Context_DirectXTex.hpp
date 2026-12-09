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

#include "../Enum/Enum.hpp"
#include "../String/String.hpp"
#include "../Assert/Assert.hpp"

namespace CuImg
{
    enum class DirectXTexLang : DWORD { Default = 0, EN_US = 0x0409 };

	static struct 
	{
        DirectXTexLang LangId = DirectXTexLang::Default;
	} DirectXTexConfig;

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

		    // Always use the wide API: err is wstring, and Qt/wx may or may not define UNICODE.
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

CuEnum_MakeEnumSpec(CuImg::Detail::DxTex, WicPhotoProp);

#include <algorithm>
#include <memory>

namespace CuImg
{
	/** @brief DirectXTex 多图中的单帧 RGBA 子图。 */
	struct DirectXTexSubContext : IImageContext<DirectXTexSubContext, CuRGBA>
	{
		using VtI1 = std::int8_t;
		using VtUi1 = std::uint8_t;
		using VtI2 = std::int16_t;
		using VtUi2 = std::uint16_t;
		using VtI4 = std::int32_t;
		using VtUi4 = std::uint32_t;
		using VtI8 = std::int64_t;
		using VtUi8 = std::uint64_t;
		using VtR4 = float;
		using VtR8 = double;
		using VtUi1Array = std::vector<VtUi1>;
		using VtWStr = std::wstring;
		using VtWStrArray = std::vector<VtWStr>;
		using VtBool = bool;
		using VtTime = std::chrono::file_clock::time_point;

		using PhotoProp = Detail::DxTex::WicPhotoProp;
		using PropType = std::variant<
			VtI1, VtUi1, VtI2, VtUi2, VtI4, VtUi4, VtI8, VtUi8, VtR4, VtR8, VtUi1Array, VtWStr, VtWStrArray, VtBool, VtTime>;

		struct LoadInfo
		{
			bool SkipLoadWicProps = false;
			DXGI_FORMAT SrcFmt = DXGI_FORMAT_R8G8B8A8_UNORM;
			std::unordered_map<PhotoProp, PropType> WicProps{};
		};

		struct SaveParam
		{
			DXGI_FORMAT DestFmt = DXGI_FORMAT_R8G8B8A8_UNORM;
			bool TexAlphaModePremultiplied = false;
#ifdef CU_IMG_DIRECTXTEX_USE_WIC
			ID3D11Device *CompressDevice = nullptr;
#endif
			GUID *WicFmt = nullptr;
#ifdef CU_IMG_DIRECTXTEX_USE_WIC
			struct WicJPEG
			{
				float ImageQuality = 0.9f;
				WICBitmapTransformOptions BitmapTransform = WICBitmapTransformRotate0;
				std::optional<std::array<std::uint32_t, 64>> Luminance{};
				std::optional<std::array<std::uint32_t, 64>> Chrominance{};
				WICJpegYCrCbSubsamplingOption JpegYCrCbSubsampling = WICJpegYCrCbSubsampling420;
				bool SuppressApp0 = false;
			} JPEG{};

			struct WicJPEGXR
			{
				std::optional<std::uint8_t> AlphaDataDiscard{};
				std::uint8_t AlphaQuality = 1;
				WICBitmapTransformOptions BitmapTransform = WICBitmapTransformRotate0;
				bool CompressedDomainTranscode = true;
				bool FrequencyOrder = true;
				std::optional<std::uint16_t> HorizontalTileSlices{};
				bool IgnoreOverlap = false;
				std::uint8_t ImageDataDiscard = 0;
				float ImageQuality = 0.9f;
				bool InterleavedAlpha = false;
				bool Lossless = false;
				std::uint8_t Overlap = 1;
				bool ProgressiveMode = false;
				std::uint8_t Quality = 1;
				bool StreamOnly = false;
				std::optional<std::uint8_t> Subsampling{};
				bool UseCodecOptions = false;
				std::optional<std::uint16_t> VerticalTileSlices{};
			} JPEGXR{};

			struct WicHDPhoto
			{
				float ImageQuality = 0.9f;
				bool Lossless = false;
				WICBitmapTransformOptions BitmapTransform = WICBitmapTransformRotate0;
				bool UseCodecOptions = false;
				std::uint8_t Quality = 10;
				std::uint8_t Overlap = 1;
				std::optional<std::uint8_t> Subsampling{};
				std::optional<std::uint16_t> HorizontalTileSlices{};
				std::optional<std::uint16_t> VerticalTileSlices{};
				bool FrequencyOrder = true;
				bool InterleavedAlpha = false;
				std::uint8_t AlphaQuality = 1;
				bool CompressedDomainTranscode = true;
				std::uint8_t ImageDataDiscard = 0;
				std::optional<std::uint8_t> AlphaDataDiscard{};
				bool IgnoreOverlap = false;
			} HDPhoto{};

			struct WicTIFF
			{
				float CompressionQuality = 0.0;
				WICTiffCompressionOption TiffCompressionMethod = WICTiffCompressionDontCare;
			} TIFF{};

			struct WicPNG
			{
				bool InterlaceOption = false;
				WICPngFilterOption FilterOption = WICPngFilterUnspecified;
			} PNG{};

			struct WicBMP
			{
				bool EnableV5Header32bppBGRA = false;
			} BMP{};
#endif
			std::unordered_map<PhotoProp, PropType> WicProps{};
		};

		struct RawData
		{
			DirectX::ScratchImage Image{};
			LoadInfo Info{};
			SaveParam Param{};
		};

		std::shared_ptr<RawData> raw{};
		size_t Index = 0;

		void EnsureRaw()
		{
			if (!raw)
				raw = std::make_shared<RawData>();
		}

		[[nodiscard]] std::shared_ptr<RawData> &Raw()
		{
			EnsureRaw();
			return raw;
		}
		[[nodiscard]] const std::shared_ptr<RawData> &Raw() const { return raw; }

		[[nodiscard]] const LoadInfo &GetInfo() const
		{
			const_cast<DirectXTexSubContext *>(this)->EnsureRaw();
			return raw->Info;
		}
		[[nodiscard]] LoadInfo &GetInfo()
		{
			EnsureRaw();
			return raw->Info;
		}
		[[nodiscard]] const SaveParam &GetParam() const
		{
			const_cast<DirectXTexSubContext *>(this)->EnsureRaw();
			return raw->Param;
		}
		[[nodiscard]] SaveParam &GetParam()
		{
			EnsureRaw();
			return raw->Param;
		}

		void Create(const size_t, const size_t)
		{
			throw CuImg_StdException(u8"DirectXTexSubContext::Create is not supported");
		}

		[[nodiscard]] const DirectX::Image *GetDxImage() const
		{
			if (!raw || Index >= raw->Image.GetImageCount())
				return nullptr;
			return raw->Image.GetImages() + Index;
		}

		[[nodiscard]] const std::uint8_t *DataBytes() const
		{
			const auto *img = GetDxImage();
			return img ? img->pixels : nullptr;
		}
		[[nodiscard]] std::uint8_t *DataBytes()
		{
			const auto *img = GetDxImage();
			return img ? const_cast<std::uint8_t *>(img->pixels) : nullptr;
		}
		[[nodiscard]] size_t Width() const
		{
			const auto *img = GetDxImage();
			return img ? img->width : 0;
		}
		[[nodiscard]] size_t Height() const
		{
			const auto *img = GetDxImage();
			return img ? img->height : 0;
		}
		[[nodiscard]] size_t Linesize() const
		{
			const auto *img = GetDxImage();
			return img ? img->rowPitch : 0;
		}
		[[nodiscard]] size_t Size() const { return Linesize() * Height(); }
		[[nodiscard]] size_t Count() const { return Width() * Height(); }
		[[nodiscard]] bool Empty() const { return GetDxImage() == nullptr; }
	};

	/** @brief DirectXTex 多图容器（ScratchImage 等）。 */
	struct DirectXTexContext : IMultiImageContext<DirectXTexContext, DirectXTexSubContext>,
							   IMultiCreateable<DirectXTexContext>
	{
		std::shared_ptr<DirectXTexSubContext::RawData> raw{};

		DirectXTexContext() = default;
		DirectXTexContext(const DirectXTexContext &other) { copyFrom(other); }
		DirectXTexContext &operator=(const DirectXTexContext &other)
		{
			if (this != &other)
				copyFrom(other);
			return *this;
		}
		DirectXTexContext(DirectXTexContext &&) noexcept = default;
		DirectXTexContext &operator=(DirectXTexContext &&) noexcept = default;

		void EnsureRaw()
		{
			if (!raw)
				raw = std::make_shared<DirectXTexSubContext::RawData>();
		}

		[[nodiscard]] std::shared_ptr<DirectXTexSubContext::RawData> &Raw()
		{
			EnsureRaw();
			return raw;
		}
		[[nodiscard]] const std::shared_ptr<DirectXTexSubContext::RawData> &Raw() const { return raw; }

		[[nodiscard]] const DirectXTexSubContext::LoadInfo &GetInfo() const
		{
			const_cast<DirectXTexContext *>(this)->EnsureRaw();
			return raw->Info;
		}
		[[nodiscard]] DirectXTexSubContext::LoadInfo &GetInfo()
		{
			EnsureRaw();
			return raw->Info;
		}
		[[nodiscard]] const DirectXTexSubContext::SaveParam &GetParam() const
		{
			const_cast<DirectXTexContext *>(this)->EnsureRaw();
			return raw->Param;
		}
		[[nodiscard]] DirectXTexSubContext::SaveParam &GetParam()
		{
			EnsureRaw();
			return raw->Param;
		}

		void Create(const size_t n, const size_t width, const size_t height)
		{
			EnsureRaw();
			if (const auto hr = raw->Image.Initialize2D(DXGI_FORMAT_R8G8B8A8_UNORM, width, height, n, 1); FAILED(hr))
				throw CuImg_DirectXTexException(u8"[ScratchImage::Initialize2D] ", Detail::DxTex::ErrStr(hr));
		}

		[[nodiscard]] size_t Size() const { return raw ? raw->Image.GetImageCount() : 0; }
		[[nodiscard]] bool Empty() const { return Size() == 0; }

		[[nodiscard]] DirectXTexSubContext At(const size_t index)
		{
			if (index >= Size())
				throw CuImg_StdException(u8"DirectXTexContext index out of range");
			DirectXTexSubContext sub{};
			sub.raw = raw;
			sub.Index = index;
			return sub;
		}
		[[nodiscard]] DirectXTexSubContext At(const size_t index) const
		{
			return const_cast<DirectXTexContext *>(this)->At(index);
		}

	private:
		void copyFrom(const DirectXTexContext &other)
		{
			if (!other.raw || other.raw->Image.GetImageCount() == 0)
			{
				raw.reset();
				return;
			}
			raw = std::make_shared<DirectXTexSubContext::RawData>();
			raw->Info = other.raw->Info;
			raw->Param = other.raw->Param;
			const auto &meta = other.raw->Image.GetMetadata();
			if (const auto hr = raw->Image.Initialize(meta); FAILED(hr))
				throw CuImg_DirectXTexException(u8"[ScratchImage::Initialize] ", Detail::DxTex::ErrStr(hr));
			const auto *srcImages = other.raw->Image.GetImages();
			auto *dstImages = raw->Image.GetImages();
			const auto n = other.raw->Image.GetImageCount();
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
