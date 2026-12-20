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

/// 组装完整 PNG 文件字节流
MATHANIM_API std::vector<std::uint8_t> build_png(const std::vector<std::uint8_t>& idat_zlib,
                                                  int width, int height);

/// 编码 8 位 RGB 像素为 PNG 文件字节流
MATHANIM_API std::vector<std::uint8_t> encode_png_rgb(const std::vector<std::uint8_t>& rgb,
                                                        int width, int height);

/// 写动画 PNG（APNG）：frames 里每一项是 IDAT 的 zlib 数据
MATHANIM_API bool write_apng(const std::string& path,
                             const std::vector<std::vector<std::uint8_t>>& frames, int width,
                             int height, int delay_num = 1, int delay_den = 60);

/// 写文件
MATHANIM_API bool write_file(const std::string& path, const std::vector<std::uint8_t>& bytes);

}  // namespace png
}  // namespace mathanim
