#include "mathanim/gif.hpp"

#include <fstream>

#include "paths.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <unordered_map>

namespace mathanim {
namespace gif {

namespace {

void put16(std::vector<std::uint8_t>& out, int v) {
    out.push_back(static_cast<std::uint8_t>(v & 0xFF));
    out.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFF));
}

std::vector<std::uint8_t> lzw_encode(const std::vector<std::uint8_t>& indices, int min_code_size) {
    const int clear_code = 1 << min_code_size;
    const int eoi_code = clear_code + 1;
    std::vector<std::uint8_t> out;
    out.push_back(static_cast<std::uint8_t>(min_code_size));

    std::vector<std::uint8_t> packed;
    std::uint32_t bit_buf = 0;
    int bit_count = 0;
    auto emit = [&](int code, int size) {
        bit_buf |= static_cast<std::uint32_t>(code) << bit_count;
        bit_count += size;
        while (bit_count >= 8) {
            packed.push_back(static_cast<std::uint8_t>(bit_buf & 0xFF));
            bit_buf >>= 8;
            bit_count -= 8;
        }
    };

    int code_size = min_code_size + 1;
    int next_code = eoi_code + 1;
    std::unordered_map<std::uint32_t, int> dict;
    dict.reserve(4096);
    emit(clear_code, code_size);
    if (indices.empty()) {
        emit(eoi_code, code_size);
    } else {
        int prefix = indices[0];
        for (std::size_t i = 1; i < indices.size(); ++i) {
            const int ch = indices[i];
            const std::uint32_t key =
                (static_cast<std::uint32_t>(prefix) << 8) | static_cast<std::uint32_t>(ch);
            auto it = dict.find(key);
            if (it != dict.end()) {
                prefix = it->second;
                continue;
            }
            emit(prefix, code_size);
            if (next_code < 4096) {
                dict.emplace(key, next_code);
                ++next_code;
                // GIF 解码器比编码器晚一步建表（首码不建条目），所以编码器要
                // 等 next_code 越过 2^code_size 才加宽，否则解码器会少读一位。
                if (next_code > (1 << code_size) && code_size < 12) ++code_size;
            } else {
                emit(clear_code, code_size);
                dict.clear();
                code_size = min_code_size + 1;
                next_code = eoi_code + 1;
            }
            prefix = ch;
        }
        emit(prefix, code_size);
        emit(eoi_code, code_size);
    }
    if (bit_count > 0) {
        packed.push_back(static_cast<std::uint8_t>(bit_buf & 0xFF));
    }
    // 数据子块（每块 ≤ 255 字节）
    for (std::size_t i = 0; i < packed.size(); i += 255) {
        const std::size_t n = std::min<std::size_t>(255, packed.size() - i);
        out.push_back(static_cast<std::uint8_t>(n));
        out.insert(out.end(), packed.begin() + static_cast<std::ptrdiff_t>(i),
                   packed.begin() + static_cast<std::ptrdiff_t>(i + n));
    }
    out.push_back(0);
    return out;
}

std::uint8_t quant_index(const std::uint8_t* rgba) {
    const float a = rgba[3] / 255.0f;
    const int r = std::clamp(static_cast<int>(rgba[0] * a + 0.5f), 0, 255) * 6 / 256;
    const int g = std::clamp(static_cast<int>(rgba[1] * a + 0.5f), 0, 255) * 6 / 256;
    const int b = std::clamp(static_cast<int>(rgba[2] * a + 0.5f), 0, 255) * 6 / 256;
    return static_cast<std::uint8_t>(r * 36 + g * 6 + b);
}

}  // namespace

bool write_gif(const std::string& path, const std::vector<std::vector<std::uint8_t>>& frames_rgba,
               int width, int height, double fps) {
    if (frames_rgba.empty() || width <= 0 || height <= 0 || width > 65535 || height > 65535)
        return false;
    const std::size_t need = static_cast<std::size_t>(width) * height * 4;
    for (const auto& f : frames_rgba) {
        if (f.size() != need) return false;
    }
    const int delay = std::max(1, static_cast<int>(std::lround(100.0 / (fps > 0 ? fps : 10.0))));

    std::vector<std::uint8_t> out;
    const char* header = "GIF89a";
    out.insert(out.end(), header, header + 6);
    put16(out, width);
    put16(out, height);
    out.push_back(0xF7);  // 全局调色板 256 色
    out.push_back(0);     // background
    out.push_back(0);     // aspect

    // 6×6×6 调色板
    for (int r = 0; r < 6; ++r) {
        for (int g = 0; g < 6; ++g) {
            for (int b = 0; b < 6; ++b) {
                out.push_back(static_cast<std::uint8_t>(r * 255 / 5));
                out.push_back(static_cast<std::uint8_t>(g * 255 / 5));
                out.push_back(static_cast<std::uint8_t>(b * 255 / 5));
            }
        }
    }
    for (int i = 216; i < 256; ++i) {
        out.push_back(0);
        out.push_back(0);
        out.push_back(0);
    }

    // NETSCAPE2.0 无限循环
    const std::uint8_t loop_ext[] = {0x21, 0xFF, 0x0B, 'N', 'E', 'T', 'S', 'C', 'A', 'P', 'E',
                                     '2',  '.',  '0',  0x03, 0x01, 0x00, 0x00, 0x00};
    out.insert(out.end(), std::begin(loop_ext), std::end(loop_ext));

    for (const auto& frame : frames_rgba) {
        // GCE
        out.push_back(0x21);
        out.push_back(0xF9);
        out.push_back(0x04);
        out.push_back(0x00);  // dispose none, no transparency
        put16(out, delay);
        out.push_back(0x00);  // transparent index
        out.push_back(0x00);

        // Image descriptor
        out.push_back(0x2C);
        put16(out, 0);
        put16(out, 0);
        put16(out, width);
        put16(out, height);
        out.push_back(0x00);  // no local palette, not interlaced

        std::vector<std::uint8_t> indices(static_cast<std::size_t>(width) * height);
        for (std::size_t p = 0; p < indices.size(); ++p) {
            indices[p] = quant_index(&frame[p * 4]);
        }
        const auto lzw = lzw_encode(indices, 8);
        out.insert(out.end(), lzw.begin(), lzw.end());
    }
    out.push_back(0x3B);  // trailer

    std::ofstream f(internal::to_path(path), std::ios::binary);
    if (!f) return false;
    f.write(reinterpret_cast<const char*>(out.data()), static_cast<std::streamsize>(out.size()));
    return static_cast<bool>(f);
}

}  // namespace gif
}  // namespace mathanim
