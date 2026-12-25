#include "mathanim/table.hpp"

#include <algorithm>
#include <sstream>

#include "mathanim/shapes.hpp"

namespace mathanim {

namespace {

/// 把对象几何中心挪到 target（用包围盒中心，比 position 准）
void center_on(Mobject& m, const Vec2& target) {
    Vec2 lo{}, hi{};
    if (!m.world_bounds(lo, hi)) {
        m.move_to(target);
        return;
    }
    const Vec2 center = (lo + hi) * 0.5f;
    m.shift(target - center);
}

std::vector<std::string> split_lines(const std::string& text) {
    std::vector<std::string> lines;
    std::string cur;
    for (char c : text) {
        if (c == '\r') continue;
        if (c == '\n') {
            lines.push_back(cur);
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    lines.push_back(cur);
    return lines;
}

}  // namespace

// ---------------------------------------------------------------------------
// Table / MathTable
// ---------------------------------------------------------------------------
Table::Table(const std::vector<std::vector<std::string>>& cells, float cell_width,
             float cell_height, float font_size, const Color& line_color,
             const Color& text_color)
    : Table(cells, cell_width, cell_height, font_size, line_color, text_color, false) {}

Table::Table(const std::vector<std::vector<std::string>>& cells, float cell_width,
             float cell_height, float font_size, const Color& line_color,
             const Color& text_color, bool math)
    : cells_(cells), cell_width_(cell_width > 1e-4f ? cell_width : 1.6f),
      cell_height_(cell_height > 1e-4f ? cell_height : 0.7f), font_size_(font_size),
      line_color_(line_color), text_color_(text_color), math_(math) {
    rebuild();
}

MobjectPtr Table::make_cell_text(const std::string& s) const {
    const auto fonts = FontSet::load_default();
    if (math_) {
        auto t = std::make_shared<MathText>(s, font_size_, fonts);
        t->set_color(text_color_);
        return t;
    }
    auto t = std::make_shared<Text>(s, font_size_, fonts);
    t->set_color(text_color_);
    return t;
}

void Table::rebuild() {
    children_.clear();
    const std::size_t rows_n = cells_.size();
    std::size_t cols_n = 0;
    for (const auto& row : cells_) cols_n = std::max(cols_n, row.size());
    if (rows_n == 0 || cols_n == 0) return;

    const float total_w = static_cast<float>(cols_n) * cell_width_;
    const float total_h = static_cast<float>(rows_n) * cell_height_;

    // 网格线：先加 rows+1 条横线、再加 cols+1 条竖线（描边、不填充）
    for (std::size_t r = 0; r <= rows_n; ++r) {
        const float y = total_h * 0.5f - static_cast<float>(r) * cell_height_;
        auto line = std::make_shared<Line>(Vec2{-total_w * 0.5f, y}, Vec2{total_w * 0.5f, y});
        line->set_fill(false).set_stroke(line_color_, 0.025f);
        add_child(line);
    }
    for (std::size_t c = 0; c <= cols_n; ++c) {
        const float x = -total_w * 0.5f + static_cast<float>(c) * cell_width_;
        auto line = std::make_shared<Line>(Vec2{x, -total_h * 0.5f}, Vec2{x, total_h * 0.5f});
        line->set_fill(false).set_stroke(line_color_, 0.025f);
        add_child(line);
    }

    // 单元格文本：按包围盒中心对齐到格子中心
    for (std::size_t r = 0; r < rows_n; ++r) {
        for (std::size_t c = 0; c < cols_n; ++c) {
            const std::string s = (c < cells_[r].size()) ? cells_[r][c] : std::string();
            auto text = make_cell_text(s);
            const Vec2 center{-total_w * 0.5f + (static_cast<float>(c) + 0.5f) * cell_width_,
                              total_h * 0.5f - (static_cast<float>(r) + 0.5f) * cell_height_};
            center_on(*text, center);
            add_child(text);
        }
    }
}

MobjectHandle Table::cell(std::size_t r, std::size_t c) const {
    const std::size_t cols_n = cols();
    if (r >= rows() || c >= cols_n) return MobjectHandle();
    const std::size_t lines = rows() + cols() + 2;
    const std::size_t idx = lines + r * cols_n + c;
    if (idx >= children_.size()) return MobjectHandle();
    return MobjectHandle(children_[idx]);
}

std::unique_ptr<Mobject> Table::clone() const {
    auto t = std::unique_ptr<Table>(new Table(cells_, cell_width_, cell_height_, font_size_,
                                              line_color_, text_color_, math_));
    t->copy_state_from(*this);
    return t;
}

MathTable::MathTable(const std::vector<std::vector<std::string>>& cells, float cell_width,
                     float cell_height, float font_size, const Color& line_color,
                     const Color& text_color)
    : Table(cells, cell_width, cell_height, font_size, line_color, text_color, true) {}

std::unique_ptr<Mobject> MathTable::clone() const {
    auto t = std::make_unique<MathTable>(cells_, cell_width_, cell_height_, font_size_,
                                         line_color_, text_color_);
    t->copy_state_from(*this);
    return t;
}

// ---------------------------------------------------------------------------
// Code
// ---------------------------------------------------------------------------
Code::Code(const std::string& code, float font_size, const Color& text_color,
           const Color& bg_color, float padding)
    : code_(code), font_size_(font_size > 1e-4f ? font_size : 0.28f), text_color_(text_color),
      bg_color_(bg_color), padding_(std::max(0.0f, padding)) {
    rebuild();
}

void Code::rebuild() {
    children_.clear();
    const auto fonts = FontSet::load_default();
    const std::vector<std::string> lines = split_lines(code_);
    line_count_ = lines.size();

    // Text 的左对齐按"墨迹包围盒"对齐，行首空格会被吃掉：
    // 这里按 Typewriter 的空格步进（0.525 em）手动补回缩进
    const float space_adv = 0.525f * font_size_;
    std::vector<std::shared_ptr<Text>> texts;
    std::vector<float> indents;
    texts.reserve(lines.size());
    indents.reserve(lines.size());
    float max_w = 0.0f;
    for (const std::string& line : lines) {
        auto t = std::make_shared<Text>(line.empty() ? " " : line, font_size_, fonts);
        t->set_family(FontFamily::Typewriter);
        t->set_alignment(TextAlign::Left);
        t->set_color(text_color_);
        std::size_t leading = 0;
        while (leading < line.size() && line[leading] == ' ') ++leading;
        const float indent = static_cast<float>(leading) * space_adv;
        indents.push_back(indent);
        max_w = std::max(max_w, indent + t->width());
        texts.push_back(std::move(t));
    }

    const float line_h = font_size_ * 1.4f;
    block_width_ = max_w + 2.0f * padding_;
    block_height_ = static_cast<float>(line_count_) * line_h + 2.0f * padding_;

    auto bg = std::make_shared<Rectangle>(block_width_, block_height_);
    bg->set_fill(true).set_color(bg_color_);
    add_child(bg);

    for (std::size_t i = 0; i < texts.size(); ++i) {
        const float x = -block_width_ * 0.5f + padding_ + indents[i];
        const float y = block_height_ * 0.5f - padding_ - line_h * static_cast<float>(i) -
                        font_size_ * 0.78f;
        texts[i]->move_to(Vec2{x, y});
        add_child(texts[i]);
    }
}

MobjectHandle Code::line_at(std::size_t i) const {
    if (i >= line_count_ || i + 1 >= children_.size()) return MobjectHandle();
    return MobjectHandle(children_[i + 1]);
}

std::unique_ptr<Mobject> Code::clone() const {
    auto c = std::make_unique<Code>(code_, font_size_, text_color_, bg_color_, padding_);
    c->copy_state_from(*this);
    return c;
}

}  // namespace mathanim
