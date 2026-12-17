#pragma once

/**
 * @file Context_None.hpp
 * @brief 无第三方依赖的上下文：@c StdContext（自有 vector 缓冲）。
 * @note 对应 @c Backend::None ，无需 @c CU_IMG_HAS_* 。
 */

#include "IContext.hpp"

#include <cstdint>
#include <vector>

namespace CuImg
{
    /** @brief 以 @c std::vector 持有连续像素；@c LoadInfo::Gap 可增加行填充（默认拷贝即为深拷贝）。 */
    template <typename T>
    struct StdContext : IImageContext<StdContext<T>, T>, ICreateable<StdContext<T>>
    {
        /** @brief 加载/创建时可配置的缓冲参数。 */
        struct LoadInfo
        {
            size_t Gap = 0; /**< [in] 每行末尾额外填充字节（增大 @c Linesize ） */
        } Info{}; /**< [inout] 加载/创建侧配置（含行填充等） */

        /** @brief 保存参数占位（Std 后端无额外选项）。 */
        struct SaveParam
        {

        } Param{}; /**< [inout] 保存侧参数（Std 后端无字段） */

        std::vector<std::uint8_t> ImageData{}; /**< 像素字节缓冲 */
        size_t ImageWidth = 0;                 /**< 宽度 */
        size_t ImageHeight = 0;                /**< 高度 */

        /**
         * @brief 分配 @c width×height 连续缓冲（零初始化）。
         * @param[in] width 宽度
         * @param[in] height 高度
         */
        void Create(const size_t width, const size_t height)
        {
            this->ImageWidth = width;
            this->ImageHeight = height;

            ImageData.resize(Linesize() * height, 0);
        }

        /** @brief 像素区起始字节指针。 @return 见 @brief 。 */
        [[nodiscard]] const std::uint8_t *DataBytes() const { return ImageData.data(); }
        /** @brief 像素区起始字节指针。 @return 见 @brief 。 */
        [[nodiscard]] std::uint8_t *DataBytes() { return ImageData.data(); }
        /** @brief 图像宽度（像素）。 @return 见 @brief 。 */
        [[nodiscard]] size_t Width() const { return ImageWidth; }
        /** @brief 图像高度（像素）。 @return 见 @brief 。 */
        [[nodiscard]] size_t Height() const { return ImageHeight; }
        /** @brief 像素区总字节数。 @return 见 @brief 。 */
        [[nodiscard]] size_t Size() const { return ImageData.size(); }
        /** @brief 像素总数。 @return 见 @brief 。 */
        [[nodiscard]] size_t Count() const { return Width() * Height(); }
        /** @brief 单行字节跨度。 @return 见 @brief 。 */
        [[nodiscard]] size_t Linesize() const { return Width() * T::ColorSize() + GetInfo().Gap; }
        /** @brief 是否无有效图像数据。 @return 见 @brief 。 */
        [[nodiscard]] bool Empty() const { return ImageData.empty(); }

        /** @brief 后端原生对象。 @return 见 @brief 。 */
        [[nodiscard]] const std::vector<std::uint8_t> &Raw() const { return ImageData; }
        /** @brief 后端原生对象。 @return 见 @brief 。 */
        [[nodiscard]] std::vector<std::uint8_t> &Raw() { return ImageData; }

        /** @brief 加载侧信息。 @return 见 @brief 。 */
        [[nodiscard]] const LoadInfo &GetInfo() const { return Info; }
        /** @brief 加载侧信息。 @return 见 @brief 。 */
        [[nodiscard]] LoadInfo &GetInfo() { return Info; }
        /** @brief 保存参数。 @return 见 @brief 。 */
        [[nodiscard]] const SaveParam &GetParam() const { return Param; }
        /** @brief 保存参数。 @return 见 @brief 。 */
        [[nodiscard]] SaveParam &GetParam() { return Param; }
    };
};
