#pragma once

#ifdef CU_IMG_HAS_LIBRAW
#include "Image.hpp"
#include "Exception.hpp"

#include <type_traits>

namespace CuImg::Detail::LibRawDetail
{
	template <typename T>
	inline constexpr bool IsSupportedPixel = std::is_same_v<T, CuRGB> || std::is_same_v<T, CuRGB16>;

	template <typename T>
	inline void LibRawLoadFile(const std::filesystem::path &path, Image<T, Backend::LibRaw> &img)
	{
		static_assert(IsSupportedPixel<T>, "LibRawLoadFile supports CuRGB / CuRGB16");

		LibRaw raw;
		const auto pathStr = path.string();
		if (raw.open_file(pathStr.c_str()) != LIBRAW_SUCCESS)
			throw CuImg_StdException(u8"LibRaw open_file failed");
		if (raw.unpack() != LIBRAW_SUCCESS)
			throw CuImg_StdException(u8"LibRaw unpack failed");

		raw.imgdata.params.output_bps = static_cast<int>(sizeof(typename T::Type) * 8);

		if (raw.dcraw_process() != LIBRAW_SUCCESS)
			throw CuImg_StdException(u8"LibRaw dcraw_process failed");

		auto *processed = raw.dcraw_make_mem_image();
		if (!processed)
			throw CuImg_StdException(u8"LibRaw dcraw_make_mem_image failed");

		libraw_image_sizes_t sizes = raw.imgdata.sizes;
		libraw_imgother_t other = raw.imgdata.other;
		libraw_iparams_t idata = raw.imgdata.idata;
		idata.xmpdata = nullptr;
		idata.xmplen = 0;
		libraw_lensinfo_t lens = raw.imgdata.lens;
		libraw_shootinginfo_t shooting = raw.imgdata.shootinginfo;

		auto &ctx = img.GetContext();
		try
		{
			ctx.Adopt(processed);
		}
		catch (...)
		{
			LibRaw::dcraw_clear_mem(processed);
			throw;
		}

		auto &info = ctx.GetInfo();
		info.Sizes = sizes;
		info.Other = other;
		info.IData = idata;
		info.Lens = lens;
		info.ShootingInfo = shooting;
	}
}
#endif
