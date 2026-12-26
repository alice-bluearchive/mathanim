#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "mathanim/export.hpp"

namespace mathanim {
namespace png {

/// 原始 DEFLATE 压缩（RFC1951 固定 Huffman 块 + LZ77），无第三方依赖
MATHANIM_API std::vector<std::uint8_t> deflate_compress(const std::vector<std::uint8_t>& data);

/// zlib 容器（RFC1950），PNG 的 IDAT 需要
MATHANIM_API std::vector<std::uint8_t> zlib_compress(const std::vector<std::uint8_t>& data);

/// RGB8 像素 → 带 filter 的扫描线 → zlib 流（即 IDAT 里的数据）
MATHANIM_API std::vector<std::uint8_t> compress_scanlines(const std::vector<std::uint8_t>& rgb,
                                                          int width, int height);

/// RGBA 扫描线 → zlib 流（透明 PNG/APNG 用）
MATHANIM_API std::vector<std::uint8_t> compress_scanlines_rgba(
    const std::vector<std::uint8_t>& rgba, int width, int height);

/// 组装完整 PNG 文件字节流
MATHANIM_API std::vector<std::uint8_t> build_png(const std::vector<std::uint8_t>& idat_zlib,
                                                  int width, int height);

/// 解码后的 RGBA8 图像
struct MATHANIM_API PngImage {
    int width{0};
    int height{0};
    std::vector<std::uint8_t> rgba;  ///< 长度 width*height*4

    bool valid() const { return width > 0 && height > 0 && rgba.size() == static_cast<std::size_t>(width) * height * 4; }
    bool empty() const { return rgba.empty(); }
    int channels() const { return 4; }
    std::uint8_t* pixel(int x, int y) {
        return valid() && x >= 0 && x < width && y >= 0 && y < height
                   ? &rgba[(static_cast<std::size_t>(y) * width + x) * 4]
                   : nullptr;
    }
    const std::uint8_t* pixel(int x, int y) const {
        return valid() && x >= 0 && x < width && y >= 0 && y < height
                   ? &rgba[(static_cast<std::size_t>(y) * width + x) * 4]
                   : nullptr;
    }
};

/// 编码 8 位 RGB 像素为 PNG 文件字节流
MATHANIM_API std::vector<std::uint8_t> encode_png_rgb(const std::vector<std::uint8_t>& rgb,
                                                        int width, int height);

/// 编码 8 位 RGBA 像素为 PNG 文件字节流（color type 6）
MATHANIM_API std::vector<std::uint8_t> encode_png_rgba(const std::vector<std::uint8_t>& rgba,
                                                         int width, int height);

/// 写动画 PNG（APNG）：frames 里每一项是 IDAT 的 zlib 数据
MATHANIM_API bool write_apng(const std::string& path,
                             const std::vector<std::vector<std::uint8_t>>& frames, int width,
                             int height, int delay_num = 1, int delay_den = 60,
                             bool rgba = false);

/// 解码 PNG（8/16 位灰度、RGB、调色板、灰度+Alpha、RGBA；非隔行）为 RGBA8
MATHANIM_API bool decode_png(const std::vector<std::uint8_t>& bytes, PngImage& out,
                              std::string* error = nullptr);
/// 从文件读 PNG 并解码
MATHANIM_API bool read_png_file(const std::string& path, PngImage& out,
                                 std::string* error = nullptr);

/// 写文件
MATHANIM_API bool write_file(const std::string& path, const std::vector<std::uint8_t>& bytes);

}  // namespace png
}  // namespace mathanim
