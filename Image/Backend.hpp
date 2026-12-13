#pragma once

namespace CuImg
{
    /**
     * @file Backend.hpp
     * @brief CuImg 图像后端枚举。
     * @note 具体后端类型是否可用由编译宏 @c CU_IMG_HAS_* 控制（无对应 @c CU_IMG_DISABLE_*）。
     */

    /** @brief 图像存储/编解码后端标识，用作 @c Image / @c DiscreteImage / @c MultiImage 模板参数。 */
    enum class Backend
    {
        None,              /**< 自有连续缓冲（StdContext） */
        Ref,               /**< 可变外部缓冲视图 */
        ConstRef,          /**< 只读外部缓冲视图 */
        STB,               /**< stb_image 拥有缓冲 */
        STBSub,            /**< stb 多帧中的单帧视图 */
        DirectXTex,        /**< DirectXTex 多图 */
        DirectXTexSub,     /**< DirectXTex 子图 */
        OpenCV,            /**< OpenCV Mat 拥有/多图 */
        OpenCVSub,         /**< OpenCV 子图视图 */
        QT,                /**< Qt QImage */
        QTSub,             /**< Qt 多帧中的单帧视图 */
        wxWidgets,         /**< wxWidgets wxImage（离散） */
        GraphicsMagick,    /**< GraphicsMagick */
        GraphicsMagickSub, /**< GraphicsMagick 子图 */
        LibRaw,            /**< LibRaw 相机 RAW */
        AdobeDng,          /**< Adobe DNG SDK */
        FFmpeg,            /**< FFmpeg 单帧或视频帧序列 */
        FFmpegSub          /**< FFmpeg 单帧子图 */
    };
};