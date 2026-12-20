// 交叉校验：把 mathanim 的 TrueType 解析结果与 fontTools 生成的参考 JSON 比对。
// 用法：ttf_crosscheck.exe <reference.json>
#include "mathanim/truetype.hpp"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace mathanim;

namespace {

/// 极简 JSON 提取：只需要 "cp": {"advance": x, "contours": n} 这种结构
struct RefEntry {
    double advance = 0.0;
    int contours = 0;
};

std::string read_file(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return {};
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

/// 解析 "advance": 数字
double parse_number(const std::string& s, const std::string& key, std::size_t from,
                    std::size_t& pos) {
    const std::size_t k = s.find("\"" + key + "\"", from);
    if (k == std::string::npos) {
        pos = std::string::npos;
        return 0.0;
    }
    const std::size_t colon = s.find(':', k);
    if (colon == std::string::npos) {
        pos = std::string::npos;
        return 0.0;
    }
    std::size_t p = colon + 1;
    while (p < s.size() && (s[p] == ' ' || s[p] == '\t' || s[p] == '\n' || s[p] == '\r')) ++p;
    const std::size_t start = p;
    while (p < s.size() && (std::isdigit(static_cast<unsigned char>(s[p])) || s[p] == '.' ||
                            s[p] == '-' || s[p] == 'e' || s[p] == 'E' || s[p] == '+')) {
        ++p;
    }
    pos = p;
    return std::stod(s.substr(start, p - start));
}

int parse_int(const std::string& s, const std::string& key, std::size_t from, std::size_t& pos) {
    const std::size_t k = s.find("\"" + key + "\"", from);
    if (k == std::string::npos) {
        pos = std::string::npos;
        return 0;
    }
    const std::size_t colon = s.find(':', k);
    if (colon == std::string::npos) {
        pos = std::string::npos;
        return 0;
    }
    std::size_t p = colon + 1;
    while (p < s.size() && (s[p] == ' ' || s[p] == '\t' || s[p] == '\n' || s[p] == '\r')) ++p;
    const std::size_t start = p;
    while (p < s.size() && std::isdigit(static_cast<unsigned char>(s[p]))) ++p;
    pos = p;
    return std::stoi(s.substr(start, p - start));
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::printf("usage: ttf_crosscheck <reference.json>\n");
        return 2;
    }
    const std::string json = read_file(argv[1]);
    if (json.empty()) {
        std::printf("cannot read %s\n", argv[1]);
        return 2;
    }

    struct FontEntry {
        const char* label;
        const char* file;
    };
    const FontEntry fonts[] = {
        {"main", "third_party/fonts/KaTeX_Main-Regular.ttf"},
        {"math_italic", "third_party/fonts/KaTeX_Math-Italic.ttf"},
        {"size1", "third_party/fonts/KaTeX_Size1-Regular.ttf"},
        {"ams", "third_party/fonts/KaTeX_AMS-Regular.ttf"},
    };

    int total = 0;
    int failures = 0;

    for (const FontEntry& fe : fonts) {
        auto font = Font::load(fe.file);
        if (!font) {
            std::printf("[FAIL] %s: load failed\n", fe.label);
            ++failures;
            continue;
        }

        // 切出该字体在 JSON 里的区段：到下一个顶层字体键为止
        const std::string tag = std::string("\"") + fe.label + "\":";
        const std::size_t fstart = json.find(tag);
        if (fstart == std::string::npos) {
            std::printf("[FAIL] %s: not in reference\n", fe.label);
            ++failures;
            continue;
        }
        std::size_t fend = json.size();
        for (const char* other : {"main", "math_italic", "size1", "ams"}) {
            if (std::string(other) == fe.label) continue;
            const std::size_t k = json.find(std::string("\"") + other + "\":", fstart + tag.size());
            if (k != std::string::npos && k < fend) fend = k;
        }
        const std::string section = json.substr(fstart, fend - fstart);

        std::size_t pos = 0;
        int checked = 0;
        int bad = 0;

        // 逐个码位比对
        for (char32_t cp = 0x20; cp < 0x3000; ++cp) {
            // 在该字体区段内找这个码位
            const std::string key = "\"" + std::to_string(static_cast<unsigned>(cp)) + "\":";
            const std::size_t k = section.find(key, pos);
            if (k == std::string::npos) continue;
            pos = k + key.size();

            std::size_t p = k + key.size();
            const double ref_adv = parse_number(section, "advance", p, p);
            const int ref_contours = parse_int(section, "contours", p, p);

            const GlyphOutline* g = font->glyph(cp);
            ++checked;
            ++total;

            if (!g) {
                std::printf("[FAIL] %s U+%04X: fontTools 有字形，mathanim 解析失败\n", fe.label,
                            static_cast<unsigned>(cp));
                ++bad;
                ++failures;
                continue;
            }
            if (std::fabs(g->advance - ref_adv) > 1e-6) {
                std::printf("[FAIL] %s U+%04X advance: %.6f != %.6f\n", fe.label,
                            static_cast<unsigned>(cp), g->advance, ref_adv);
                ++bad;
                ++failures;
            }
            const int my_contours = static_cast<int>(g->contours.size());
            if (my_contours != ref_contours) {
                std::printf("[FAIL] %s U+%04X contours: %d != %d\n", fe.label,
                            static_cast<unsigned>(cp), my_contours, ref_contours);
                ++bad;
                ++failures;
            }
        }
        std::printf("%-12s checked=%3d mismatches=%d\n", fe.label, checked, bad);
    }

    std::printf("\nTOTAL %d comparisons, %d mismatches\n", total, failures);
    return failures == 0 ? 0 : 1;
}
