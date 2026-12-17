#pragma once

/**
 * @file File.hpp
 * @brief 文件读写辅助：打开流、读全部字节/文本等（命名空间 @c CuFile ）。
 */

#include <string>
#include <filesystem>
#include <fstream>
#include <span>

#include "../Exception/Except.hpp"

/**
 * @namespace CuFile
 * @brief 基于 @c std::fstream 的文件读写辅助。
 */
namespace CuFile
{
    /** @brief 文件 I/O 失败时抛出。 */
    CuExcept_MakeException(Exception, CuExcept, Exception);

    /** @brief @c std::ios 打开标志组合类型。 */
        using FlagType = decltype(std::ios::in | std::ios::out);

    /**
     * @brief 打开可写文件流；失败抛 @c CuFile::Exception 。
     * @param[in] path 文件路径。
     * @param[in] flags @c std::ios 打开标志。
     * @return 已打开的输出文件流。
     */
    inline std::ofstream OpenForWrite(const std::filesystem::path& path, const FlagType flags = std::ios::out)
    {
        std::ofstream fs(path, flags);
        if (!fs) throw Exception("open file failed");
        return fs;
    }

    /**
     * @brief 打开可读文件流。
     * @param[in] path 文件路径。
     * @param[in] flags 打开标志，默认只读。
     * @return 已打开的输入文件流。
     */
    inline std::ifstream OpenForRead(const std::filesystem::path& path, const FlagType flags = std::ios::in)
    {
        std::ifstream fs(path, flags);
        if (!fs) throw Exception("open file failed");
        return fs;
    }

    /**
     * @brief 打开读写文件流。
     * @param[in] path 文件路径。
     * @param[in] flags 打开标志。
     * @return 已打开的文件流。
     */
    inline std::fstream Open(const std::filesystem::path& path, const FlagType flags = std::ios::in | std::ios::out)
    {
        std::fstream fs(path, flags);
        if (!fs) throw Exception("open file failed");
        return fs;
    }

    // alloc by new
    /**
     * @brief 读取全部字节到 @c new[] 缓冲区（调用方负责 @c delete[] ）。
     * @param[in] path 文件路径。
     * @param[out] ptr 接收 @c new[] 分配的指针。
     * @param[out] size 字节数。
     */
    inline void ReadAllBytesAsPtr(const std::filesystem::path &path, uint8_t **ptr, size_t &size)
    {
	    auto fs = OpenForRead(path, std::ios::in | std::ios::binary);

	    fs.seekg(0, std::ios::end);
        size = fs.tellg();
        fs.seekg(0, std::ios::beg);

        *ptr = new uint8_t[size];
        try
        {
            fs.read(reinterpret_cast<char *>(*ptr), size);
            fs.close();
        }
        catch (...)
        {
            delete[] *ptr;
            *ptr = nullptr;
            throw;
        }
    }

    /**
     * @brief 追加读取文件字节到 @p data 。
     * @param[inout] data 先清空再追加的向量（在末尾扩展）。
     * @param[in] path 文件路径。
     */
    inline void ReadAllBytes(std::vector<uint8_t> &data, const std::filesystem::path &path)
    {
        auto fs = OpenForRead(path, std::ios::in | std::ios::binary);

        fs.seekg(0, std::ios::end);
        const auto size = fs.tellg();
        fs.seekg(0, std::ios::beg);

        const auto beforeSize = data.size();
        data.resize(beforeSize + size);
        fs.read(reinterpret_cast<char *>(data.data()) + beforeSize, size);

        fs.close();
    }

    /**
     * @brief 读取全部字节到新 @c vector 。
     * @param[in] path 文件路径。
     * @return 文件内容字节。
     */
    inline std::vector<uint8_t> ReadAllBytes(const std::filesystem::path &path)
    {
        std::vector<uint8_t> ret{};
        ReadAllBytes(ret, path);
        return ret;
    }

    /**
     * @brief 追加读取文本到 @p text 。
     * @param[inout] text 在末尾追加的字符串。
     * @param[in] path 文件路径。
     */
    inline void ReadAllText(std::string &text, const std::filesystem::path &path)
    {
        auto fs = OpenForRead(path, std::ios::in);

        fs.seekg(0, std::ios::end);
        const auto size = fs.tellg();
        fs.seekg(0, std::ios::beg);

        const auto beforeSize = text.length();
        text.resize(beforeSize + size);
        fs.read(text.data() + beforeSize, size);

        fs.close();
    }

    /**
     * @brief 读取全部文本。
     * @param[in] path 文件路径。
     * @return 文件全文。
     */
    inline std::string ReadAllText(const std::filesystem::path &path)
    {
        std::string ret{};
        ReadAllText(ret, path);
        return ret;
    }

    /**
     * @brief 按行读取追加到 @p lines 。
     * @param[inout] lines 追加目标。
     * @param[in] path 文件路径。
     */
    inline void ReadAllLines(std::vector<std::string> &lines, const std::filesystem::path &path)
    {
        auto fs = OpenForRead(path, std::ios::in);

        std::string line{};
        while (std::getline(fs, line))
            lines.push_back(line);

        fs.close();
    }

    /**
     * @brief 读取全部行。
     * @param[in] path 文件路径。
     * @return 各行字符串（不含换行符）。
     */
    inline std::vector<std::string> ReadAllLines(const std::filesystem::path &path)
    {
        std::vector<std::string> ret{};
        ReadAllLines(ret, path);
        return ret;
    }

    /**
     * @brief 写入原始字节（覆盖）。
     * @param[in] path 目标路径。
     * @param[in] data 字节指针。
     * @param[in] size 字节数。
     */
    inline void WriteAllBytes(const std::filesystem::path& path, const uint8_t* data, const size_t size)
    {
        auto fs = OpenForWrite(path, std::ios::out | std::ios::binary);

    	fs.write(reinterpret_cast<const char*>(data), static_cast<std::streamsize>(size));

        fs.close();
    }

    /**
     * @brief 将固定或动态 @c span 字节写入文件。
     * @tparam S @c std::dynamic_extent 或固定长度。
     * @param[in] path 目标路径。
     * @param[in] data 字节视图。
     */
    template <size_t S>
    inline void WriteAllBytes(const std::filesystem::path& path, const std::span<uint8_t, S>& data)
    {
        WriteAllBytes(path, data.data(), data.size_bytes());
    }

    /**
     * @brief 写入文本（覆盖）。
     * @param[in] path 目标路径。
     * @param[in] text 文本内容。
     */
    inline void WriteAllText(const std::filesystem::path &path, const std::string_view &text)
    {
        auto fs = OpenForWrite(path, std::ios::out);

        fs << text;

        fs.close();
    }

    /**
     * @brief 将迭代器区间各行写入文件（每行追加换行）。
     * @tparam It 前向迭代器。
     * @param[in] path 目标路径。
     * @param[in] begin 行区间起点。
     * @param[in] end 行区间尾后。
     */
    template <typename It>
    void WriteAllLines(const std::filesystem::path &path, It begin, It end)
    {
        auto fs = OpenForWrite(path, std::ios::out);

        for (auto it = begin; it != end; ++it)
        {
            fs << *it << std::endl;
        }

        fs.close();
    }
}
