#pragma once

#include <memory>
#include <string>
#include <vector>

#include "mathanim/export.hpp"
#include "mathanim/mobject.hpp"
#include "mathanim/text.hpp"

namespace mathanim {

// ---------------------------------------------------------------------------
// 表格与代码块（阶段 5 扩展）
//
//   Table       —— 字符串网格：横竖分隔线 + 每格居中的 Text
//   MathTable   —— 每格用 MathText 排版（LaTeX 子集）
//   Code        —— 等宽字体（KaTeX_Typewriter）逐行渲染的代码块 + 背景板
//
// 都是 Mobject 组合体：位置 / 缩放 / 不透明度 / Create / FadeIn 作用于整组。
// ---------------------------------------------------------------------------
class MATHANIM_API Table : public Mobject {
public:
    Table(const std::vector<std::vector<std::string>>& cells, float cell_width = 1.6f,
          float cell_height = 0.7f, float font_size = 0.32f, const Color& line_color = WHITE,
          const Color& text_color = WHITE);

    std::size_t rows() const { return cells_.size(); }
    std::size_t cols() const { return cells_.empty() ? 0 : cells_[0].size(); }
    /// 第 r 行第 c 列的文本对象（越界返回空句柄）
    MobjectHandle cell(std::size_t r, std::size_t c) const;

    std::unique_ptr<Mobject> clone() const override;

protected:
    Table(const std::vector<std::vector<std::string>>& cells, float cell_width, float cell_height,
          float font_size, const Color& line_color, const Color& text_color, bool math);

    void rebuild();
    MobjectPtr make_cell_text(const std::string& s) const;

    std::vector<std::vector<std::string>> cells_;
    float cell_width_{1.6f};
    float cell_height_{0.7f};
    float font_size_{0.32f};
    Color line_color_{WHITE};
    Color text_color_{WHITE};
    bool math_{false};
};

/// 数学表格：每格用 MathText（LaTeX 子集）排版
class MATHANIM_API MathTable : public Table {
public:
    MathTable(const std::vector<std::vector<std::string>>& cells, float cell_width = 1.8f,
              float cell_height = 0.85f, float font_size = 0.34f,
              const Color& line_color = WHITE, const Color& text_color = WHITE);
    std::unique_ptr<Mobject> clone() const override;
};

/// 代码块：逐行等宽渲染 + 深色背景矩形（不自动折行；空行保留占位）
class MATHANIM_API Code : public Mobject {
public:
    explicit Code(const std::string& code, float font_size = 0.28f,
                  const Color& text_color = WHITE,
                  const Color& bg_color = Color{0.12f, 0.13f, 0.16f, 1.0f},
                  float padding = 0.22f);

    std::size_t line_count() const { return line_count_; }
    float block_width() const { return block_width_; }
    float block_height() const { return block_height_; }
    /// 第 i 行文本对象（越界返回空句柄）
    MobjectHandle line_at(std::size_t i) const;

    std::unique_ptr<Mobject> clone() const override;

private:
    void rebuild();

    std::string code_;
    float font_size_{0.28f};
    Color text_color_{WHITE};
    Color bg_color_{0.12f, 0.13f, 0.16f, 1.0f};
    float padding_{0.22f};
    std::size_t line_count_{0};
    float block_width_{0.0f};
    float block_height_{0.0f};
};

}  // namespace mathanim
