#pragma once

// CU_IMG_DIRECTXTEX_USE_WIC

#ifdef CU_IMG_DIRECTXTEX_USE_WIC
#include <wincodec.h>
#include <propvarutil.h>
#include <strsafe.h>
#endif

#include "File_Utility.hpp"
#include "Image.hpp"
#include "Convert/Convert.hpp"

#pragma comment(lib, "Propsys.lib")

namespace CuImg::Detail::DxTex
{
	namespace Api
	{
#ifdef CU_IMG_DIRECTXTEX_USE_WIC
		inline void Compress(ID3D11Device *pDevice,
			const DirectX::Image &srcImage,
			DXGI_FORMAT format,
			DirectX::TEX_COMPRESS_FLAGS compress,
			float alphaWeight,
			DirectX::ScratchImage &image)
		{
			CuImg__DxTex_WIN_API(DirectX::Compress(pDevice, srcImage, format, compress, alphaWeight, image));
		}
#endif

		inline void Compress(
			const DirectX::Image &srcImage,
			DXGI_FORMAT format,
			DirectX::TEX_COMPRESS_FLAGS compress,
			float alphaWeight,
			DirectX::ScratchImage &image)
		{
			CuImg__DxTex_WIN_API(DirectX::Compress(srcImage, format, compress, alphaWeight, image));
		}

		inline void Compress(const DirectX::Image *srcImages, size_t nimages,
							 const DirectX::TexMetadata &metadata,
							 DXGI_FORMAT format, DirectX::TEX_COMPRESS_FLAGS compress, float threshold,
							 DirectX::ScratchImage &cImages)
		{
			CuImg__DxTex_WIN_API(DirectX::Compress(srcImages, nimages, metadata, format, compress, threshold, cImages));
		}

		inline void Convert(
			const DirectX::Image &srcImage, DXGI_FORMAT format, DirectX::TEX_FILTER_FLAGS filter, float threshold,
			DirectX::ScratchImage &image)
		{
			CuImg__DxTex_WIN_API(DirectX::Convert(srcImage, format, filter, threshold, image));
		}

		inline void SaveToDDSFile(const DirectX::Image &image, DirectX::DDS_FLAGS flags, const wchar_t *szFile)
		{
			CuImg__DxTex_WIN_API(DirectX::SaveToDDSFile(image, flags, szFile));
		}

		inline void LoadFromDDSFile(const wchar_t *szFile, DirectX::DDS_FLAGS flags, DirectX::TexMetadata *metadata,
									DirectX::ScratchImage &image)
		{
			CuImg__DxTex_WIN_API(DirectX::LoadFromDDSFile(szFile, flags, metadata, image));
		}

		inline void LoadFromTGAFile(const wchar_t *szFile,
									DirectX::TGA_FLAGS flags,
									DirectX::TexMetadata *metadata, DirectX::ScratchImage &image)
		{
			CuImg__DxTex_WIN_API(DirectX::LoadFromTGAFile(szFile, flags, metadata, image));
		}

		inline void SaveToTGAFile(const DirectX::Image &image,
								  DirectX::TGA_FLAGS flags,
								  const wchar_t *szFile,
								  const DirectX::TexMetadata *metadata = nullptr)
		{
			CuImg__DxTex_WIN_API(DirectX::SaveToTGAFile(image, flags, szFile, metadata));
		}

		inline void LoadFromHDRFile(const wchar_t *szFile,
									DirectX::TexMetadata *metadata, DirectX::ScratchImage &image)
		{
			CuImg__DxTex_WIN_API(DirectX::LoadFromHDRFile(szFile, metadata, image));
		}

		inline void SaveToHDRFile(const DirectX::Image &image, const wchar_t *szFile)
		{
			CuImg__DxTex_WIN_API(DirectX::SaveToHDRFile(image, szFile));
		}

#ifdef CU_IMG_DIRECTXTEX_USE_WIC
		inline void LoadFromWICFile(const wchar_t *szFile,
									DirectX::WIC_FLAGS flags, DirectX::TexMetadata *metadata,
									DirectX::ScratchImage &image,
									std::function<void(IWICMetadataQueryReader *)> getMQR = nullptr)
		{
			CuImg__DxTex_WIN_API(DirectX::LoadFromWICFile(szFile, flags, metadata, image, getMQR));
		}

		inline void SaveToWICFile(const DirectX::Image &image,
								  DirectX::WIC_FLAGS flags, REFGUID guidContainerFormat,
								  const wchar_t *szFile, const GUID *targetFormat = nullptr,
								  std::function<void(IPropertyBag2 *)> setCustomProps = nullptr)
		{
			CuImg__DxTex_WIN_API(
				DirectX::SaveToWICFile(image, flags, guidContainerFormat, szFile, targetFormat, setCustomProps));
		}
#endif
	}

	enum class WicParam
	{
		Other,
		JPEG,
		JPEGXR,
		BMP,
		PNG,
		HDPhoto,
		TIFF
	};

#ifdef CU_IMG_DIRECTXTEX_USE_WIC
	inline void DirectXTexWicLoadInfo(IWICMetadataQueryReader *reader,
									  decltype(DirectXTexImageContext::LoadInfo::WicProps) &dict)
	{
		for (const auto &kv : CuEnum::Values<DirectXTexImageContext::PhotoProp>())
		{
			const auto k = CuStr::FormatW("System.Photo.{}", CuEnum::ToString(kv));

			PROPVARIANT value;
			PropVariantInit(&value);
			const auto clear = [&]()
			{
				return PropVariantClear(&value);
			};

			try
			{
				auto hr = reader->GetMetadataByName(k.c_str(), &value);
				if (FAILED(hr))
				{
					clear();
					if (hr != WINCODEC_ERR_PROPERTYNOTFOUND && hr != WINCODEC_ERR_PROPERTYNOTSUPPORTED)
						OutputDebugStringW(std::filesystem::path(CuStr::Combine(
																	CuImg_DirectXTexException(u8"[IWICMetadataQueryReader::GetMetadataByName] ", ErrStr(hr)).what()))
											  .wstring()
											  .c_str());
					continue;
				}

				DirectXTexImageContext::PropType val;
				bool isEmpty = false;

				switch (value.vt)
				{
#define CuImg__MakeVtBastType(InfoType, WinType)                                                \
	{                                                                                    \
		DirectXTexImageContext::InfoType v;                                                   \
		hr = PropVariantTo##WinType(value, &v);                                          \
		if (FAILED(hr))                                                                  \
			throw CuImg_DirectXTexException(u8"[PropVariantTo" #WinType "] ", ErrStr(hr)); \
		val.emplace<DirectXTexImageContext::InfoType>(v);                                     \
	}

				case VT_I1:
					val.emplace<DirectXTexImageContext::VtI1>(value.cVal);
					break;
				case VT_UI1:
					val.emplace<DirectXTexImageContext::VtUi1>(value.bVal);
					break;

				case VT_I2:
					CuImg__MakeVtBastType(VtI2, Int16);
					break;
				case VT_UI2:
					CuImg__MakeVtBastType(VtUi2, UInt16);
					break;

				case VT_I4:
					CuImg__MakeVtBastType(VtI4, Int32);
					break;
				case VT_UI4:
					CuImg__MakeVtBastType(VtUi4, UInt32);
					break;

				case VT_I8:
					CuImg__MakeVtBastType(VtI8, Int64);
					break;
				case VT_UI8:
					CuImg__MakeVtBastType(VtUi8, UInt64);
					break;

				case VT_BOOL:
				{
					BOOL v;
					hr = PropVariantToBoolean(value, &v);
					if (FAILED(hr))
						throw CuImg_DirectXTexException(u8"[PropVariantToBoolean] ", ErrStr(hr));
					val.emplace<DirectXTexImageContext::VtBool>(v);
				}
				break;

				case VT_R4:
					val.emplace<DirectXTexImageContext::VtR4>(value.fltVal);
					break;

				case VT_R8:
					CuImg__MakeVtBastType(VtR8, Double);
					break;

				case VT_LPWSTR:
				case VT_BSTR:
				{
					PWSTR pszValue;
					hr = PropVariantGetStringElem(value, 0, &pszValue);
					if (FAILED(hr))
						throw CuImg_DirectXTexException(u8"[PropVariantGetStringElem] ", ErrStr(hr));
					val.emplace<DirectXTexImageContext::VtWStr>(pszValue);
					CoTaskMemFree(pszValue);
				}
				break;

				case VT_VECTOR | VT_LPWSTR:
				case VT_VECTOR | VT_BSTR:
				case VT_ARRAY | VT_LPWSTR:
				case VT_ARRAY | VT_BSTR:
				{
					DirectXTexImageContext::VtWStrArray buf;
					const auto cElem = PropVariantGetElementCount(value);
					for (UINT iElem = 0; iElem < cElem; ++iElem)
					{
						PWSTR pszValue;
						hr = PropVariantGetStringElem(value, iElem, &pszValue);
						if (FAILED(hr))
							throw CuImg_DirectXTexException(u8"[PropVariantGetStringElem] ", ErrStr(hr));

						buf.emplace_back(pszValue);
						CoTaskMemFree(pszValue);
					}
					val.emplace<DirectXTexImageContext::VtWStrArray>(std::move(buf));
				}
				break;

				case VT_DATE:
				case VT_FILETIME:
				{
					FILETIME ftModified;
					hr = PropVariantToFileTime(value, PSTF_LOCAL, &ftModified);
					if (FAILED(hr))
						throw CuImg_DirectXTexException(u8"[PropVariantToFileTime] ", ErrStr(hr));

					val.emplace<DirectXTexImageContext::VtTime>(std::chrono::file_clock::duration(
						static_cast<int64_t>(ftModified.dwHighDateTime) << 32 | ftModified.dwLowDateTime));
				}
				break;

				case VT_ARRAY | VT_UI1:
				case VT_VECTOR | VT_UI1:
				{
					const auto cElem = PropVariantGetElementCount(value);
					DirectXTexImageContext::VtUi1Array buf(cElem);
					CuAssert(buf.size() < UINT_MAX);
					hr = PropVariantToBuffer(value, buf.data(), static_cast<UINT>(buf.size()));
					if (FAILED(hr))
						throw CuImg_DirectXTexException(u8"[PropVariantToBuffer] ", ErrStr(hr));
					val.emplace<DirectXTexImageContext::VtUi1Array>(std::move(buf));
				}
				break;
				case VT_BLOB:
				{
					DirectXTexImageContext::VtUi1Array buf(value.blob.cbSize);
					std::copy_n(value.blob.pBlobData, buf.size(), buf.begin());
					val.emplace<DirectXTexImageContext::VtUi1Array>(std::move(buf));
				}
				break;

				default:
					isEmpty = true;
					OutputDebugStringW(
						std::filesystem::path(CuStr::Combine("ignore PROPVARIANT type: 0x",
															 CuConv::ToString(value.vt, 16).value()))
							.wstring()
							.c_str());
					break;
				}

				if (!isEmpty)
					dict[kv] = std::move(val);
			}
			catch (const std::exception_ptr &e)
			{
				clear();
				std::rethrow_exception(e);
			}

			if (const auto hr = clear(); FAILED(hr))
				throw CuImg_DirectXTexException(u8"[PropVariantClear] ", ErrStr(hr));
		}
	}
#endif

	inline void DirectXTexLoadFile(const std::filesystem::path &path, MultiImageRGBA_DirectXTex &imgs)
	{
		auto &ctx = imgs.GetContext();
		const auto skipLoadWicProps = ctx.GetInfo().SkipLoadWicProps;

		DirectX::TexMetadata info{};
		DirectX::ScratchImage raw;
		HRESULT hr;

		if (const auto ext = CuStr::ToLower(path.extension().string()); IsDDS(ext))
		{
			Api::LoadFromDDSFile(path.wstring().c_str(), DirectX::DDS_FLAGS::DDS_FLAGS_NONE, &info, raw);
		}
		else if (IsHDR(ext))
		{
			Api::LoadFromHDRFile(path.wstring().c_str(), &info, raw);
		}
		else if (IsTGA(ext))
		{
			Api::LoadFromTGAFile(path.wstring().c_str(), DirectX::TGA_FLAGS_NONE, &info, raw);
		}
		else
		{
#ifdef CU_IMG_DIRECTXTEX_USE_WIC
			std::function<void(IWICMetadataQueryReader *)> mqr = nullptr;
			if (!skipLoadWicProps)
			{
				mqr = [&](IWICMetadataQueryReader *reader)
				{
					DirectXTexWicLoadInfo(reader, ctx.GetInfo().WicProps);
				};
			}
			Api::LoadFromWICFile(
				path.wstring().c_str(), DirectX::WIC_FLAGS_NONE, &info, raw, mqr);
#else
            throw Exception(u8"Unsupported Image Format");
#endif
		}

		ctx.GetInfo().SrcFmt = info.format;

		if (DirectX::IsPlanar(info.format))
		{
			DirectX::ScratchImage nonPlanared;
			hr = ConvertToSinglePlane(*raw.GetImages(), nonPlanared);
			if (FAILED(hr))
			{
				throw Exception(u8"LoadFromDDSFile error");
			}
			raw = std::move(nonPlanared);
		}

		if (raw.GetImages()->format != DXGI_FORMAT_R8G8B8A8_UNORM)
		{
			if (DirectX::IsCompressed(raw.GetImages()->format))
			{
				DirectX::ScratchImage decompressed;
				hr = DirectX::Decompress(*raw.GetImages(), DXGI_FORMAT_R8G8B8A8_UNORM, decompressed);
				if (FAILED(hr))
				{
					throw Exception(u8"LoadFromDDSFile error");
				}
				raw = std::move(decompressed);
			}
			else
			{
				DirectX::ScratchImage converted;
				hr = DirectX::Convert(*raw.GetImages(),
									  DXGI_FORMAT_R8G8B8A8_UNORM,
									  DirectX::TEX_FILTER_FLAGS::TEX_FILTER_DEFAULT,
									  DirectX::TEX_THRESHOLD_DEFAULT, converted);
				if (FAILED(hr))
				{
					throw Exception(u8"Convert error");
				}

				raw = std::move(converted);
			}
		}

		ctx.Raw().Image = std::move(raw);
	}

	/** @brief 单图加载；多图文件只保留第一张。 */
	inline void DirectXTexLoadFile(const std::filesystem::path &path, ImageRGBA_DirectXTex &img)
	{
		MultiImageRGBA_DirectXTex multi{};
		multi.GetInfo().SkipLoadWicProps = img.GetInfo().SkipLoadWicProps;
		DirectXTexLoadFile(path, multi);
		img.GetInfo() = multi.GetInfo();
		img.GetParam() = multi.GetParam();
		img.GetContext().AdoptFirstOnly(std::move(multi.GetContext().Raw().Image));
	}

#ifdef CU_IMG_DIRECTXTEX_USE_WIC
	template <typename T>
	struct DirectXTexWicWriteVariant
	{
	};

#define CuImg__MakeWicWriteVariantBase(stdType, winType)                                              \
	template <>                                                                                \
	struct DirectXTexWicWriteVariant<stdType>                                                  \
	{                                                                                          \
		void operator()(VARIANT &var, const stdType &val)                                      \
		{                                                                                      \
			const auto hr = InitVariantFrom##winType(val, &var);                               \
			if (FAILED(hr))                                                                    \
				throw CuImg_DirectXTexException(u8"[InitVariantFrom" #winType "] ", ErrStr(hr)); \
		}                                                                                      \
	}

#define CuImg__MakeWicWriteVariantBaseArray(stdType, winType)                                                 \
	template <>                                                                                        \
	struct DirectXTexWicWriteVariant<stdType>                                                          \
	{                                                                                                  \
		void operator()(VARIANT &var, const stdType &val)                                              \
		{                                                                                              \
			const auto hr = InitVariantFrom##winType(val.data(), static_cast<UINT>(val.size()), &var); \
			if (FAILED(hr))                                                                            \
				throw CuImg_DirectXTexException(u8"[InitVariantFrom" #winType "] ", ErrStr(hr));         \
		}                                                                                              \
	}

#define CuImg__MakeWicWriteVariantEnumUi1(enumType)                         \
	template <>                                                      \
	struct DirectXTexWicWriteVariant<enumType>                       \
	{                                                                \
		void operator()(VARIANT &var, const enumType &val)           \
		{                                                            \
			DirectXTexWicWriteVariant<uint8_t>{}(var, (uint8_t)val); \
		}                                                            \
	}

#define CuImg__MakeWicWriteVariantOptional(stdType)                             \
	template <>                                                          \
	struct DirectXTexWicWriteVariant<std::optional<stdType>>             \
	{                                                                    \
		void operator()(VARIANT &var, const std::optional<stdType> &val) \
		{                                                                \
			if (val.has_value())                                         \
				DirectXTexWicWriteVariant<stdType>{}(var, *val);         \
			else                                                         \
				var.vt = VT_NULL;                                        \
		}                                                                \
	}

#define CuImg__MakeWicWriteVariantRaw(stdType, varType, varMember)     \
	template <>                                                 \
	struct DirectXTexWicWriteVariant<stdType>                   \
	{                                                           \
		void operator()(VARIANT &var, const stdType &val) const \
		{                                                       \
			var.varMember = val;                                \
			var.vt = varType;                                   \
		}                                                       \
	}

	CuImg__MakeWicWriteVariantRaw(std::int8_t, VT_I1, cVal);

	CuImg__MakeWicWriteVariantRaw(std::uint8_t, VT_UI1, bVal);

	CuImg__MakeWicWriteVariantBase(std::int16_t, Int16);

	CuImg__MakeWicWriteVariantBase(std::uint16_t, UInt16);

	CuImg__MakeWicWriteVariantBase(std::int32_t, Int32);

	CuImg__MakeWicWriteVariantBase(std::uint32_t, UInt32);

	CuImg__MakeWicWriteVariantBase(std::int64_t, Int64);

	CuImg__MakeWicWriteVariantBase(std::uint64_t, UInt64);

	CuImg__MakeWicWriteVariantRaw(float, VT_R4, fltVal);

	CuImg__MakeWicWriteVariantBase(double, Double);

	CuImg__MakeWicWriteVariantBaseArray(DirectXTexImageContext::VtUi1Array, Buffer);

	template <>
	struct DirectXTexWicWriteVariant<DirectXTexImageContext::VtWStr>
	{
		void operator()(VARIANT &var, const DirectXTexImageContext::VtWStr &val) const
		{
			if (const auto hr = InitVariantFromString(val.c_str(), &var); FAILED(hr))
				throw CuImg_DirectXTexException(u8"[InitVariantFromString] ", ErrStr(hr));
		}
	};

	template <>
	struct DirectXTexWicWriteVariant<DirectXTexImageContext::VtWStrArray>
	{
		void operator()(VARIANT &var, const DirectXTexImageContext::VtWStrArray &val) const
		{
			std::vector<const wchar_t *> data{};
			for (const auto &str : val)
			{
				data.push_back(str.data());
			}
			if (const auto hr = InitVariantFromStringArray(data.data(), static_cast<ULONG>(data.size()), &var); FAILED(hr))
				throw CuImg_DirectXTexException(u8"[InitVariantFromStringArray] ", ErrStr(hr));
		}
	};

	CuImg__MakeWicWriteVariantBase(bool, Boolean);

	template <>
	struct DirectXTexWicWriteVariant<DirectXTexImageContext::VtTime>
	{
		void operator()(VARIANT &var, const DirectXTexImageContext::VtTime &val) const
		{
			const auto ts = val.time_since_epoch().count();
			const FILETIME ft{static_cast<DWORD>(ts & 0xffffffff), static_cast<DWORD>(ts >> 32)};
			if (const auto hr = InitVariantFromFileTime(&ft, &var); FAILED(hr))
				throw CuImg_DirectXTexException(u8"[InitVariantFromFileTime] ", ErrStr(hr));
		}
	};

	template <>
	struct DirectXTexWicWriteVariant<std::array<std::uint32_t, 64>>
	{
		void operator()(VARIANT &var, const std::array<std::uint32_t, 64> &val) const
		{
			const auto hr = InitVariantFromUInt32Array(reinterpret_cast<const ULONG *>(val.data()), (ULONG)val.size(), &var);
			if (FAILED(hr))
				throw CuImg_DirectXTexException(u8"[InitVariantFromUInt32Array] ", ErrStr(hr));
		}
	};

	CuImg__MakeWicWriteVariantOptional(std::uint8_t);

	CuImg__MakeWicWriteVariantOptional(std::uint16_t);

	using DxTexUInt32Array = std::array<std::uint32_t, 64>;
	CuImg__MakeWicWriteVariantOptional(DxTexUInt32Array);

	CuImg__MakeWicWriteVariantEnumUi1(WICBitmapTransformOptions);

	CuImg__MakeWicWriteVariantEnumUi1(WICJpegYCrCbSubsamplingOption);

	CuImg__MakeWicWriteVariantEnumUi1(WICPngFilterOption);

	CuImg__MakeWicWriteVariantEnumUi1(WICTiffCompressionOption);


	template <typename T>
	void DirectXTexWicWriteProp(IPropertyBag2 *pb, std::wstring key, const T &val)
	{
		PROPBAG2 pairKey{0};
		pairKey.pstrName = key.data();

		VARIANT pairValue;
		VariantInit(&pairValue);
		const auto clear = [&]()
		{
			return VariantClear(&pairValue);
		};
		try
		{
			DirectXTexWicWriteVariant<T>{}(pairValue, val);
			if (pairValue.vt != VT_NULL)
			{
				if (const auto hr = pb->Write(1, &pairKey, &pairValue); FAILED(hr))
					throw CuImg_DirectXTexException(u8"[IPropertyBag2::Write] ", ErrStr(hr));
			}
		}
		catch (const std::exception_ptr &e)
		{
			clear();
			std::rethrow_exception(e);
		}
		if (const auto hr = clear(); FAILED(hr))
			throw CuImg_DirectXTexException(u8"[VariantClear] ", ErrStr(hr));
	}

	template <typename T>
	decltype(auto) DirectXTexRangeAssertContinueQ(const std::optional<T> &v)
	{
		return v.has_value();
	}

	template <typename T>
	decltype(auto) DirectXTexRangeAssertContinueQ(const T &v)
	{
		return true;
	}

	template <typename T>
	decltype(auto) DirectXTexRangeAssertValues(const std::optional<T> &v)
	{
		return *v;
	}

	template <typename T>
	decltype(auto) DirectXTexRangeAssertValues(const T &v)
	{
		return v;
	}

	inline void DirectXTexWicSaveParam(IPropertyBag2 *pb, const DirectXTexImageContext::SaveParam &params,
									   const WicParam codec)
	{
#define CuImg__MakeWriteProp(codec, prop) DirectXTexWicWriteProp(pb, L"" #prop, params.codec.prop)
#define CuImg__RangeAssert(codec, prop, beg, end)                                                                                           \
	{                                                                                                                                \
		if (const auto rv = params.codec.prop; DirectXTexRangeAssertContinueQ(rv))                                                   \
		{                                                                                                                            \
			if (const auto v = DirectXTexRangeAssertValues(rv); v < (beg) || v > (end))                                              \
				throw CuImg_DirectXTexException(u8"CuImg__RangeAssert: " #beg " <= " #codec "." #prop "(", CuStr::ToU8String(v), u8") <= " #end); \
		}                                                                                                                            \
	}

		switch (codec)
		{
		case WicParam::BMP:
			CuImg__MakeWriteProp(BMP, EnableV5Header32bppBGRA);
			break;

		case WicParam::HDPhoto:
			CuImg__RangeAssert(HDPhoto, ImageQuality, 0.f, 1.f);
			CuImg__RangeAssert(HDPhoto, Quality, 1, 255);
			CuImg__RangeAssert(HDPhoto, Overlap, 0, 2);
			CuImg__RangeAssert(HDPhoto, Subsampling, 0, 3);
			CuImg__RangeAssert(HDPhoto, HorizontalTileSlices, 0, 4095);
			CuImg__RangeAssert(HDPhoto, VerticalTileSlices, 0, 4095);
			CuImg__RangeAssert(HDPhoto, AlphaQuality, 1, 255);
			CuImg__RangeAssert(HDPhoto, ImageDataDiscard, 0, 3);
			CuImg__RangeAssert(HDPhoto, AlphaDataDiscard, 0, 4);

			CuImg__MakeWriteProp(HDPhoto, ImageQuality);
			CuImg__MakeWriteProp(HDPhoto, Lossless);
			CuImg__MakeWriteProp(HDPhoto, BitmapTransform);
			CuImg__MakeWriteProp(HDPhoto, UseCodecOptions);
			CuImg__MakeWriteProp(HDPhoto, Quality);
			CuImg__MakeWriteProp(HDPhoto, Overlap);
			CuImg__MakeWriteProp(HDPhoto, Subsampling);
			CuImg__MakeWriteProp(HDPhoto, HorizontalTileSlices);
			CuImg__MakeWriteProp(HDPhoto, VerticalTileSlices);
			CuImg__MakeWriteProp(HDPhoto, FrequencyOrder);
			CuImg__MakeWriteProp(HDPhoto, InterleavedAlpha);
			CuImg__MakeWriteProp(HDPhoto, AlphaQuality);
			CuImg__MakeWriteProp(HDPhoto, CompressedDomainTranscode);
			CuImg__MakeWriteProp(HDPhoto, ImageDataDiscard);
			CuImg__MakeWriteProp(HDPhoto, AlphaDataDiscard);
			CuImg__MakeWriteProp(HDPhoto, IgnoreOverlap);
			break;

		case WicParam::JPEG:
			CuImg__RangeAssert(JPEG, ImageQuality, 0.f, 1.f);

			CuImg__MakeWriteProp(JPEG, ImageQuality);
			CuImg__MakeWriteProp(JPEG, BitmapTransform);
			CuImg__MakeWriteProp(JPEG, Luminance);
			CuImg__MakeWriteProp(JPEG, Chrominance);
			CuImg__MakeWriteProp(JPEG, JpegYCrCbSubsampling);
			CuImg__MakeWriteProp(JPEG, SuppressApp0);
			break;

		case WicParam::JPEGXR:
			CuImg__RangeAssert(JPEGXR, AlphaDataDiscard, 0, 4);
			CuImg__RangeAssert(JPEGXR, AlphaQuality, 1, 255);
			CuImg__RangeAssert(JPEGXR, HorizontalTileSlices, 0, 4095);
			CuImg__RangeAssert(JPEGXR, ImageDataDiscard, 0, 3);
			CuImg__RangeAssert(JPEGXR, ImageQuality, 0.f, 1.f);
			CuImg__RangeAssert(JPEGXR, Overlap, 0, 4);
			CuImg__RangeAssert(JPEGXR, Quality, 1, 255);
			CuImg__RangeAssert(JPEGXR, Subsampling, 0, 3);
			CuImg__RangeAssert(JPEGXR, VerticalTileSlices, 0, 4095);

			CuImg__MakeWriteProp(JPEGXR, AlphaDataDiscard);
			CuImg__MakeWriteProp(JPEGXR, AlphaQuality);
			CuImg__MakeWriteProp(JPEGXR, BitmapTransform);
			CuImg__MakeWriteProp(JPEGXR, CompressedDomainTranscode);
			CuImg__MakeWriteProp(JPEGXR, FrequencyOrder);
			CuImg__MakeWriteProp(JPEGXR, HorizontalTileSlices);
			CuImg__MakeWriteProp(JPEGXR, IgnoreOverlap);
			CuImg__MakeWriteProp(JPEGXR, ImageDataDiscard);
			CuImg__MakeWriteProp(JPEGXR, ImageQuality);
			CuImg__MakeWriteProp(JPEGXR, InterleavedAlpha);
			CuImg__MakeWriteProp(JPEGXR, Lossless);
			CuImg__MakeWriteProp(JPEGXR, Overlap);
			CuImg__MakeWriteProp(JPEGXR, ProgressiveMode);
			CuImg__MakeWriteProp(JPEGXR, Quality);
			CuImg__MakeWriteProp(JPEGXR, StreamOnly);
			CuImg__MakeWriteProp(JPEGXR, Subsampling);
			CuImg__MakeWriteProp(JPEGXR, UseCodecOptions);
			CuImg__MakeWriteProp(JPEGXR, VerticalTileSlices);
			break;

		case WicParam::PNG:
			CuImg__MakeWriteProp(PNG, InterlaceOption);
			CuImg__MakeWriteProp(PNG, FilterOption);
			break;

		case WicParam::TIFF:
			CuImg__RangeAssert(TIFF, CompressionQuality, 0.f, 1.f);

			CuImg__MakeWriteProp(TIFF, CompressionQuality);
			CuImg__MakeWriteProp(TIFF, TiffCompressionMethod);
			break;

		default:
			break;
		}

		for (const auto &pair : params.WicProps)
		{
			std::visit([&](const auto &val)
					   { DirectXTexWicWriteProp(pb, CuStr::FormatW("System.Photo.{}", CuEnum::ToString(pair.first)),
												val); },
					   pair.second);
		}
	}
#endif

	inline void DirectXTexSaveFile(const std::filesystem::path &path, const MultiImageRGBA_DirectXTex &imgs)
	{
		if (imgs.Empty())
			throw CuImg_DirectXTexException(u8"DirectXTexSaveFile: empty image");

		const auto ext = CuStr::ToLower(path.extension().string());
		const auto &param = imgs.GetContext().GetParam();
		const auto *src = imgs.Raw().Image.GetImages();

		DirectX::ScratchImage premulted{};
		DirectX::ScratchImage compressed{};
		DirectX::ScratchImage conved{};

		auto const *ptr = src;

		if (param.TexAlphaModePremultiplied)
		{
			DirectX::PremultiplyAlpha(*ptr, DirectX::TEX_PMALPHA_DEFAULT, premulted);
			ptr = premulted.GetImages();
		}

		if (DirectX::IsCompressed(param.DestFmt))
		{
#ifdef CU_IMG_DIRECTXTEX_USE_WIC
			if (param.CompressDevice)
			{
				Api::Compress(param.CompressDevice, *ptr, param.DestFmt,
							  DirectX::TEX_COMPRESS_DEFAULT, 1.0f, compressed);
			}
			else
#endif
			{
				Api::Compress(*ptr, param.DestFmt, DirectX::TEX_COMPRESS_DEFAULT, 1.0f, compressed);
			}
			ptr = compressed.GetImages();
		}

		if (param.DestFmt != ptr->format)
		{
			Api::Convert(*ptr, param.DestFmt, DirectX::TEX_FILTER_DEFAULT, DirectX::TEX_THRESHOLD_DEFAULT,
						 conved);
			ptr = conved.GetImages();
		}

		if (IsDDS(ext))
		{
			Api::SaveToDDSFile(*ptr, DirectX::DDS_FLAGS::DDS_FLAGS_NONE, path.wstring().c_str());
		}
		else if (IsHDR(ext))
		{
			Api::SaveToHDRFile(*ptr, path.wstring().c_str());
		}
		else if (IsTGA(ext))
		{
			Api::SaveToTGAFile(*ptr, DirectX::TGA_FLAGS_NONE, path.wstring().c_str());
		}
		else
		{
#ifdef CU_IMG_DIRECTXTEX_USE_WIC
			const GUID *codec;
			auto wicParam = WicParam::Other;

			if (IsBMP(ext))
			{
				wicParam = WicParam::BMP;
				codec = &GetWICCodec(DirectX::WIC_CODEC_BMP);
			}
			else if (IsJPEG(ext))
			{
				wicParam = WicParam::JPEG;
				codec = &GetWICCodec(DirectX::WIC_CODEC_JPEG);
			}
			else if (IsPNG(ext))
			{
				wicParam = WicParam::PNG;
				codec = &GetWICCodec(DirectX::WIC_CODEC_PNG);
			}
			else if (IsTIFF(ext))
			{
				wicParam = WicParam::TIFF;
				codec = &GetWICCodec(DirectX::WIC_CODEC_TIFF);
			}
			else if (IsGIF(ext))
			{
				codec = &GetWICCodec(DirectX::WIC_CODEC_GIF);
			}
			else if (IsWMP(ext))
			{
				wicParam = WicParam::HDPhoto;
				codec = &GetWICCodec(DirectX::WIC_CODEC_WMP);
			}
			else if (IsJPEG_XR(ext))
			{
				wicParam = WicParam::JPEGXR;
				codec = &GetWICCodec(DirectX::WIC_CODEC_WMP);
			}
			else if (IsICO(ext))
			{
				codec = &GetWICCodec(DirectX::WIC_CODEC_ICO);
			}
			else if (IsHEIF(ext))
			{
				codec = &GetWICCodec(DirectX::WIC_CODEC_HEIF);
			}
			else if (IsDNG(ext))
			{
				codec = &GUID_ContainerFormatAdng;
			}
			else if (IsWEBP(ext))
			{
				codec = &GUID_ContainerFormatWebp;
			}
			else if (IsRAW(ext))
			{
				codec = &GUID_ContainerFormatRaw;
			}
			else
			{
				throw Exception(u8"Unsupported Image Format");
			}
			Api::SaveToWICFile(*ptr, DirectX::WIC_FLAGS_NONE, *codec, path.wstring().c_str(), param.WicFmt,
							   [&](IPropertyBag2 *pb)
							   {
								   DirectXTexWicSaveParam(pb, param, wicParam);
							   });
#else
            throw Exception(u8"Unsupported Image Format");
#endif
		}
	}

	/** @brief 单图保存（内部转多图路径，始终只有一帧）。 */
	inline void DirectXTexSaveFile(const std::filesystem::path &path, const ImageRGBA_DirectXTex &img)
	{
		if (img.Empty())
			throw CuImg_DirectXTexException(u8"DirectXTexSaveFile: empty image");

		MultiImageRGBA_DirectXTex multi{};
		multi.GetInfo() = img.GetInfo();
		multi.GetParam() = img.GetParam();
		multi.GetContext().Create(1, img.Width(), img.Height());
		const auto rowBytes = img.Width() * CuRGBA::ColorSize();
		auto *dst = multi.GetContext().Raw().Image.GetImages();
		if (!dst || !dst->pixels)
			throw CuImg_DirectXTexException(u8"DirectXTexSaveFile: empty ScratchImage");
		for (size_t y = 0; y < img.Height(); ++y)
			std::memcpy(dst->pixels + y * dst->rowPitch, img.DataBytes() + y * img.Linesize(), rowBytes);
		DirectXTexSaveFile(path, multi);
	}
}
