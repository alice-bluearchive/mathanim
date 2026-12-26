#include "mathanim/png.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>

#include "paths.hpp"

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

std::vector<std::uint8_t> compress_scanlines_rgba(const std::vector<std::uint8_t>& rgba, int width,
                                                  int height) {
    const std::size_t row_bytes = static_cast<std::size_t>(width) * 4;
    std::vector<std::uint8_t> raw;
    raw.reserve(static_cast<std::size_t>(height) * (row_bytes + 1));
    for (int y = 0; y < height; ++y) {
        const std::uint8_t* row = rgba.data() + static_cast<std::size_t>(y) * row_bytes;
        if (y == 0) {
            raw.push_back(0);
            raw.insert(raw.end(), row, row + row_bytes);
        } else {
            raw.push_back(2);
            const std::uint8_t* prev = row - row_bytes;
            for (std::size_t i = 0; i < row_bytes; ++i) {
                raw.push_back(static_cast<std::uint8_t>(row[i] - prev[i]));
            }
        }
    }
    return zlib_compress(raw);
}

namespace {

std::vector<std::uint8_t> build_png_with_type(const std::vector<std::uint8_t>& idat_zlib,
                                              int width, int height, std::uint8_t color_type) {
    std::vector<std::uint8_t> out = {137, 80, 78, 71, 13, 10, 26, 10};
    std::vector<std::uint8_t> ihdr;
    append_be32(ihdr, static_cast<std::uint32_t>(width));
    append_be32(ihdr, static_cast<std::uint32_t>(height));
    ihdr.push_back(8);
    ihdr.push_back(color_type);
    ihdr.push_back(0);
    ihdr.push_back(0);
    ihdr.push_back(0);
    write_chunk(out, "IHDR", ihdr);
    write_chunk(out, "IDAT", idat_zlib);
    write_chunk(out, "IEND", {});
    return out;
}

}  // namespace

std::vector<std::uint8_t> build_png(const std::vector<std::uint8_t>& idat_zlib, int width,
                                     int height) {
    return build_png_with_type(idat_zlib, width, height, 2);
}

std::vector<std::uint8_t> encode_png_rgb(const std::vector<std::uint8_t>& rgb, int width,
                                          int height) {
    return build_png(compress_scanlines(rgb, width, height), width, height);
}

std::vector<std::uint8_t> encode_png_rgba(const std::vector<std::uint8_t>& rgba, int width,
                                           int height) {
    if (rgba.size() != static_cast<std::size_t>(width) * height * 4) return {};
    return build_png_with_type(compress_scanlines_rgba(rgba, width, height), width, height, 6);
}

bool write_apng(const std::string& path, const std::vector<std::vector<std::uint8_t>>& frames,
                int width, int height, int delay_num, int delay_den, bool rgba) {
    if (frames.empty()) return false;

    std::vector<std::uint8_t> out = {137, 80, 78, 71, 13, 10, 26, 10};

    std::vector<std::uint8_t> ihdr;
    append_be32(ihdr, static_cast<std::uint32_t>(width));
    append_be32(ihdr, static_cast<std::uint32_t>(height));
    ihdr.push_back(8);
    ihdr.push_back(rgba ? 6 : 2);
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
    std::ofstream out(internal::to_path(path), std::ios::binary);
    if (!out) return false;
    out.write(reinterpret_cast<const char*>(bytes.data()),
              static_cast<std::streamsize>(bytes.size()));
    return static_cast<bool>(out);
}

}  // namespace png
}  // namespace mathanim

namespace mathanim {
namespace png {

// ===========================================================================
// PNG 解码（自研 inflate：stored / fixed / dynamic Huffman + 5 种 filter）
// ===========================================================================
namespace {

class InflateReader {
public:
    InflateReader(const std::uint8_t* p, std::size_t n, std::size_t start = 0)
        : data_(p), size_(n), pos_(start) {}

    bool bit(std::uint32_t& out) {
        if (bit_cnt_ == 0) {
            if (pos_ >= size_) return false;
            bit_buf_ = data_[pos_++];
            bit_cnt_ = 8;
        }
        out = bit_buf_ & 1u;
        bit_buf_ >>= 1;
        --bit_cnt_;
        return true;
    }

    bool bits(int n, std::uint32_t& out) {
        out = 0;
        for (int i = 0; i < n; ++i) {
            std::uint32_t b = 0;
            if (!bit(b)) return false;
            out |= b << i;
        }
        return true;
    }

    void align_byte() {
        bit_buf_ = 0;
        bit_cnt_ = 0;
    }

    bool byte(std::uint8_t& out) {
        if (bit_cnt_ > 0) return false;
        if (pos_ >= size_) return false;
        out = data_[pos_++];
        return true;
    }

    std::size_t position() const { return pos_; }
    void set_position(std::size_t p) { pos_ = p; bit_buf_ = 0; bit_cnt_ = 0; }
    bool seek_bytes(std::size_t n) {
        if (pos_ + n > size_) return false;
        pos_ += n;
        bit_buf_ = 0;
        bit_cnt_ = 0;
        return true;
    }

private:
    const std::uint8_t* data_;
    std::size_t size_;
    std::size_t pos_;
    std::uint32_t bit_buf_{0};
    int bit_cnt_{0};
};

struct InflateHuffman {
    int count[16]{};
    std::vector<int> symbols;

    bool build(const std::uint8_t* lengths, int n) {
        std::fill(std::begin(count), std::end(count), 0);
        symbols.assign(static_cast<std::size_t>(n), 0);
        for (int i = 0; i < n; ++i) {
            if (lengths[i] > 15) return false;
            ++count[lengths[i]];
        }
        if (count[0] == n) return true;
        int left = 1;
        for (int len = 1; len <= 15; ++len) {
            left <<= 1;
            left -= count[len];
            if (left < 0) return false;
        }
        int offs[16]{};
        for (int len = 1; len < 15; ++len) offs[len + 1] = offs[len] + count[len];
        for (int i = 0; i < n; ++i) {
            if (lengths[i] != 0) symbols[static_cast<std::size_t>(offs[lengths[i]]++)] = i;
        }
        return true;
    }

    bool decode(InflateReader& br, int& symbol) const {
        int code = 0;
        int first = 0;
        int index = 0;
        for (int len = 1; len <= 15; ++len) {
            std::uint32_t bit = 0;
            if (!br.bit(bit)) return false;
            code = (code << 1) | static_cast<int>(bit);
            const int cnt = count[len];
            if (code - cnt < first) {
                const int pos = index + (code - first);
                if (pos < 0 || pos >= static_cast<int>(symbols.size())) return false;
                symbol = symbols[static_cast<std::size_t>(pos)];
                return true;
            }
            index += cnt;
            first += cnt;
            first <<= 1;
        }
        return false;
    }
};

bool inflate_codes(InflateReader& br, const InflateHuffman& lit, const InflateHuffman& dist,
                   std::vector<std::uint8_t>& out) {
    for (;;) {
        int sym = 0;
        if (!lit.decode(br, sym)) return false;
        if (sym < 256) {
            out.push_back(static_cast<std::uint8_t>(sym));
        } else if (sym == 256) {
            return true;
        } else if (sym <= 285) {
            const int li = sym - 257;
            if (li < 0 || li >= static_cast<int>(sizeof(kLenTable) / sizeof(kLenTable[0])))
                return false;
            const LenCode& lc = kLenTable[li];
            std::uint32_t extra = 0;
            if (!br.bits(lc.extra_bits, extra)) return false;
            const int length = static_cast<int>(lc.base) + static_cast<int>(extra);
            int dsym = 0;
            if (!dist.decode(br, dsym)) return false;
            if (dsym < 0 || dsym >= 30) return false;
            const DistCode& dc = kDistTable[dsym];
            std::uint32_t dextra = 0;
            if (!br.bits(dc.extra_bits, dextra)) return false;
            const int distance = static_cast<int>(dc.base) + static_cast<int>(dextra);
            if (distance <= 0 || static_cast<std::size_t>(distance) > out.size()) return false;
            for (int k = 0; k < length; ++k) {
                out.push_back(out[out.size() - static_cast<std::size_t>(distance)]);
            }
        } else {
            return false;
        }
    }
}

bool inflate_zlib(const std::vector<std::uint8_t>& z, std::vector<std::uint8_t>& out) {
    if (z.size() < 6) return false;
    // zlib 头：CMF/FLG，校验 (CMF<<8|FLG)%31==0 且 CM=8
    if ((z[0] & 0x0Fu) != 8) return false;
    if (((static_cast<std::uint32_t>(z[0]) << 8) | z[1]) % 31u != 0) return false;
    InflateReader br(z.data(), z.size(), 2);
    out.clear();
    for (;;) {
        std::uint32_t final_bit = 0;
        if (!br.bit(final_bit)) return false;
        std::uint32_t type = 0;
        if (!br.bits(2, type)) return false;
        if (type == 0) {
            br.align_byte();
            std::uint8_t b0 = 0, b1 = 0, b2 = 0, b3 = 0;
            if (!br.byte(b0) || !br.byte(b1) || !br.byte(b2) || !br.byte(b3)) return false;
            const int len = b0 | (b1 << 8);
            const int nlen = b2 | (b3 << 8);
            if ((len ^ 0xFFFF) != nlen) return false;
            br.set_position(br.position());
            for (int i = 0; i < len; ++i) {
                std::uint8_t b = 0;
                if (!br.byte(b)) return false;
                out.push_back(b);
            }
        } else if (type == 1) {
            std::uint8_t lit_len[288];
            std::uint8_t dist_len[32];
            for (int i = 0; i < 144; ++i) lit_len[i] = 8;
            for (int i = 144; i < 256; ++i) lit_len[i] = 9;
            for (int i = 256; i < 280; ++i) lit_len[i] = 7;
            for (int i = 280; i < 288; ++i) lit_len[i] = 8;
            for (int i = 0; i < 32; ++i) dist_len[i] = 5;
            InflateHuffman lit, dist;
            if (!lit.build(lit_len, 288) || !dist.build(dist_len, 32)) return false;
            if (!inflate_codes(br, lit, dist, out)) return false;
        } else if (type == 2) {
            std::uint32_t hlit = 0, hdist = 0, hclen = 0;
            if (!br.bits(5, hlit) || !br.bits(5, hdist) || !br.bits(4, hclen)) return false;
            const int nlit = static_cast<int>(hlit) + 257;
            const int ndist = static_cast<int>(hdist) + 1;
            const int ncode = static_cast<int>(hclen) + 4;
            if (nlit > 286 || ndist > 30) return false;
            static const int order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5,
                                          11, 4, 12, 3, 13, 2, 14, 1, 15};
            std::uint8_t code_len[19]{};
            for (int i = 0; i < ncode; ++i) {
                std::uint32_t v = 0;
                if (!br.bits(3, v)) return false;
                code_len[order[i]] = static_cast<std::uint8_t>(v);
            }
            InflateHuffman ch;
            if (!ch.build(code_len, 19)) return false;
            std::vector<std::uint8_t> lengths(static_cast<std::size_t>(nlit + ndist), 0);
            int idx = 0;
            while (idx < nlit + ndist) {
                int sym = 0;
                if (!ch.decode(br, sym)) return false;
                if (sym < 16) {
                    lengths[static_cast<std::size_t>(idx++)] = static_cast<std::uint8_t>(sym);
                } else if (sym == 16) {
                    if (idx == 0) return false;
                    std::uint32_t rep = 0;
                    if (!br.bits(2, rep)) return false;
                    const std::uint8_t prev = lengths[static_cast<std::size_t>(idx - 1)];
                    for (int k = 0; k < static_cast<int>(rep) + 3; ++k) {
                        if (idx >= nlit + ndist) return false;
                        lengths[static_cast<std::size_t>(idx++)] = prev;
                    }
                } else if (sym == 17) {
                    std::uint32_t rep = 0;
                    if (!br.bits(3, rep)) return false;
                    for (int k = 0; k < static_cast<int>(rep) + 3; ++k) {
                        if (idx >= nlit + ndist) return false;
                        lengths[static_cast<std::size_t>(idx++)] = 0;
                    }
                } else if (sym == 18) {
                    std::uint32_t rep = 0;
                    if (!br.bits(7, rep)) return false;
                    for (int k = 0; k < static_cast<int>(rep) + 11; ++k) {
                        if (idx >= nlit + ndist) return false;
                        lengths[static_cast<std::size_t>(idx++)] = 0;
                    }
                } else {
                    return false;
                }
            }
            InflateHuffman lit, dist;
            if (!lit.build(lengths.data(), nlit)) return false;
            if (!dist.build(lengths.data() + nlit, ndist)) return false;
            if (!inflate_codes(br, lit, dist, out)) return false;
        } else {
            return false;
        }
        if (final_bit) break;
    }
    return true;
}

std::uint32_t be32(const std::uint8_t* p) {
    return (static_cast<std::uint32_t>(p[0]) << 24) | (static_cast<std::uint32_t>(p[1]) << 16) |
           (static_cast<std::uint32_t>(p[2]) << 8) | static_cast<std::uint32_t>(p[3]);
}

std::uint8_t paeth(std::uint8_t a, std::uint8_t b, std::uint8_t c) {
    const int p = static_cast<int>(a) + static_cast<int>(b) - static_cast<int>(c);
    const int pa = std::abs(p - static_cast<int>(a));
    const int pb = std::abs(p - static_cast<int>(b));
    const int pc = std::abs(p - static_cast<int>(c));
    if (pa <= pb && pa <= pc) return a;
    if (pb <= pc) return b;
    return c;
}

void decode_error(std::string* err, const std::string& msg) {
    if (err) *err = msg;
}

}  // namespace

bool decode_png(const std::vector<std::uint8_t>& bytes, PngImage& out, std::string* error) {
    out = PngImage{};
    if (error) error->clear();
    static const std::uint8_t sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    if (bytes.size() < 33 || std::memcmp(bytes.data(), sig, 8) != 0) {
        decode_error(error, "not a PNG file");
        return false;
    }
    int width = 0, height = 0, bit_depth = 0, color_type = 0, interlace = 0;
    bool have_ihdr = false;
    std::vector<std::uint8_t> idat;
    std::vector<std::uint8_t> plte;
    std::vector<std::uint8_t> trns;
    std::size_t pos = 8;
    bool ended = false;
    while (pos + 12 <= bytes.size()) {
        const std::uint32_t len = be32(bytes.data() + pos);
        if (pos + 12 + static_cast<std::size_t>(len) > bytes.size()) {
            decode_error(error, "truncated PNG chunk");
            return false;
        }
        const std::uint8_t* type = bytes.data() + pos + 4;
        const std::uint8_t* data = bytes.data() + pos + 8;
        if (std::memcmp(type, "IHDR", 4) == 0 && len >= 13) {
            width = static_cast<int>(be32(data));
            height = static_cast<int>(be32(data + 4));
            bit_depth = data[8];
            color_type = data[9];
            interlace = data[12];
            have_ihdr = true;
            if (width <= 0 || height <= 0 || width > 32768 || height > 32768) {
                decode_error(error, "invalid PNG dimensions");
                return false;
            }
            if (interlace != 0) {
                decode_error(error, "interlaced PNG is not supported");
                return false;
            }
        } else if (std::memcmp(type, "PLTE", 4) == 0) {
            plte.assign(data, data + len);
        } else if (std::memcmp(type, "tRNS", 4) == 0) {
            trns.assign(data, data + len);
        } else if (std::memcmp(type, "IDAT", 4) == 0) {
            idat.insert(idat.end(), data, data + len);
        } else if (std::memcmp(type, "IEND", 4) == 0) {
            ended = true;
            break;
        }
        pos += 12 + static_cast<std::size_t>(len);
    }
    if (!have_ihdr || idat.empty()) {
        decode_error(error, "missing IHDR/IDAT");
        return false;
    }
    (void)ended;

    int channels = 0;
    switch (color_type) {
        case 0: channels = 1; break;
        case 2: channels = 3; break;
        case 3: channels = 1; break;
        case 4: channels = 2; break;
        case 6: channels = 4; break;
        default:
            decode_error(error, "unsupported PNG color type");
            return false;
    }
    if (bit_depth != 1 && bit_depth != 2 && bit_depth != 4 && bit_depth != 8 &&
        bit_depth != 16) {
        decode_error(error, "unsupported PNG bit depth");
        return false;
    }
    if (color_type != 0 && color_type != 3 && bit_depth < 8) {
        decode_error(error, "invalid bit depth for color type");
        return false;
    }
    if (color_type == 3 && plte.empty()) {
        decode_error(error, "indexed PNG without palette");
        return false;
    }

    std::vector<std::uint8_t> raw;
    if (!inflate_zlib(idat, raw)) {
        decode_error(error, "zlib/DEFLATE decode failed");
        return false;
    }
    const int bits_per_pixel = channels * bit_depth;
    const std::size_t row_bytes =
        (static_cast<std::size_t>(width) * static_cast<std::size_t>(bits_per_pixel) + 7) / 8;
    const std::size_t expected = static_cast<std::size_t>(height) * (row_bytes + 1);
    if (raw.size() < expected) {
        decode_error(error, "not enough decompressed pixel data");
        return false;
    }

    // 反滤波（原地）
    const std::size_t bpp = std::max<std::size_t>(1, (static_cast<std::size_t>(bits_per_pixel) + 7) / 8);
    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(height) * row_bytes, 0);
    for (int y = 0; y < height; ++y) {
        const std::uint8_t filter = raw[static_cast<std::size_t>(y) * (row_bytes + 1)];
        const std::uint8_t* src = raw.data() + static_cast<std::size_t>(y) * (row_bytes + 1) + 1;
        std::uint8_t* dst = pixels.data() + static_cast<std::size_t>(y) * row_bytes;
        const std::uint8_t* up =
            y > 0 ? pixels.data() + static_cast<std::size_t>(y - 1) * row_bytes : nullptr;
        for (std::size_t i = 0; i < row_bytes; ++i) {
            const std::uint8_t left = i >= bpp ? dst[i - bpp] : 0;
            const std::uint8_t upv = up ? up[i] : 0;
            const std::uint8_t ul = (up && i >= bpp) ? up[i - bpp] : 0;
            std::uint8_t v = src[i];
            switch (filter) {
                case 0: break;
                case 1: v = static_cast<std::uint8_t>(v + left); break;
                case 2: v = static_cast<std::uint8_t>(v + upv); break;
                case 3: v = static_cast<std::uint8_t>(v + ((static_cast<int>(left) + upv) >> 1)); break;
                case 4: v = static_cast<std::uint8_t>(v + paeth(left, upv, ul)); break;
                default:
                    decode_error(error, "invalid PNG filter");
                    return false;
            }
            dst[i] = v;
        }
    }

    out.width = width;
    out.height = height;
    out.rgba.assign(static_cast<std::size_t>(width) * height * 4, 0);
    auto sample = [&](int y, int x, int c) -> int {
        // 返回原始位深样值（仅支持 1/2/4/8/16 位；palette/gray 单通道）
        const std::uint8_t* row = pixels.data() + static_cast<std::size_t>(y) * row_bytes;
        if (bit_depth == 8) return row[static_cast<std::size_t>(x) * channels + c];
        if (bit_depth == 16) {
            const std::size_t i = (static_cast<std::size_t>(x) * channels + c) * 2;
            return (static_cast<int>(row[i]) << 8) | row[i + 1];
        }
        // 1/2/4 位：单通道打包
        const int per_byte = 8 / bit_depth;
        const int byte_i = x / per_byte;
        const int shift = (per_byte - 1 - (x % per_byte)) * bit_depth;
        return (row[byte_i] >> shift) & ((1 << bit_depth) - 1);
    };
    auto norm8 = [&](int v, int bits) -> std::uint8_t {
        if (bits == 16) return static_cast<std::uint8_t>(v >> 8);
        if (bits == 8) return static_cast<std::uint8_t>(v);
        const int maxv = (1 << bits) - 1;
        return static_cast<std::uint8_t>((v * 255 + maxv / 2) / maxv);
    };
    const int max_sample = bit_depth == 16 ? 65535 : ((1 << bit_depth) - 1);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            std::uint8_t r = 0, g = 0, b = 0, a = 255;
            if (color_type == 6) {
                r = norm8(sample(y, x, 0), bit_depth);
                g = norm8(sample(y, x, 1), bit_depth);
                b = norm8(sample(y, x, 2), bit_depth);
                a = norm8(sample(y, x, 3), bit_depth);
            } else if (color_type == 2) {
                const int rv = sample(y, x, 0), gv = sample(y, x, 1), bv = sample(y, x, 2);
                r = norm8(rv, bit_depth);
                g = norm8(gv, bit_depth);
                b = norm8(bv, bit_depth);
                if (trns.size() >= 6) {
                    const int tr = (trns[1] << 8) | trns[0];
                    const int tg = (trns[3] << 8) | trns[2];
                    const int tb = (trns[5] << 8) | trns[4];
                    if (rv == tr && gv == tg && bv == tb) a = 0;
                }
            } else if (color_type == 4) {
                const std::uint8_t v = norm8(sample(y, x, 0), bit_depth);
                r = g = b = v;
                a = norm8(sample(y, x, 1), bit_depth);
            } else if (color_type == 0) {
                const int v = sample(y, x, 0);
                const std::uint8_t gv = norm8(v, bit_depth);
                r = g = b = gv;
                if (trns.size() >= 2) {
                    const int tg = (trns[1] << 8) | trns[0];
                    if (v == tg) a = 0;
                }
            } else if (color_type == 3) {
                const int idx = sample(y, x, 0);
                const std::size_t pi = static_cast<std::size_t>(idx) * 3;
                if (pi + 2 < plte.size()) {
                    r = plte[pi];
                    g = plte[pi + 1];
                    b = plte[pi + 2];
                }
                if (static_cast<std::size_t>(idx) < trns.size()) a = trns[static_cast<std::size_t>(idx)];
            }
            const std::size_t oi = (static_cast<std::size_t>(y) * width + x) * 4;
            out.rgba[oi + 0] = r;
            out.rgba[oi + 1] = g;
            out.rgba[oi + 2] = b;
            out.rgba[oi + 3] = a;
            (void)max_sample;
        }
    }
    return true;
}

bool read_png_file(const std::string& path, PngImage& out, std::string* error) {
    std::ifstream in(internal::to_path(path), std::ios::binary | std::ios::ate);
    if (!in) {
        decode_error(error, "cannot open file");
        return false;
    }
    const std::streamoff sz = in.tellg();
    if (sz <= 0) {
        decode_error(error, "empty file");
        return false;
    }
    in.seekg(0, std::ios::beg);
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(sz));
    if (!in.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()))) {
        decode_error(error, "read failed");
        return false;
    }
    return decode_png(bytes, out, error);
}

}  // namespace png
}  // namespace mathanim
