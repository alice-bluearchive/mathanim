#include "mathanim/image.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "mathanim/bezier.hpp"
#include "paths.hpp"

namespace mathanim {

namespace {

constexpr float kSvgPi = 3.14159265358979323846f;

struct Mat2D {
    float a{1.0f}, b{0.0f}, c{0.0f}, d{1.0f}, e{0.0f}, f{0.0f};
    Vec2 apply(const Vec2& p) const {
        return Vec2{a * p.x + c * p.y + e, b * p.x + d * p.y + f};
    }
};

Mat2D operator*(const Mat2D& m, const Mat2D& n) {
    // 先 n 后 m
    Mat2D r;
    r.a = m.a * n.a + m.c * n.b;
    r.b = m.b * n.a + m.d * n.b;
    r.c = m.a * n.c + m.c * n.d;
    r.d = m.b * n.c + m.d * n.d;
    r.e = m.a * n.e + m.c * n.f + m.e;
    r.f = m.b * n.e + m.d * n.f + m.f;
    return r;
}

struct SvgState {
    Mat2D xf;
    Color fill{0.0f, 0.0f, 0.0f, 1.0f};
    Color stroke{0.0f, 0.0f, 0.0f, 1.0f};
    bool has_fill{true};
    bool has_stroke{false};
    float stroke_width{1.0f};
    float opacity{1.0f};
};

std::string trim(std::string s) {
    std::size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

std::string lower(std::string s) {
    for (char& ch : s) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return s;
}

float parse_float(const std::string& s, float def = 0.0f) {
    if (s.empty()) return def;
    char* end = nullptr;
    const double v = std::strtod(s.c_str(), &end);
    if (end == s.c_str()) return def;
    return static_cast<float>(v);
}

std::vector<float> parse_numbers(const std::string& s) {
    std::vector<float> out;
    const char* p = s.c_str();
    while (*p) {
        while (*p && (std::isspace(static_cast<unsigned char>(*p)) || *p == ',')) ++p;
        if (!*p) break;
        char* end = nullptr;
        const double v = std::strtod(p, &end);
        if (end == p) {
            ++p;
            continue;
        }
        out.push_back(static_cast<float>(v));
        p = end;
    }
    return out;
}

bool parse_color(const std::string& raw, Color& out, bool& none) {
    std::string s = lower(trim(raw));
    none = false;
    if (s == "none") {
        none = true;
        return true;
    }
    if (s == "transparent") {
        out = Color{0.0f, 0.0f, 0.0f, 0.0f};
        return true;
    }
    if (s == "currentcolor") {
        out = Color{0.0f, 0.0f, 0.0f, 1.0f};
        return true;
    }
    if (!s.empty() && s[0] == '#') {
        const std::string h = s.substr(1);
        auto hex = [](char ch) -> int {
            if (ch >= '0' && ch <= '9') return ch - '0';
            if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
            if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
            return 0;
        };
        if (h.size() == 3 || h.size() == 4) {
            out.r = hex(h[0]) / 15.0f;
            out.g = hex(h[1]) / 15.0f;
            out.b = hex(h[2]) / 15.0f;
            out.a = h.size() == 4 ? hex(h[3]) / 15.0f : 1.0f;
            return true;
        }
        if (h.size() == 6 || h.size() == 8) {
            out.r = (hex(h[0]) * 16 + hex(h[1])) / 255.0f;
            out.g = (hex(h[2]) * 16 + hex(h[3])) / 255.0f;
            out.b = (hex(h[4]) * 16 + hex(h[5])) / 255.0f;
            out.a = h.size() == 8 ? (hex(h[6]) * 16 + hex(h[7])) / 255.0f : 1.0f;
            return true;
        }
        return false;
    }
    if (s.rfind("rgb(", 0) == 0 || s.rfind("rgba(", 0) == 0) {
        const std::size_t lp = s.find('(');
        const std::size_t rp = s.find(')');
        if (lp == std::string::npos || rp == std::string::npos) return false;
        const std::vector<float> v = parse_numbers(s.substr(lp + 1, rp - lp - 1));
        if (v.size() >= 3) {
            out.r = std::clamp(v[0] / 255.0f, 0.0f, 1.0f);
            out.g = std::clamp(v[1] / 255.0f, 0.0f, 1.0f);
            out.b = std::clamp(v[2] / 255.0f, 0.0f, 1.0f);
            out.a = v.size() >= 4 ? std::clamp(v[3], 0.0f, 1.0f) : 1.0f;
            return true;
        }
        return false;
    }
    static const std::map<std::string, Color> named = {
        {"black", Color{0, 0, 0, 1}},       {"white", Color{1, 1, 1, 1}},
        {"red", Color{1, 0, 0, 1}},         {"green", Color{0, 0.502f, 0, 1}},
        {"lime", Color{0, 1, 0, 1}},        {"blue", Color{0, 0, 1, 1}},
        {"yellow", Color{1, 1, 0, 1}},      {"cyan", Color{0, 1, 1, 1}},
        {"aqua", Color{0, 1, 1, 1}},        {"magenta", Color{1, 0, 1, 1}},
        {"fuchsia", Color{1, 0, 1, 1}},     {"gray", Color{0.502f, 0.502f, 0.502f, 1}},
        {"grey", Color{0.502f, 0.502f, 0.502f, 1}}, {"orange", Color{1, 0.647f, 0, 1}},
        {"purple", Color{0.502f, 0, 0.502f, 1}}, {"silver", Color{0.753f, 0.753f, 0.753f, 1}},
        {"navy", Color{0, 0, 0.502f, 1}},   {"teal", Color{0, 0.502f, 0.502f, 1}},
    };
    auto it = named.find(s);
    if (it != named.end()) {
        out = it->second;
        return true;
    }
    return false;
}

Mat2D parse_transform(const std::string& text) {
    Mat2D result;
    std::size_t i = 0;
    while (i < text.size()) {
        while (i < text.size() && (std::isspace(static_cast<unsigned char>(text[i])) || text[i] == ','))
            ++i;
        const std::size_t name_start = i;
        while (i < text.size() && (std::isalpha(static_cast<unsigned char>(text[i])) || text[i] == '-'))
            ++i;
        if (i == name_start) break;
        const std::string name = lower(text.substr(name_start, i - name_start));
        while (i < text.size() && std::isspace(static_cast<unsigned char>(text[i]))) ++i;
        if (i >= text.size() || text[i] != '(') break;
        const std::size_t lp = i;
        const std::size_t rp = text.find(')', lp);
        if (rp == std::string::npos) break;
        const std::vector<float> v = parse_numbers(text.substr(lp + 1, rp - lp - 1));
        i = rp + 1;
        Mat2D m;
        if (name == "translate" && !v.empty()) {
            m.e = v[0];
            m.f = v.size() > 1 ? v[1] : 0.0f;
        } else if (name == "scale" && !v.empty()) {
            m.a = v[0];
            m.d = v.size() > 1 ? v[1] : v[0];
        } else if (name == "rotate" && !v.empty()) {
            const float ang = v[0] * kSvgPi / 180.0f;
            const float cs = std::cos(ang), sn = std::sin(ang);
            if (v.size() >= 3) {
                Mat2D t1, r, t2;
                t1.e = v[1]; t1.f = v[2];
                r.a = cs; r.b = sn; r.c = -sn; r.d = cs;
                t2.e = -v[1]; t2.f = -v[2];
                m = t1 * r * t2;
            } else {
                m.a = cs; m.b = sn; m.c = -sn; m.d = cs;
            }
        } else if (name == "matrix" && v.size() >= 6) {
            m.a = v[0]; m.b = v[1]; m.c = v[2]; m.d = v[3]; m.e = v[4]; m.f = v[5];
        } else if (name == "skewx" && !v.empty()) {
            m.c = std::tan(v[0] * kSvgPi / 180.0f);
        } else if (name == "skewy" && !v.empty()) {
            m.b = std::tan(v[0] * kSvgPi / 180.0f);
        }
        result = result * m;
    }
    return result;
}

void apply_presentation(SvgState& st, const std::map<std::string, std::string>& attrs) {
    auto get = [&](const char* key, std::string& val) -> bool {
        auto it = attrs.find(key);
        if (it == attrs.end()) return false;
        val = trim(it->second);
        return true;
    };
    std::string v;
    if (get("fill", v)) {
        Color c;
        bool none = false;
        if (parse_color(v, c, none)) {
            st.has_fill = !none;
            if (!none) st.fill = c;
        }
    }
    if (get("stroke", v)) {
        Color c;
        bool none = false;
        if (parse_color(v, c, none)) {
            st.has_stroke = !none;
            if (!none) st.stroke = c;
        }
    }
    if (get("stroke-width", v)) st.stroke_width = std::max(0.0f, parse_float(v, st.stroke_width));
    if (get("opacity", v)) st.opacity = std::clamp(parse_float(v, 1.0f), 0.0f, 1.0f);
    if (get("transform", v)) st.xf = st.xf * parse_transform(v);
    // style="fill:...;stroke:...;opacity:..."
    if (get("style", v)) {
        std::string item;
        std::stringstream ss(v);
        while (std::getline(ss, item, ';')) {
            const std::size_t colon = item.find(':');
            if (colon == std::string::npos) continue;
            const std::string key = lower(trim(item.substr(0, colon)));
            const std::string val = trim(item.substr(colon + 1));
            if (key == "fill") {
                Color c; bool none = false;
                if (parse_color(val, c, none)) { st.has_fill = !none; if (!none) st.fill = c; }
            } else if (key == "stroke") {
                Color c; bool none = false;
                if (parse_color(val, c, none)) { st.has_stroke = !none; if (!none) st.stroke = c; }
            } else if (key == "stroke-width") {
                st.stroke_width = std::max(0.0f, parse_float(val, st.stroke_width));
            } else if (key == "opacity") {
                st.opacity = std::clamp(parse_float(val, 1.0f), 0.0f, 1.0f);
            } else if (key == "fill-opacity") {
                st.fill.a *= std::clamp(parse_float(val, 1.0f), 0.0f, 1.0f);
            } else if (key == "stroke-opacity") {
                st.stroke.a *= std::clamp(parse_float(val, 1.0f), 0.0f, 1.0f);
            } else if (key == "display") {
                if (lower(val) == "none") st.opacity = 0.0f;
            }
        }
    }
}

void flatten_cubic(const Vec2& p0, const Vec2& c1, const Vec2& c2, const Vec2& p3,
                   std::vector<Vec2>& out, int depth = 0) {
    // 简单自适应：控制点到弦距离 > 0.15 就细分
    auto dist = [](const Vec2& p, const Vec2& a, const Vec2& b) {
        const Vec2 ab = b - a;
        const float len2 = ab.x * ab.x + ab.y * ab.y;
        if (len2 < 1e-12f) return (p - a).length();
        const float t = std::clamp(((p - a).x * ab.x + (p - a).y * ab.y) / len2, 0.0f, 1.0f);
        return (p - Vec2{a.x + ab.x * t, a.y + ab.y * t}).length();
    };
    if (depth >= 10 || std::max(dist(c1, p0, p3), dist(c2, p0, p3)) < 0.15f) {
        if (out.empty() || (out.back() - p3).length() > 1e-5f) out.push_back(p3);
        return;
    }
    const Vec2 p01 = (p0 + c1) * 0.5f, p12 = (c1 + c2) * 0.5f, p23 = (c2 + p3) * 0.5f;
    const Vec2 p012 = (p01 + p12) * 0.5f, p123 = (p12 + p23) * 0.5f;
    const Vec2 mid = (p012 + p123) * 0.5f;
    flatten_cubic(p0, p01, p012, mid, out, depth + 1);
    flatten_cubic(mid, p123, p23, p3, out, depth + 1);
}

void flatten_quad(const Vec2& p0, const Vec2& q, const Vec2& p2, std::vector<Vec2>& out) {
    const Vec2 c1 = p0 + (q - p0) * (2.0f / 3.0f);
    const Vec2 c2 = p2 + (q - p2) * (2.0f / 3.0f);
    flatten_cubic(p0, c1, c2, p2, out);
}

/// SVG 椭圆弧 → 折线（端点参数化 → 中心参数化 → 每 90° 三次近似）
void flatten_arc(const Vec2& p0, float rx, float ry, float phi_deg, int large_arc, int sweep,
                 const Vec2& p1, std::vector<Vec2>& out) {
    rx = std::fabs(rx);
    ry = std::fabs(ry);
    if (rx < 1e-6f || ry < 1e-6f) {
        out.push_back(p1);
        return;
    }
    const float phi = phi_deg * kSvgPi / 180.0f;
    const float cp = std::cos(phi), sp = std::sin(phi);
    auto rot = [&](const Vec2& v) { return Vec2{v.x * cp + v.y * sp, -v.x * sp + v.y * cp}; };
    auto unrot = [&](const Vec2& v) { return Vec2{v.x * cp - v.y * sp, v.x * sp + v.y * cp}; };
    const Vec2 d = (p0 - p1) * 0.5f;
    const Vec2 d1 = rot(d);
    float rx2 = rx * rx, ry2 = ry * ry;
    const float x1p2 = d1.x * d1.x, y1p2 = d1.y * d1.y;
    const float lambda = x1p2 / rx2 + y1p2 / ry2;
    if (lambda > 1.0f) {
        const float s = std::sqrt(lambda);
        rx *= s;
        ry *= s;
        rx2 = rx * rx;
        ry2 = ry * ry;
    }
    const float num = std::max(0.0f, rx2 * ry2 - rx2 * y1p2 - ry2 * x1p2);
    const float den = rx2 * y1p2 + ry2 * x1p2;
    float coef = den > 1e-12f ? std::sqrt(num / den) : 0.0f;
    if (large_arc == sweep) coef = -coef;
    const Vec2 c1p{-coef * ry * d1.y / rx, coef * rx * d1.x / ry};
    const Vec2 c = unrot(c1p) + (p0 + p1) * 0.5f;
    auto angle = [](float ux, float uy, float vx, float vy) {
        const float dot = ux * vx + uy * vy;
        const float len = std::sqrt((ux * ux + uy * uy) * (vx * vx + vy * vy));
        float a = std::acos(std::clamp(dot / std::max(len, 1e-9f), -1.0f, 1.0f));
        if (ux * vy - uy * vx < 0.0f) a = -a;
        return a;
    };
    const Vec2 v0 = rot(Vec2{(p0.x - c.x), (p0.y - c.y)});
    const Vec2 v1 = rot(Vec2{(p1.x - c.x), (p1.y - c.y)});
    float ux = (v0.x - rx2 * 0) / rx;
    (void)ux;
    const float theta1 = std::atan2(v0.y / ry, v0.x / rx);
    float dtheta = angle(v0.x / rx, v0.y / ry, v1.x / rx, v1.y / ry);
    if (!sweep && dtheta > 0.0f) dtheta -= 2.0f * kSvgPi;
    if (sweep && dtheta < 0.0f) dtheta += 2.0f * kSvgPi;
    const int segs = std::max(1, static_cast<int>(std::ceil(std::fabs(dtheta) / (kSvgPi * 0.5f))));
    const float delta = dtheta / static_cast<float>(segs);
    const float k = 4.0f / 3.0f * std::tan(delta * 0.25f);
    auto point = [&](float ang) {
        const Vec2 p{std::cos(ang) * rx, std::sin(ang) * ry};
        return unrot(p) + c;
    };
    auto deriv = [&](float ang) {
        const Vec2 p{-std::sin(ang) * rx, std::cos(ang) * ry};
        return unrot(p);
    };
    for (int i = 0; i < segs; ++i) {
        const float a0 = theta1 + delta * static_cast<float>(i);
        const float a1 = a0 + delta;
        const Vec2 q0 = i == 0 ? p0 : point(a0);
        const Vec2 q3 = i == segs - 1 ? p1 : point(a1);
        const Vec2 ctrl1 = q0 + deriv(a0) * k;
        const Vec2 ctrl2 = q3 - deriv(a1) * k;
        flatten_cubic(q0, ctrl1, ctrl2, q3, out);
    }
}

/// 解析 path 的 d 字符串 → 子路径点表
std::vector<std::vector<Vec2>> parse_svg_path(const std::string& d) {
    std::vector<std::vector<Vec2>> subs;
    std::vector<Vec2> cur;
    Vec2 pos{0, 0}, start{0, 0}, last_ctrl{0, 0}, last_qctrl{0, 0};
    char cmd = 0, prev_cmd = 0;
    std::size_t i = 0;
    auto skip_sep = [&] {
        while (i < d.size() && (std::isspace(static_cast<unsigned char>(d[i])) || d[i] == ','))
            ++i;
    };
    auto has_num = [&] {
        skip_sep();
        if (i >= d.size()) return false;
        const char c = d[i];
        return std::isdigit(static_cast<unsigned char>(c)) || c == '+' || c == '-' || c == '.';
    };
    auto read_num = [&]() -> float {
        skip_sep();
        char* end = nullptr;
        const double v = std::strtod(d.c_str() + i, &end);
        if (end == d.c_str() + i) return 0.0f;
        i = static_cast<std::size_t>(end - d.c_str());
        return static_cast<float>(v);
    };
    auto flush = [&] {
        if (cur.size() >= 2) subs.push_back(cur);
        cur.clear();
    };
    while (i < d.size()) {
        skip_sep();
        if (i >= d.size()) break;
        if (std::isalpha(static_cast<unsigned char>(d[i])) && d[i] != 'e' && d[i] != 'E') {
            cmd = d[i++];
        } else if (cmd == 0) {
            ++i;
            continue;
        }
        const bool rel = std::islower(static_cast<unsigned char>(cmd)) != 0;
        const char up = static_cast<char>(std::toupper(static_cast<unsigned char>(cmd)));
        auto coord = [&](float x, float y) -> Vec2 {
            return rel ? Vec2{pos.x + x, pos.y + y} : Vec2{x, y};
        };
        if (up == 'Z') {
            if (!cur.empty()) {
                cur.push_back(start);
                if (cur.size() >= 2) subs.push_back(cur);
            }
            cur.clear();
            pos = start;
            prev_cmd = cmd;
            continue;
        }
        if (up == 'M') {
            if (!has_num()) { ++i; continue; }
            const float x = read_num(), y = read_num();
            if (!cur.empty()) flush();
            pos = coord(x, y);
            start = pos;
            cur.push_back(pos);
            cmd = rel ? 'l' : 'L';
            prev_cmd = 'M';
            continue;
        }
        if (up == 'L') {
            if (!has_num()) { ++i; continue; }
            pos = coord(read_num(), read_num());
            cur.push_back(pos);
        } else if (up == 'H') {
            if (!has_num()) { ++i; continue; }
            const float x = read_num();
            pos.x = rel ? pos.x + x : x;
            cur.push_back(pos);
        } else if (up == 'V') {
            if (!has_num()) { ++i; continue; }
            const float y = read_num();
            pos.y = rel ? pos.y + y : y;
            cur.push_back(pos);
        } else if (up == 'C') {
            if (!has_num()) { ++i; continue; }
            const Vec2 c1 = coord(read_num(), read_num());
            const Vec2 c2 = coord(read_num(), read_num());
            const Vec2 end = coord(read_num(), read_num());
            if (cur.empty()) cur.push_back(pos);
            flatten_cubic(pos, c1, c2, end, cur);
            last_ctrl = c2;
            pos = end;
        } else if (up == 'S') {
            if (!has_num()) { ++i; continue; }
            const Vec2 c1 = (prev_cmd == 'C' || prev_cmd == 'c' || prev_cmd == 'S' || prev_cmd == 's')
                                ? Vec2{2 * pos.x - last_ctrl.x, 2 * pos.y - last_ctrl.y}
                                : pos;
            const Vec2 c2 = coord(read_num(), read_num());
            const Vec2 end = coord(read_num(), read_num());
            if (cur.empty()) cur.push_back(pos);
            flatten_cubic(pos, c1, c2, end, cur);
            last_ctrl = c2;
            pos = end;
        } else if (up == 'Q') {
            if (!has_num()) { ++i; continue; }
            const Vec2 q = coord(read_num(), read_num());
            const Vec2 end = coord(read_num(), read_num());
            if (cur.empty()) cur.push_back(pos);
            flatten_quad(pos, q, end, cur);
            last_qctrl = q;
            pos = end;
        } else if (up == 'T') {
            if (!has_num()) { ++i; continue; }
            const Vec2 q = (prev_cmd == 'Q' || prev_cmd == 'q' || prev_cmd == 'T' || prev_cmd == 't')
                               ? Vec2{2 * pos.x - last_qctrl.x, 2 * pos.y - last_qctrl.y}
                               : pos;
            const Vec2 end = coord(read_num(), read_num());
            if (cur.empty()) cur.push_back(pos);
            flatten_quad(pos, q, end, cur);
            last_qctrl = q;
            pos = end;
        } else if (up == 'A') {
            if (!has_num()) { ++i; continue; }
            const float rx = read_num(), ry = read_num(), rot = read_num();
            const int large = static_cast<int>(std::lround(read_num()));
            const int sweep = static_cast<int>(std::lround(read_num()));
            const Vec2 end = coord(read_num(), read_num());
            if (cur.empty()) cur.push_back(pos);
            flatten_arc(pos, rx, ry, rot, large, sweep, end, cur);
            pos = end;
        } else {
            ++i;
        }
        prev_cmd = cmd;
    }
    flush();
    return subs;
}

struct SvgContext {
    SvgState st;
    std::vector<MobjectPtr> shapes;

    void emit(const std::vector<std::vector<Vec2>>& subs, bool close) {
        if (st.opacity <= 0.001f) return;
        for (const auto& sub : subs) {
            if (sub.size() < 2) continue;
            std::vector<Vec2> pts;
            pts.reserve(sub.size());
            for (const Vec2& p : sub) pts.push_back(st.xf.apply(p));
            auto path = std::make_shared<PathMobject>();
            path->set_points(std::move(pts));
            path->set_fill(st.has_fill);
            if (st.has_fill) {
                Color c = st.fill;
                c.a *= st.opacity;
                path->set_color(c);
            }
            if (st.has_stroke) {
                Color s = st.stroke;
                s.a *= st.opacity;
                path->set_stroke(s, std::max(0.001f, st.stroke_width));
            } else {
                path->set_stroke(st.fill, 0.0f);
            }
            if (!close && !st.has_stroke) path->set_fill(false);
            shapes.push_back(path);
        }
    }
};

std::string xml_unescape(std::string s) {
    auto rep = [&](const std::string& from, const std::string& to) {
        std::size_t p = 0;
        while ((p = s.find(from, p)) != std::string::npos) {
            s.replace(p, from.size(), to);
            p += to.size();
        }
    };
    rep("&amp;", "&");
    rep("&lt;", "<");
    rep("&gt;", ">");
    rep("&quot;", "\"");
    rep("&apos;", "'");
    return s;
}

}  // namespace

bool SVGMobject::parse(const std::string& svg_text, float height) {
    children_.clear();
    width_ = height_ = 0.0f;
    SvgContext ctx;
    std::vector<SvgState> stack;
    std::size_t i = 0;
    auto skip_ws = [&] {
        while (i < svg_text.size() && std::isspace(static_cast<unsigned char>(svg_text[i]))) ++i;
    };
    while (i < svg_text.size()) {
        const std::size_t lt = svg_text.find('<', i);
        if (lt == std::string::npos) break;
        i = lt;
        if (svg_text.compare(i, 4, "<!--") == 0) {
            const std::size_t end = svg_text.find("-->", i + 4);
            i = end == std::string::npos ? svg_text.size() : end + 3;
            continue;
        }
        if (svg_text.compare(i, 2, "<?") == 0) {
            const std::size_t end = svg_text.find("?>", i + 2);
            i = end == std::string::npos ? svg_text.size() : end + 2;
            continue;
        }
        if (svg_text.compare(i, 9, "<!DOCTYPE") == 0 || svg_text.compare(i, 2, "<!") == 0) {
            const std::size_t end = svg_text.find('>', i + 2);
            i = end == std::string::npos ? svg_text.size() : end + 1;
            continue;
        }
        ++i;  // '<'
        skip_ws();
        if (i >= svg_text.size()) break;
        if (svg_text[i] == '/') {
            ++i;
            std::string close_name;
            while (i < svg_text.size() && svg_text[i] != '>') {
                if (std::isalnum(static_cast<unsigned char>(svg_text[i])) || svg_text[i] == '-' ||
                    svg_text[i] == ':' || svg_text[i] == '_') {
                    close_name.push_back(static_cast<char>(
                        std::tolower(static_cast<unsigned char>(svg_text[i]))));
                }
                ++i;
            }
            if (i < svg_text.size()) ++i;
            if (close_name == "g" && !stack.empty()) {
                ctx.st = stack.back();
                stack.pop_back();
            }
            continue;
        }
        if (svg_text[i] == '!') {
            while (i < svg_text.size() && svg_text[i] != '>') ++i;
            if (i < svg_text.size()) ++i;
            continue;
        }
        const std::size_t name_start = i;
        while (i < svg_text.size() &&
               (std::isalnum(static_cast<unsigned char>(svg_text[i])) || svg_text[i] == '-' ||
                svg_text[i] == ':' || svg_text[i] == '_'))
            ++i;
        const std::string name = lower(svg_text.substr(name_start, i - name_start));
        std::map<std::string, std::string> attrs;
        bool self_closing = false;
        while (i < svg_text.size()) {
            while (i < svg_text.size() && std::isspace(static_cast<unsigned char>(svg_text[i]))) ++i;
            if (i >= svg_text.size()) break;
            if (svg_text[i] == '>') {
                ++i;
                break;
            }
            if (svg_text[i] == '/' && i + 1 < svg_text.size() && svg_text[i + 1] == '>') {
                self_closing = true;
                i += 2;
                break;
            }
            const std::size_t key_start = i;
            while (i < svg_text.size() && svg_text[i] != '=' && svg_text[i] != '>' &&
                   !std::isspace(static_cast<unsigned char>(svg_text[i])))
                ++i;
            const std::string key = lower(svg_text.substr(key_start, i - key_start));
            while (i < svg_text.size() && std::isspace(static_cast<unsigned char>(svg_text[i]))) ++i;
            std::string val;
            if (i < svg_text.size() && svg_text[i] == '=') {
                ++i;
                while (i < svg_text.size() && std::isspace(static_cast<unsigned char>(svg_text[i])))
                    ++i;
                if (i < svg_text.size() && (svg_text[i] == '"' || svg_text[i] == '\'')) {
                    const char q = svg_text[i++];
                    const std::size_t vs = i;
                    while (i < svg_text.size() && svg_text[i] != q) ++i;
                    val = xml_unescape(svg_text.substr(vs, i - vs));
                    if (i < svg_text.size()) ++i;
                }
            }
            if (!key.empty()) attrs[key] = val;
        }

        if (name == "svg") {
            // 只认 viewBox 作为尺寸参考；其余属性沿用默认
        } else if (name == "g") {
            SvgState next = ctx.st;
            apply_presentation(next, attrs);
            stack.push_back(ctx.st);
            ctx.st = next;
            if (self_closing) {
                ctx.st = stack.back();
                stack.pop_back();
            }
        } else if (name == "path") {
            SvgState st = ctx.st;
            apply_presentation(st, attrs);
            const auto it = attrs.find("d");
            if (it != attrs.end()) {
                SvgContext local;
                local.st = st;
                local.shapes = ctx.shapes;
                const auto subs = parse_svg_path(it->second);
                local.emit(subs, true);
                ctx.shapes = std::move(local.shapes);
            }
            if (!self_closing && !stack.empty()) { /* 非自闭合 path 一般无内容 */ }
        } else if (name == "circle" || name == "ellipse") {
            SvgState st = ctx.st;
            apply_presentation(st, attrs);
            const float cx = parse_float(attrs.count("cx") ? attrs["cx"] : "0");
            const float cy = parse_float(attrs.count("cy") ? attrs["cy"] : "0");
            const float rx = parse_float(attrs.count(name == "circle" ? "r" : "rx")
                                             ? attrs[name == "circle" ? "r" : "rx"] : "0");
            const float ry = name == "circle" ? rx : parse_float(attrs.count("ry") ? attrs["ry"] : std::to_string(rx));
            std::vector<Vec2> pts;
            const int seg = 4;
            const float k = 4.0f / 3.0f * std::tan(kSvgPi / (2.0f * seg));
            Vec2 first;
            for (int s = 0; s < seg; ++s) {
                const float a0 = 2.0f * kSvgPi * static_cast<float>(s) / seg;
                const float a1 = 2.0f * kSvgPi * static_cast<float>(s + 1) / seg;
                const Vec2 p0{cx + std::cos(a0) * rx, cy + std::sin(a0) * ry};
                const Vec2 p3{cx + std::cos(a1) * rx, cy + std::sin(a1) * ry};
                const Vec2 t0{-std::sin(a0) * rx, std::cos(a0) * ry};
                const Vec2 t1{-std::sin(a1) * rx, std::cos(a1) * ry};
                if (s == 0) { first = p0; pts.push_back(p0); }
                flatten_cubic(p0, p0 + t0 * k, p3 - t1 * k, p3, pts);
            }
            if (pts.size() > 1 && (pts.back() - first).length() < 1e-4f) pts.pop_back();
            SvgContext local;
            local.st = st;
            local.shapes = ctx.shapes;
            local.emit({pts}, true);
            ctx.shapes = std::move(local.shapes);
        } else if (name == "rect") {
            SvgState st = ctx.st;
            apply_presentation(st, attrs);
            const float x = parse_float(attrs.count("x") ? attrs["x"] : "0");
            const float y = parse_float(attrs.count("y") ? attrs["y"] : "0");
            const float w = parse_float(attrs.count("width") ? attrs["width"] : "0");
            const float h = parse_float(attrs.count("height") ? attrs["height"] : "0");
            if (w > 0 && h > 0) {
                std::vector<Vec2> pts = {{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}};
                SvgContext local;
                local.st = st;
                local.shapes = ctx.shapes;
                local.emit({pts}, true);
                ctx.shapes = std::move(local.shapes);
            }
        } else if (name == "line") {
            SvgState st = ctx.st;
            apply_presentation(st, attrs);
            const float x1 = parse_float(attrs.count("x1") ? attrs["x1"] : "0");
            const float y1 = parse_float(attrs.count("y1") ? attrs["y1"] : "0");
            const float x2 = parse_float(attrs.count("x2") ? attrs["x2"] : "0");
            const float y2 = parse_float(attrs.count("y2") ? attrs["y2"] : "0");
            SvgContext local;
            local.st = st;
            local.st.has_fill = false;
            local.st.has_stroke = true;
            local.shapes = ctx.shapes;
            local.emit({{Vec2{x1, y1}, Vec2{x2, y2}}}, false);
            ctx.shapes = std::move(local.shapes);
        } else if (name == "polyline" || name == "polygon") {
            SvgState st = ctx.st;
            apply_presentation(st, attrs);
            const auto it = attrs.find("points");
            if (it != attrs.end()) {
                const std::vector<float> nums = parse_numbers(it->second);
                std::vector<Vec2> pts;
                for (std::size_t k = 0; k + 1 < nums.size(); k += 2) pts.push_back({nums[k], nums[k + 1]});
                SvgContext local;
                local.st = st;
                if (name == "polyline") local.st.has_fill = false;
                local.shapes = ctx.shapes;
                local.emit({pts}, name == "polygon");
                ctx.shapes = std::move(local.shapes);
            }
        } else if (name == "style" || name == "defs" || name == "title" || name == "desc" ||
                   name == "metadata") {
            if (!self_closing) {
                const std::string close = "</" + name + ">";
                const std::size_t end = svg_text.find(close, i);
                if (end == std::string::npos) break;
                i = end + close.size();
            }
        }
        (void)self_closing;
    }

    if (ctx.shapes.empty()) return false;

    // 计算全部形状的包围盒 → 居中并缩放到目标高度（SVG y 轴向下，翻成数学 y 向上）
    float minx = 1e30f, maxx = -1e30f, miny = 1e30f, maxy = -1e30f;
    for (const auto& m : ctx.shapes) {
        if (auto* p = dynamic_cast<PathMobject*>(m.get())) {
            for (const Vec2& q : p->points()) {
                minx = std::min(minx, q.x);
                maxx = std::max(maxx, q.x);
                miny = std::min(miny, q.y);
                maxy = std::max(maxy, q.y);
            }
        }
    }
    const float w = maxx - minx, h = maxy - miny;
    if (w <= 1e-6f || h <= 1e-6f) return false;
    const float target_h = height > 0.0f ? height : (std::max(w / h, 1.0f) > 2.0f ? 2.5f : 4.0f);
    const float s = target_h / h;
    const float cx = (minx + maxx) * 0.5f, cy = (miny + maxy) * 0.5f;
    for (const auto& m : ctx.shapes) {
        if (auto* p = dynamic_cast<PathMobject*>(m.get())) {
            std::vector<Vec2> out;
            out.reserve(p->points().size());
            for (const Vec2& q : p->points()) {
                out.push_back(Vec2{(q.x - cx) * s, -(q.y - cy) * s});
            }
            p->set_points(std::move(out));
            if (p->stroke_width() > 0.0f) p->set_stroke(p->stroke_color(), p->stroke_width() * s);
        }
    }
    width_ = w * s;
    height_ = target_h;
    for (auto& m : ctx.shapes) children_.push_back(m);
    return true;
}

bool SVGMobject::load(const std::string& path, float height) {
    std::ifstream in(internal::to_path(path), std::ios::binary);
    if (!in) return false;
    std::ostringstream ss;
    ss << in.rdbuf();
    return parse(ss.str(), height);
}

std::size_t SVGMobject::path_point_count() const {
    std::size_t n = 0;
    for (const auto& c : children_) {
        if (const auto* p = dynamic_cast<const PathMobject*>(c.get())) n += p->points().size();
    }
    return n;
}

std::unique_ptr<Mobject> SVGMobject::clone() const {
    auto c = std::make_unique<SVGMobject>();
    c->copy_state_from(*this);
    c->width_ = width_;
    c->height_ = height_;
    return c;
}

std::shared_ptr<SVGMobject> load_svg(const std::string& path, float height) {
    auto svg = std::make_shared<SVGMobject>();
    if (!svg->load(path, height)) return nullptr;
    return svg;
}

MobjectHandle make_svg(const std::string& path, float height) {
    auto svg = load_svg(path, height);
    if (!svg) return MobjectHandle();
    return MobjectHandle(std::static_pointer_cast<Mobject>(svg));
}

}  // namespace mathanim
