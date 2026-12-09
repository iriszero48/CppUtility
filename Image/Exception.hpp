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

#define CuImg__MakeEx(ex, ...) ex(CuStr::AppendsU8(__VA_ARGS__))
#define CuImg_MakeException(...) CuImg__MakeEx(Exception, __VA_ARGS__)
#define CuImg_StdException(...) CuImg__MakeEx(StdException, __VA_ARGS__)
#define CuImg_StbException(...) CuImg__MakeEx(StbException, __VA_ARGS__)
#define CuImg_DirectXTexException(...) CuImg__MakeEx(DirectXTexException, __VA_ARGS__)
#define CuImg_QtException(...) CuImg__MakeEx(QtException, __VA_ARGS__)
#define CuImg_WxImageException(...) CuImg__MakeEx(WxImageException, __VA_ARGS__)
#define CuImg_OpenCvException(...) CuImg__MakeEx(OpenCvException, __VA_ARGS__)
#define CuImg_GraphicsMagickException(...) CuImg__MakeEx(GraphicsMagickException, __VA_ARGS__)
};