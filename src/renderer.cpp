#include "mathanim/renderer.hpp"

#include <algorithm>
#include <cmath>

#include "mathanim/space3d.hpp"

namespace mathanim {

namespace {

/// 雾化：颜色向背景色插值（k ∈ [0,1]），不透明度同步乘 1-k
Color fog_color(Color c, const Color& bg, float k) {
    if (k <= 0.0f) return c;
    c.r += (bg.r - c.r) * k;
    c.g += (bg.g - c.g) * k;
    c.b += (bg.b - c.b) * k;
    c.a *= (1.0f - k);
    return c;
}

}  // namespace

void Renderer::render(const std::vector<MobjectPtr>& objects, ICanvas& canvas) const {
    std::vector<Primitive3D> batch;

    auto flush = [&]() {
        if (batch.empty()) return;
        // 画家算法：远的先画、近的后画；同深度保持收集顺序（稳定排序 = 确定性）
        std::stable_sort(batch.begin(), batch.end(),
                         [](const Primitive3D& a, const Primitive3D& b) {
                             return a.depth > b.depth;
                         });
        const bool use_fog = fog_strength_ > 0.0f && fog_far_ > fog_near_;
        for (const Primitive3D& p : batch) {
            Color fill = p.color;
            Color stroke = p.stroke_color;
            float width = p.stroke_width;
            if (use_fog) {
                const float t =
                    std::clamp((p.depth - fog_near_) / (fog_far_ - fog_near_), 0.0f, 1.0f);
                if (t > 0.0f) {
                    const float k = std::clamp(fog_strength_ * t, 0.0f, 1.0f);
                    fill = fog_color(fill, background_, k);
                    stroke = fog_color(stroke, background_, k);
                    width *= 1.0f + (0.45f - 1.0f) * t;
                }
            }
            if (p.fill && !p.contours.empty()) {
                if (depth_buffer_ && p.vertex_depths.size() >= p.contours[0].size()) {
                    // 逐像素深度测试：不透明面写深度，半透明面只测试不写
                    // （半透明面之间的前后关系仍由画家排序保证）
                    canvas.fill_contours_depth(p.contours, p.vertex_depths, fill,
                                               p.color.a >= 0.999f);
                } else {
                    canvas.fill_contours(p.contours, fill);
                }
            }
            if (width > 0.0f && p.points.size() >= 2) {
                canvas.stroke_path(p.points, width, stroke, false);
            }
        }
        batch.clear();
    };

    for (const auto& obj : objects) {
        if (!obj) continue;
        if (auto* o3 = dynamic_cast<Object3D*>(obj.get())) {
            o3->collect_primitives_3d(batch);
        } else {
            // 2D 对象照旧按场景顺序绘制；先把之前攒下的 3D 图元画掉，保持前后层次
            flush();
            canvas.draw_mobject(*obj);
        }
    }
    flush();
}

}  // namespace mathanim
