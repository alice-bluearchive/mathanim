#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "mathanim/export.hpp"

namespace mathanim {
namespace gif {

/// 写 GIF89a 动图（LZW 自研；6×6×6 固定调色板 + 循环播放）。
/// frames_rgba 每帧长度必须为 width*height*4；fps ≤ 0 按 10 处理。
MATHANIM_API bool write_gif(const std::string& path,
                            const std::vector<std::vector<std::uint8_t>>& frames_rgba,
                            int width, int height, double fps = 15.0);

}  // namespace gif
}  // namespace mathanim
