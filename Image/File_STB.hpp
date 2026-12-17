#pragma once

#define STBI_WINDOWS_UTF8
#define STBIW_WINDOWS_UTF8

#include <stb_image_write.h>

#include "Image.hpp"
#include "File_Utility.hpp"
#include "../Assert/Assert.hpp"
#include "../File/File.hpp"

#include <cstdint>
#include <type_traits>

namespace CuImg::Detail::STB
{
	template <typename T>
	void StbLoadFileImpl(const std::filesystem::path &path, Image<T, Backend::STB> &img)
	{
		using CtxType = typename Image<T, Backend::STB>::ContextType;
		using Chan = typename T::Type;
		CtxType ctx{};
		int w = 0;
		int h = 0;
		int comp = 0;
		const auto pathOwned = CuStr::ToDirtyUtf8String(path.u8string());
		constexpr auto reqComp = static_cast<int>(T::ComponentCount());
		static_assert(reqComp == 1 || reqComp == 3 || reqComp == 4, "Invalid component count");
		Chan *pixels = nullptr;
		if constexpr (std::is_same_v<Chan, float>)
			pixels = stbi_loadf(pathOwned.c_str(), &w, &h, &comp, reqComp);
		else if constexpr (std::is_same_v<Chan, std::uint16_t>)
			pixels = reinterpret_cast<Chan *>(stbi_load_16(pathOwned.c_str(), &w, &h, &comp, reqComp));
		else if constexpr (std::is_same_v<Chan, std::uint8_t>)
			pixels = stbi_load(pathOwned.c_str(), &w, &h, &comp, reqComp);
		else
			static_assert(sizeof(Chan) == 0, "Invalid channel type");
		if (pixels == nullptr)
			throw CuImg_StbException(u8"[stbi_load] invalid data: ", CuStr::FromDirtyUtf8String(std::string_view(stbi_failure_reason())));

		ctx.AdoptStbi(pixels, static_cast<size_t>(w), static_cast<size_t>(h));
		ctx.GetInfo().ChannelsInFile = comp;
		img.GetContext() = std::move(ctx);
	}

	template <typename T>
	void StbSaveFileImpl(const std::filesystem::path &path, const Image<T, Backend::STB> &img)
	{
		static_assert(!std::is_same_v<typename T::Type, std::uint16_t>, "STB does not support saving 16-bit images");
		constexpr auto c = static_cast<int>(T::ComponentCount());
		static_assert(c == 1 || c == 3 || c == 4, "Invalid component count");

		const auto &param = img.GetParam();
		CuAssert(param.JpgQuality >= 1 && param.JpgQuality <= 100);

		const auto ext = CuStr::ToLower(path.extension().string());

		const auto f = CuStr::ToDirtyUtf8String(path.u8string());
		const int w = static_cast<int>(img.Width());
		const int h = static_cast<int>(img.Height());
		const auto *d = img.DataBytes();
		int ret = 0;
		if constexpr (std::is_same_v<typename T::Type, float>)
		{
			if (IsHDR(ext))
				ret = stbi_write_hdr(f.c_str(), w, h, c, img.template Data<float>());
			else
				throw CuImg_StbException(u8"Unsupported Image Format for float: ", CuStr::ToU8String(ext));
		}
		else if (IsPNG(ext))
			ret = stbi_write_png(f.c_str(), w, h, c, d, static_cast<int>(img.Linesize()));
		else if (IsJPEG(ext))
			ret = stbi_write_jpg(f.c_str(), w, h, c, d, param.JpgQuality);
		else if (IsBMP(ext))
			ret = stbi_write_bmp(f.c_str(), w, h, c, d);
		else if (IsTGA(ext))
			ret = stbi_write_tga(f.c_str(), w, h, c, d);
		else
			throw CuImg_StbException(u8"Unsupported Image Format: ", CuStr::ToU8String(ext));

		if (!ret)
			throw CuImg_StbException(u8"[stbi_write_*] ret ", CuStr::ToU8String(ret));

		if (!exists(path))
			throw CuImg_StbException(u8"save failed");
	}

	template <typename T>
	inline void StbLoadMultiImage(const std::filesystem::path &path, MultiImage<T, Backend::STB> &imgs)
	{
		static_assert(std::is_same_v<T, CuGray> || std::is_same_v<T, CuRGB> || std::is_same_v<T, CuRGBA>,
					  "StbLoadMultiImage supports Gray/RGB/RGBA");

		const auto bytes = CuFile::ReadAllBytes(path);
		auto &ctx = imgs.GetContext();
		auto &raw = ctx.Raw();
		int *delays = nullptr;
		int w = 0;
		int h = 0;
		int frames = 0;
		int comp = 0;
		constexpr auto reqComp = static_cast<int>(T::ComponentCount());
		auto *pixels = stbi_load_gif_from_memory(bytes.data(), static_cast<int>(bytes.size()), &delays, &w, &h, &frames, &comp, reqComp);
		if (!pixels)
			throw CuImg_StbException(u8"[stbi_load_gif_from_memory] invalid data: ", CuStr::FromDirtyUtf8String(std::string_view(stbi_failure_reason())));

		raw.Reset();
		raw.AdoptStbi(pixels, w, h, frames);
		raw.Info.ChannelsInFile = comp;
		if (delays && frames > 0)
			raw.Info.Delays.assign(delays, delays + frames);
		if (delays)
			stbi_image_free(delays);
	}
};
