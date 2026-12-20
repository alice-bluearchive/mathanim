#include "mathanim/renderer.hpp"

namespace mathanim {

void Renderer::render(const std::vector<MobjectPtr>& objects, Canvas& canvas) const {
    for (const auto& obj : objects) {
        if (obj) canvas.draw_mobject(*obj);
    }
}

}  // namespace mathanim
