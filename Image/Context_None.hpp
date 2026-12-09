#pragma once

/**
 * @file Context_None.hpp
 * @brief 无第三方依赖的上下文：@c StdContext（自有 vector 缓冲）、@c RefContext / @c ConstRefContext（外部视图）。
 * @note 对应 @c Backend::None / @c Ref / @c ConstRef ，无需 @c CU_IMG_HAS_* 。
 */

#include "IContext.hpp"
#include "Exception.hpp"

#include <cstdint>
#include <vector>

namespace CuImg
{
    /** @brief 以 @c std::vector 持有连续像素；@c LoadInfo::Gap 可增加行填充（默认拷贝即为深拷贝）。 */
    template <typename T>
    struct StdContext : IImageContext<StdContext<T>, T>, ICreateable<StdContext<T>>
    {
        struct LoadInfo
        {
            size_t Gap = 0;
        } Info{};

        struct SaveParam
        {

        } Param{};

        std::vector<std::uint8_t> ImageData{};
        size_t ImageWidth = 0;
        size_t ImageHeight = 0;

        void Create(const size_t width, const size_t height)
        {
            this->ImageWidth = width;
            this->ImageHeight = height;

            ImageData.resize(Linesize() * height, 0);
        }

        [[nodiscard]] const std::uint8_t *DataBytes() const { return ImageData.data(); }
        [[nodiscard]] std::uint8_t *DataBytes() { return ImageData.data(); }
        [[nodiscard]] size_t Width() const { return ImageWidth; }
        [[nodiscard]] size_t Height() const { return ImageHeight; }
        [[nodiscard]] size_t Size() const { return ImageData.size(); }
        [[nodiscard]] size_t Count() const { return Width() * Height(); }
        [[nodiscard]] size_t Linesize() const { return Width() * T::ColorSize() + GetInfo().Gap; }
        [[nodiscard]] bool Empty() const { return ImageData.empty(); }

        [[nodiscard]] const std::vector<std::uint8_t> &Raw() const { return ImageData; }
        [[nodiscard]] std::vector<std::uint8_t> &Raw() { return ImageData; }

        [[nodiscard]] const LoadInfo &GetInfo() const { return Info; }
        [[nodiscard]] LoadInfo &GetInfo() { return Info; }
        [[nodiscard]] const SaveParam &GetParam() const { return Param; }
        [[nodiscard]] SaveParam &GetParam() { return Param; }
    };

    /** @brief 可变外部缓冲视图；不负责分配/释放。 */
    template <typename T>
    struct RefContext : public IImageContext<RefContext<T>, T>, public IRefContext<std::uint8_t *>
    {
        struct LoadInfo
        {

        } Info{};

        struct SaveParam
        {

        } Param{};

        [[nodiscard]] const std::uint8_t *DataBytes() const { return this->RefData; }
        [[nodiscard]] std::uint8_t *DataBytes() { return this->RefData; }
        [[nodiscard]] size_t Width() const { return this->RefWidth; }
        [[nodiscard]] size_t Height() const { return this->RefHeight; }
        [[nodiscard]] size_t Size() const { return Linesize() * Height(); }
        [[nodiscard]] size_t Count() const { return Width() * Height(); }
        [[nodiscard]] size_t Linesize() const { return this->RefLinesize; }
        [[nodiscard]] bool Empty() const { return Width() == 0 || Height() == 0; }

        [[nodiscard]] decltype(auto) Raw() const { return DataBytes(); }
        [[nodiscard]] decltype(auto) Raw() { return DataBytes(); }

        [[nodiscard]] const LoadInfo &GetInfo() const { return Info; }
        [[nodiscard]] LoadInfo &GetInfo() { return Info; }
        [[nodiscard]] const SaveParam &GetParam() const { return Param; }
        [[nodiscard]] SaveParam &GetParam() { return Param; }
    };

    /** @brief 只读外部缓冲视图；不负责分配/释放。 */
    template <typename T>
    struct ConstRefContext : IImageContext<ConstRefContext<T>, T>, IRefContext<const std::uint8_t *>
    {
        struct LoadInfo
        {

        } Info{};

        struct SaveParam
        {

        } Param{};

        [[nodiscard]] const std::uint8_t *DataBytes() const { return this->RefData; }
        [[nodiscard]] std::uint8_t *DataBytes() { throw CuImg_StdException(u8"disabled"); }
        [[nodiscard]] size_t Width() const { return this->RefWidth; }
        [[nodiscard]] size_t Height() const { return this->RefHeight; }
        [[nodiscard]] size_t Size() const { return Linesize() * Height(); }
        [[nodiscard]] size_t Count() const { return Width() * Height(); }
        [[nodiscard]] size_t Linesize() const { return this->RefLinesize; }
        [[nodiscard]] bool Empty() const { return Width() == 0 || Height() == 0; }

        [[nodiscard]] decltype(auto) Raw() const { return DataBytes(); }
        [[nodiscard]] decltype(auto) Raw() { return DataBytes(); }

        [[nodiscard]] const LoadInfo &GetInfo() const { return Info; }
        [[nodiscard]] LoadInfo &GetInfo() { return Info; }
        [[nodiscard]] const SaveParam &GetParam() const { return Param; }
        [[nodiscard]] SaveParam &GetParam() { return Param; }
    };
};