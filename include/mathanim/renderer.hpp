#pragma once

#include <memory>
#include <string>
#include <vector>

#include "mathanim/canvas.hpp"
#include "mathanim/mobject.hpp"

namespace mathanim {

// ---------------------------------------------------------------------------
// 渲染器：把场景里的对象画到 Canvas 上
// ---------------------------------------------------------------------------
class MATHANIM_API Renderer {
public:
    Renderer() = default;

    void render(const std::vector<MobjectPtr>& objects, Canvas& canvas) const;
};

}  // namespace mathanim
