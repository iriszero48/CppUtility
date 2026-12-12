#pragma once

#ifdef CU_IMG_HAS_ADOBE_DNG
#include "Image.hpp"
#include "Exception.hpp"

#include <dng_color_space.h>
#include <dng_exceptions.h>
#include <dng_file_stream.h>
#include <dng_host.h>
#include <dng_image_writer.h>
#include <dng_info.h>
#include <dng_negative.h>
#include <dng_pixel_buffer.h>
#include <dng_render.h>
#include <dng_simple_image.h>
#include <dng_tag_types.h>
#include <dng_tag_values.h>
#include <dng_xmp_sdk.h>

#include "../String/String.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <type_traits>
#include <vector>

namespace CuImg::Detail::AdobeDngDetail
{
	template <typename Chan>
	inline void CopyPlanesTo(const dng_image &src, dng_simple_image &dst, const uint32 dstPlanes)
	{
		const uint32 pixelType = PixelTypeForChan<Chan>();
		const dng_rect bounds = src.Bounds();
		const auto width = static_cast<std::size_t>(bounds.W());
		const auto height = static_cast<std::size_t>(bounds.H());
		const auto planes = src.Planes();

		dng_pixel_buffer srcBuf;
		srcBuf.fArea = bounds;
		srcBuf.fPlane = 0;
		srcBuf.fPlanes = planes;
		srcBuf.fPixelType = pixelType;
		srcBuf.fPixelSize = TagTypeSize(pixelType);
		srcBuf.fPlaneStep = 1;
		srcBuf.fColStep = static_cast<int32>(planes);
		srcBuf.fRowStep = static_cast<int32>(width * planes);

		std::vector<Chan> packed(width * height * planes);
		srcBuf.fData = packed.data();
		const_cast<dng_image &>(src).Get(srcBuf);

		dng_pixel_buffer dstBuf;
		dst.GetPixelBuffer(dstBuf);
		auto *out = static_cast<Chan *>(dstBuf.fData);
		const auto px = width * height;
		constexpr Chan kOpaque = std::is_floating_point_v<Chan> ? Chan(1) : std::numeric_limits<Chan>::max();

		if (dstPlanes == 4)
		{
			if (planes == 4)
			{
				std::copy_n(packed.data(), px * 4, out);
			}
			else if (planes == 3)
			{
				for (std::size_t i = 0; i < px; ++i)
				{
					out[i * 4 + 0] = packed[i * 3 + 0];
					out[i * 4 + 1] = packed[i * 3 + 1];
					out[i * 4 + 2] = packed[i * 3 + 2];
					out[i * 4 + 3] = kOpaque;
				}
			}
			else if (planes == 1)
			{
				for (std::size_t i = 0; i < px; ++i)
				{
					out[i * 4 + 0] = packed[i];
					out[i * 4 + 1] = packed[i];
					out[i * 4 + 2] = packed[i];
					out[i * 4 + 3] = kOpaque;
				}
			}
			else
			{
				throw CuImg_StdException(u8"Adobe DNG unsupported plane count");
			}
		}
		else if (dstPlanes == 3)
		{
			if (planes == 3)
			{
				std::copy_n(packed.data(), px * 3, out);
			}
			else if (planes == 4)
			{
				for (std::size_t i = 0; i < px; ++i)
				{
					out[i * 3 + 0] = packed[i * 4 + 0];
					out[i * 3 + 1] = packed[i * 4 + 1];
					out[i * 3 + 2] = packed[i * 4 + 2];
				}
			}
			else if (planes == 1)
			{
				for (std::size_t i = 0; i < px; ++i)
				{
					out[i * 3 + 0] = packed[i];
					out[i * 3 + 1] = packed[i];
					out[i * 3 + 2] = packed[i];
				}
			}
			else
			{
				throw CuImg_StdException(u8"Adobe DNG unsupported plane count");
			}
		}
		else if (dstPlanes == 1)
		{
			if (planes == 1)
			{
				std::copy_n(packed.data(), px, out);
			}
			else if (planes == 3 || planes == 4)
			{
				// Rec.601-ish luma from first three planes.
				for (std::size_t i = 0; i < px; ++i)
				{
					const auto r = static_cast<double>(packed[i * planes + 0]);
					const auto g = static_cast<double>(packed[i * planes + 1]);
					const auto b = static_cast<double>(packed[i * planes + 2]);
					const auto y = 0.299 * r + 0.587 * g + 0.114 * b;
					if constexpr (std::is_floating_point_v<Chan>)
						out[i] = static_cast<Chan>(y);
					else
						out[i] = static_cast<Chan>(y + 0.5);
				}
			}
			else
			{
				throw CuImg_StdException(u8"Adobe DNG unsupported plane count");
			}
		}
		else
		{
			throw CuImg_StdException(u8"Adobe DNG unsupported destination plane count");
		}
	}

	template <typename T>
	inline void MakeSaveImage(const Image<T, Backend::AdobeDng> &img, AutoPtr<dng_image> &outImg)
	{
		static_assert(IsSupportedPixel<T>, "AdobeDng MakeSaveImage: unsupported pixel type");

		using Chan = typename T::Type;
		const auto &ctx = img.GetContext();
		if (ctx.Empty() || !ctx.Data())
			throw CuImg_StdException(u8"Adobe DNG save: empty image");

		const auto width = ctx.Width();
		const auto height = ctx.Height();
		const dng_rect bounds(0, 0, static_cast<int32>(height), static_cast<int32>(width));
		constexpr uint32 savePlanes = (T::ComponentCount() == 1) ? 1u : 3u;
		const uint32 pixelType = PixelTypeForChan<Chan>();
		outImg.Reset(new dng_simple_image(bounds, savePlanes, pixelType, gDefaultDNGMemoryAllocator));
		auto *simple = dynamic_cast<dng_simple_image *>(outImg.Get());
		if (!simple)
			throw CuImg_StdException(u8"Adobe DNG save: failed to create image");

		dng_pixel_buffer dstBuf;
		simple->GetPixelBuffer(dstBuf);
		auto *out = static_cast<Chan *>(dstBuf.fData);
		const auto *src = ctx.template Data<Chan>();
		const auto px = width * height;

		if constexpr (T::ComponentCount() == 1)
		{
			std::copy_n(src, px, out);
		}
		else if constexpr (T::ComponentCount() == 3)
		{
			std::copy_n(src, px * 3, out);
		}
		else
		{
			for (std::size_t i = 0; i < px; ++i)
			{
				out[i * 3 + 0] = src[i * 4 + 0];
				out[i * 3 + 1] = src[i * 4 + 1];
				out[i * 3 + 2] = src[i * 4 + 2];
			}
		}
	}

	inline bool IsDngExtension(const std::filesystem::path &path)
	{
		const auto ext = CuStr::ToLower(path.extension().string());
		return ext == ".dng";
	}

	// dng_negative::Parse assumes info.fIFD[fMainIndex] is non-null; missing Raw IFD → AV.
	inline void ValidateDngInfoForNegativeParse(const dng_info &info)
	{
		if (!info.fShared.Get())
			throw CuImg_StdException(u8"Adobe DNG: missing shared block after PostParse");
		if (info.IFDCount() == 0)
			throw CuImg_StdException(u8"Adobe DNG: no IFDs after PostParse");
		if (info.fMainIndex < 0 || static_cast<uint32>(info.fMainIndex) >= info.IFDCount())
			throw CuImg_StdException(u8"Adobe DNG: invalid main IFD index");
		if (!info.fIFD[static_cast<size_t>(info.fMainIndex)])
			throw CuImg_StdException(u8"Adobe DNG: null main/raw IFD (cannot Parse negative)");
		if (!info.fIFD[0])
			throw CuImg_StdException(u8"Adobe DNG: null IFD0");
	}

	template <typename T>
	inline void AdobeDngLoadFile(const std::filesystem::path &path, Image<T, Backend::AdobeDng> &img)
	{
		static_assert(IsSupportedPixel<T>, "AdobeDngLoadFile: unsupported pixel type");
		using Chan = typename T::Type;
		try
		{
			dng_xmp_sdk::InitializeSDK();

			dng_file_stream stream(path.string().c_str(), false);
			dng_host host;
			dng_info info;
			info.Parse(host, stream);
			info.PostParse(host);
			ValidateDngInfoForNegativeParse(info);

			AutoPtr<dng_negative> negative(host.Make_dng_negative());
			negative->Parse(host, stream, info);
			negative->ReadStage1Image(host, stream, info);
			negative->SynchronizeMetadata();
			negative->BuildStage2Image(host);
			negative->BuildStage3Image(host);

			std::optional<dng_exif> loadedExif{};
			if (const auto *orig = negative->GetOriginalExif())
				loadedExif = *orig;
			else if (const auto *exif = negative->GetExif())
				loadedExif = *exif;

			dng_render render(host, *negative);
			if constexpr (T::ComponentCount() == 1)
				render.SetFinalSpace(dng_space_GrayGamma22::Get());
			else
				render.SetFinalSpace(dng_space_sRGB::Get());
			render.SetFinalPixelType(PixelTypeForChan<Chan>());
			AutoPtr<dng_image> finalImage(render.Render());
			if (!finalImage.Get())
				throw CuImg_StdException(u8"Adobe DNG render produced null image");

			const dng_rect bounds = finalImage->Bounds();
			const auto width = static_cast<std::size_t>(bounds.W());
			const auto height = static_cast<std::size_t>(bounds.H());
			if (width == 0 || height == 0 || finalImage->Planes() == 0)
				throw CuImg_StdException(u8"Adobe DNG render produced empty image");

			auto &ctx = img.GetContext();
			ctx.Create(width, height);
			auto *dst = dynamic_cast<dng_simple_image *>(ctx.Raw().Image.Get());
			if (!dst)
				throw CuImg_StdException(u8"Adobe DNG context image is not dng_simple_image");
			CopyPlanesTo<Chan>(*finalImage, *dst, static_cast<uint32>(T::ComponentCount()));
			ctx.SyncBuffer();
			ctx.GetInfo().Exif = std::move(loadedExif);
		}
		catch (const dng_exception &ex)
		{
			throw CuImg_StdException(u8"Adobe DNG load failed: ", CuStr::ToU8String(ex.what()));
		}
		catch (const CuImg::StdException &)
		{
			throw;
		}
		catch (...)
		{
			throw CuImg_StdException(u8"Adobe DNG load failed");
		}
	}

	template <typename T>
	inline void AdobeDngSaveFile(const std::filesystem::path &path, const Image<T, Backend::AdobeDng> &img)
	{
		static_assert(IsSupportedPixel<T>, "AdobeDngSaveFile: unsupported pixel type");
		try
		{
			dng_xmp_sdk::InitializeSDK();

			AutoPtr<dng_image> saveImg;
			MakeSaveImage(img, saveImg);
			dng_host host;
			dng_file_stream stream(path.string().c_str(), true);
			dng_image_writer writer;
			const auto &param = img.GetParam();
			constexpr bool isGray = (T::ComponentCount() == 1);
			const uint32 photo = isGray ? piBlackIsZero : piRGB;
			const dng_color_space *space =
				isGray ? static_cast<const dng_color_space *>(&dng_space_GrayGamma22::Get())
					   : static_cast<const dng_color_space *>(&dng_space_sRGB::Get());

			if (IsDngExtension(path))
			{
				AutoPtr<dng_negative> negative(host.Make_dng_negative());
				if constexpr (isGray)
					negative->SetMonochrome();
				else
					negative->SetRGB();
				negative->SetStage3Image(saveImg);
				negative->SetDefaultScale(dng_urational(1, 1), dng_urational(1, 1));
				negative->SetDefaultCropSize(static_cast<uint32>(img.Width()), static_cast<uint32>(img.Height()));
				negative->SynchronizeMetadata();
				writer.WriteDNG(host, stream, *negative, nullptr, dngVersion_SaveDefault, param.Uncompressed);
			}
			else
			{
				writer.WriteTIFF(host, stream, *saveImg, photo, param.Compression, nullptr, space);
			}
		}
		catch (const dng_exception &ex)
		{
			throw CuImg_StdException(u8"Adobe DNG save failed: ", CuStr::ToU8String(ex.what()));
		}
		catch (const CuImg::StdException &)
		{
			throw;
		}
		catch (...)
		{
			throw CuImg_StdException(u8"Adobe DNG save failed");
		}
	}
}
#endif
