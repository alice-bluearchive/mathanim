#include "mathanim/png.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace mathanim {
namespace png {

namespace {

// ---------------------------------------------------------------------------
// 位写入器：DEFLATE 按 LSB 优先打包字节
// ---------------------------------------------------------------------------
class BitWriter {
public:
    explicit BitWriter(std::vector<std::uint8_t>& out) : out_(out) {}

    /// 普通位（LSB 优先）
    void write_bits(std::uint32_t value, int count) {
        for (int i = 0; i < count; ++i) {
            if (bit_pos_ == 0) out_.push_back(0);
            if ((value >> i) & 1u) out_.back() |= static_cast<std::uint8_t>(1u << bit_pos_);
            bit_pos_ = (bit_pos_ + 1) & 7;
        }
    }

    /// Huffman 码（码本身按 MSB 优先定义，这里先翻转再按 LSB 写出）
    void write_code(std::uint32_t code, int count) {
        std::uint32_t reversed = 0;
        for (int i = 0; i < count; ++i) {
            reversed |= ((code >> (count - 1 - i)) & 1u) << i;
        }
        write_bits(reversed, count);
    }

private:
    std::vector<std::uint8_t>& out_;
    int bit_pos_{0};
};

struct LenCode {
    std::uint16_t symbol;
    std::uint8_t extra_bits;
    std::uint16_t base;
};

const LenCode kLenTable[] = {
    {257, 0, 3},   {258, 0, 4},   {259, 0, 5},   {260, 0, 6},   {261, 0, 7},
    {262, 0, 8},   {263, 0, 9},   {264, 0, 10},  {265, 1, 11},  {266, 1, 13},
    {267, 1, 15},  {268, 1, 17},  {269, 2, 19},  {270, 2, 23},  {271, 2, 27},
    {272, 2, 31},  {273, 3, 35},  {274, 3, 43},  {275, 3, 51},  {276, 3, 59},
    {277, 4, 67},  {278, 4, 83},  {279, 4, 99},  {280, 4, 115}, {281, 5, 131},
    {282, 5, 163}, {283, 5, 195}, {284, 5, 227}, {285, 0, 258},
};

struct DistCode {
    std::uint8_t symbol;
    std::uint8_t extra_bits;
    std::uint16_t base;
};

const DistCode kDistTable[] = {
    {0, 0, 1},     {1, 0, 2},     {2, 0, 3},     {3, 0, 4},     {4, 1, 5},
    {5, 1, 7},     {6, 2, 9},     {7, 2, 13},    {8, 3, 17},    {9, 3, 25},
    {10, 4, 33},   {11, 4, 49},   {12, 5, 65},   {13, 5, 97},   {14, 6, 129},
    {15, 6, 193},  {16, 7, 257},  {17, 7, 385},  {18, 8, 513},  {19, 8, 769},
    {20, 9, 1025}, {21, 9, 1537}, {22, 10, 2049},{23, 10, 3073},{24, 11, 4097},
    {25, 11, 6145},{26, 12, 8193},{27, 12, 12289},{28, 13, 16385},{29, 13, 24577},
};

/// 固定 Huffman 的字面量/长度编码（RFC1951 §3.2.6）
void write_fixed_symbol(BitWriter& bw, int symbol) {
    if (symbol <= 143) {
        bw.write_code(0x30u + static_cast<std::uint32_t>(symbol), 8);
    } else if (symbol <= 255) {
        bw.write_code(0x190u + static_cast<std::uint32_t>(symbol - 144), 9);
    } else if (symbol <= 279) {
        bw.write_code(static_cast<std::uint32_t>(symbol - 256), 7);
    } else {
        bw.write_code(0xC0u + static_cast<std::uint32_t>(symbol - 280), 8);
    }
}

constexpr int kWindowSize = 32768;
constexpr int kMinMatch = 3;
constexpr int kMaxMatch = 258;
constexpr int kHashBits = 15;
constexpr int kHashSize = 1 << kHashBits;
constexpr int kMaxChain = 128;

inline std::uint32_t hash3(const std::vector<std::uint8_t>& data, std::size_t pos) {
    return ((static_cast<std::uint32_t>(data[pos]) << 10) ^
            (static_cast<std::uint32_t>(data[pos + 1]) << 5) ^
            static_cast<std::uint32_t>(data[pos + 2])) &
           (kHashSize - 1);
}

std::uint32_t crc32_of(const std::uint8_t* data, std::size_t len) {
    static std::uint32_t table[256];
    static bool initialized = false;
    if (!initialized) {
        for (std::uint32_t i = 0; i < 256; ++i) {
            std::uint32_t c = i;
            for (int k = 0; k < 8; ++k) {
                c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
            }
            table[i] = c;
        }
        initialized = true;
    }
    std::uint32_t crc = 0xFFFFFFFFu;
    for (std::size_t i = 0; i < len; ++i) {
        crc = table[(crc ^ data[i]) & 0xFFu] ^ (crc >> 8);
    }
    return crc ^ 0xFFFFFFFFu;
}

void append_be32(std::vector<std::uint8_t>& out, std::uint32_t v) {
    out.push_back(static_cast<std::uint8_t>((v >> 24) & 0xFFu));
    out.push_back(static_cast<std::uint8_t>((v >> 16) & 0xFFu));
    out.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFFu));
    out.push_back(static_cast<std::uint8_t>(v & 0xFFu));
}

void write_chunk(std::vector<std::uint8_t>& out, const char* type,
                 const std::vector<std::uint8_t>& data) {
    append_be32(out, static_cast<std::uint32_t>(data.size()));
    const std::size_t crc_start = out.size();
    out.insert(out.end(), type, type + 4);
    out.insert(out.end(), data.begin(), data.end());
    const std::uint32_t crc = crc32_of(out.data() + crc_start, out.size() - crc_start);
    append_be32(out, crc);
}

void write_chunk(std::vector<std::uint8_t>& out, const char* type,
                 const std::vector<std::uint8_t>& data, std::uint32_t sequence) {
    std::vector<std::uint8_t> payload;
    payload.reserve(4 + data.size());
    append_be32(payload, sequence);
    payload.insert(payload.end(), data.begin(), data.end());
    write_chunk(out, type, payload);
}

}  // namespace

// ---------------------------------------------------------------------------
// DEFLATE
// ---------------------------------------------------------------------------
std::vector<std::uint8_t> deflate_compress(const std::vector<std::uint8_t>& data) {
    std::vector<std::uint8_t> out;
    BitWriter bw(out);
    bw.write_bits(1, 1);  // BFINAL
    bw.write_bits(1, 2);  // BTYPE = 01（固定 Huffman）

    const std::size_t n = data.size();
    std::vector<int> head(kHashSize, -1);
    std::vector<int> prev(n + 1, -1);

    std::size_t pos = 0;
    while (pos < n) {
        int best_len = 0;
        std::size_t best_dist = 0;

        if (pos + kMinMatch <= n) {
            const std::uint32_t h = hash3(data, pos);
            int candidate = head[h];
            int chain = kMaxChain;
            const std::size_t max_len = std::min<std::size_t>(kMaxMatch, n - pos);
            while (candidate >= 0 && chain-- > 0) {
                const std::size_t cand = static_cast<std::size_t>(candidate);
                const std::size_t dist = pos - cand;
                if (dist == 0 || dist > kWindowSize) break;
                std::size_t len = 0;
                while (len < max_len && data[cand + len] == data[pos + len]) ++len;
                if (static_cast<int>(len) > best_len) {
                    best_len = static_cast<int>(len);
                    best_dist = dist;
                    if (best_len >= kMaxMatch) break;
                }
                candidate = prev[cand];
            }
            // 把当前位置挂进哈希链
            prev[pos] = head[h];
            head[h] = static_cast<int>(pos);
        }

        if (best_len >= kMinMatch) {
            // 长度
            int idx = 0;
            while (idx + 1 < static_cast<int>(sizeof(kLenTable) / sizeof(kLenTable[0])) &&
                   static_cast<std::size_t>(kLenTable[idx + 1].base) <=
                       static_cast<std::size_t>(best_len)) {
                ++idx;
            }
            const LenCode& lc = kLenTable[idx];
            write_fixed_symbol(bw, lc.symbol);
            if (lc.extra_bits > 0) {
                bw.write_bits(static_cast<std::uint32_t>(best_len - lc.base), lc.extra_bits);
            }
            // 距离
            int didx = 0;
            while (didx + 1 < static_cast<int>(sizeof(kDistTable) / sizeof(kDistTable[0])) &&
                   static_cast<std::size_t>(kDistTable[didx + 1].base) <= best_dist) {
                ++didx;
            }
            const DistCode& dc = kDistTable[didx];
            bw.write_code(dc.symbol, 5);
            if (dc.extra_bits > 0) {
                bw.write_bits(static_cast<std::uint32_t>(best_dist - dc.base), dc.extra_bits);
            }
            // 匹配覆盖的位置也挂进哈希链，提升后续压缩率
            for (std::size_t k = 1; k < static_cast<std::size_t>(best_len); ++k) {
                const std::size_t p = pos + k;
                if (p + kMinMatch <= n) {
                    const std::uint32_t h2 = hash3(data, p);
                    prev[p] = head[h2];
                    head[h2] = static_cast<int>(p);
                }
            }
            pos += static_cast<std::size_t>(best_len);
        } else {
            write_fixed_symbol(bw, data[pos]);
            ++pos;
        }
    }

    write_fixed_symbol(bw, 256);  // end of block
    return out;
}

std::vector<std::uint8_t> zlib_compress(const std::vector<std::uint8_t>& data) {
    std::vector<std::uint8_t> out;
    out.push_back(0x78);  // CM=8, CINFO=7
    out.push_back(0x01);  // FCHECK 使 (0x78<<8|0x01) % 31 == 0
    const std::vector<std::uint8_t> body = deflate_compress(data);
    out.insert(out.end(), body.begin(), body.end());

    std::uint32_t s1 = 1, s2 = 0;
    for (std::uint8_t b : data) {
        s1 = (s1 + b) % 65521u;
        s2 = (s2 + s1) % 65521u;
    }
    append_be32(out, (s2 << 16) | s1);  // Adler-32
    return out;
}

// ---------------------------------------------------------------------------
// PNG
// ---------------------------------------------------------------------------
std::vector<std::uint8_t> compress_scanlines(const std::vector<std::uint8_t>& rgb, int width,
                                             int height) {
    const std::size_t row_bytes = static_cast<std::size_t>(width) * 3;
    std::vector<std::uint8_t> raw;
    raw.reserve(static_cast<std::size_t>(height) * (row_bytes + 1));

    for (int y = 0; y < height; ++y) {
        const std::uint8_t* row = rgb.data() + static_cast<std::size_t>(y) * row_bytes;
        if (y == 0) {
            raw.push_back(0);  // filter: None
            raw.insert(raw.end(), row, row + row_bytes);
        } else {
            raw.push_back(2);  // filter: Up
            const std::uint8_t* prev = row - row_bytes;
            for (std::size_t i = 0; i < row_bytes; ++i) {
                raw.push_back(static_cast<std::uint8_t>(row[i] - prev[i]));
            }
        }
    }
    return zlib_compress(raw);
}

std::vector<std::uint8_t> build_png(const std::vector<std::uint8_t>& idat_zlib, int width,
                                     int height) {
    std::vector<std::uint8_t> out = {137, 80, 78, 71, 13, 10, 26, 10};

    std::vector<std::uint8_t> ihdr;
    append_be32(ihdr, static_cast<std::uint32_t>(width));
    append_be32(ihdr, static_cast<std::uint32_t>(height));
    ihdr.push_back(8);  // bit depth
    ihdr.push_back(2);  // color type: truecolor RGB
    ihdr.push_back(0);  // compression
    ihdr.push_back(0);  // filter
    ihdr.push_back(0);  // interlace
    write_chunk(out, "IHDR", ihdr);
    write_chunk(out, "IDAT", idat_zlib);
    write_chunk(out, "IEND", {});
    return out;
}

std::vector<std::uint8_t> encode_png_rgb(const std::vector<std::uint8_t>& rgb, int width,
                                          int height) {
    return build_png(compress_scanlines(rgb, width, height), width, height);
}

bool write_apng(const std::string& path, const std::vector<std::vector<std::uint8_t>>& frames,
                int width, int height, int delay_num, int delay_den) {
    if (frames.empty()) return false;

    std::vector<std::uint8_t> out = {137, 80, 78, 71, 13, 10, 26, 10};

    std::vector<std::uint8_t> ihdr;
    append_be32(ihdr, static_cast<std::uint32_t>(width));
    append_be32(ihdr, static_cast<std::uint32_t>(height));
    ihdr.push_back(8);
    ihdr.push_back(2);
    ihdr.push_back(0);
    ihdr.push_back(0);
    ihdr.push_back(0);
    write_chunk(out, "IHDR", ihdr);

    // acTL：帧数 + 循环次数
    std::vector<std::uint8_t> actl;
    append_be32(actl, static_cast<std::uint32_t>(frames.size()));
    append_be32(actl, 0);  // num_plays = 0 → 无限循环
    write_chunk(out, "acTL", actl);

    std::uint32_t sequence = 0;
    for (std::size_t i = 0; i < frames.size(); ++i) {
        // fcTL
        std::vector<std::uint8_t> fctl;
        append_be32(fctl, sequence++);
        append_be32(fctl, static_cast<std::uint32_t>(width));
        append_be32(fctl, static_cast<std::uint32_t>(height));
        append_be32(fctl, 0);  // x offset
        append_be32(fctl, 0);  // y offset
        append_be32(fctl, static_cast<std::uint32_t>(delay_num));
        append_be32(fctl, static_cast<std::uint32_t>(delay_den));
        fctl.push_back(0);  // dispose: none
        fctl.push_back(0);  // blend: source
        write_chunk(out, "fcTL", fctl);

        if (i == 0) {
            write_chunk(out, "IDAT", frames[i]);
        } else {
            write_chunk(out, "fdAT", frames[i], sequence++);
        }
    }

    write_chunk(out, "IEND", {});
    return write_file(path, out);
}

bool write_file(const std::string& path, const std::vector<std::uint8_t>& bytes) {
    std::FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    const std::size_t written = std::fwrite(bytes.data(), 1, bytes.size(), f);
    std::fclose(f);
    return written == bytes.size();
}

}  // namespace png
}  // namespace mathanim
