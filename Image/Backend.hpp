#pragma once

/**
 * @file Backend.hpp
 * @brief CuImg 图像后端枚举。
 * @note 具体后端类型是否可用由编译宏 @c CU_IMG_HAS_* 控制（无对应 @c CU_IMG_DISABLE_*）。
 */

namespace CuImg
{
    /** @brief 图像存储/编解码后端标识，用作 @c Image / @c DiscreteImage / @c MultiImage 模板参数。 */
    enum class Backend
    {
        None,              /**< 自有连续缓冲（StdContext） */
        STB,               /**< stb_image 拥有缓冲 */
        DirectXTex,        /**< DirectXTex 多图 */
        OpenCV,            /**< OpenCV Mat 拥有/多图 */
        QT,                /**< Qt QImage */
        wxWidgets,         /**< wxWidgets wxImage（离散） */
        GraphicsMagick,    /**< GraphicsMagick */
        LibRaw,            /**< LibRaw 相机 RAW */
        AdobeDng,          /**< Adobe DNG SDK */
        FFmpeg             /**< FFmpeg 单帧或视频帧序列 */
    };
};