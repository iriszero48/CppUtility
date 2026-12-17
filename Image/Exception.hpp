#pragma once

/**
 * @file Exception.hpp
 * @brief CuImg 异常类型与便捷构造宏。
 * @note 基类为 UTF-8 消息异常；各后端有独立派生类型便于区分来源。
 */

#include "../Exception/Except.hpp"
#include "../String/String.hpp"

#include <string>
#include <stdexcept>
#include <string_view>

namespace CuImg
{
    /** @brief CuImg 通用异常。 */
    CuExcept_MakeException(Exception, CuExcept, U8Exception);
    /** @brief 标准库/通用逻辑错误。 */
    CuExcept_MakeException(StdException, CuImg, Exception);
    /** @brief STB 后端错误。 */
    CuExcept_MakeException(StbException, CuImg, Exception);
    /** @brief DirectXTex 后端错误。 */
    CuExcept_MakeException(DirectXTexException, CuImg, Exception);
    /** @brief Qt 后端错误。 */
    CuExcept_MakeException(QtException, CuImg, Exception);
    /** @brief wxWidgets 后端错误。 */
    CuExcept_MakeException(WxImageException, CuImg, Exception);
    /** @brief OpenCV 后端错误。 */
    CuExcept_MakeException(OpenCvException, CuImg, Exception);
    /** @brief GraphicsMagick 后端错误。 */
    CuExcept_MakeException(GraphicsMagickException, CuImg, Exception);

/** @def CuImg__MakeEx
 *  @brief 内部：拼接 UTF-8 消息后构造指定异常类型。
 *  @hideinitializer
 */
#define CuImg__MakeEx(ex, ...) ex(CuStr::AppendsU8(__VA_ARGS__))
/** @def CuImg_MakeException
 *  @brief 构造 @c CuImg::Exception（通用 CuImg 错误）。
 */
#define CuImg_MakeException(...) CuImg__MakeEx(Exception, __VA_ARGS__)
/** @def CuImg_StdException
 *  @brief 构造 @c StdException（逻辑/用法错误）。
 */
#define CuImg_StdException(...) CuImg__MakeEx(StdException, __VA_ARGS__)
/** @def CuImg_StbException
 *  @brief 构造 STB 后端异常。
 */
#define CuImg_StbException(...) CuImg__MakeEx(StbException, __VA_ARGS__)
/** @def CuImg_DirectXTexException
 *  @brief 构造 DirectXTex 后端异常。
 */
#define CuImg_DirectXTexException(...) CuImg__MakeEx(DirectXTexException, __VA_ARGS__)
/** @def CuImg_QtException
 *  @brief 构造 Qt 后端异常。
 */
#define CuImg_QtException(...) CuImg__MakeEx(QtException, __VA_ARGS__)
/** @def CuImg_WxImageException
 *  @brief 构造 wxWidgets 后端异常。
 */
#define CuImg_WxImageException(...) CuImg__MakeEx(WxImageException, __VA_ARGS__)
/** @def CuImg_OpenCvException
 *  @brief 构造 OpenCV 后端异常。
 */
#define CuImg_OpenCvException(...) CuImg__MakeEx(OpenCvException, __VA_ARGS__)
/** @def CuImg_GraphicsMagickException
 *  @brief 构造 GraphicsMagick 后端异常。
 */
#define CuImg_GraphicsMagickException(...) CuImg__MakeEx(GraphicsMagickException, __VA_ARGS__)
};