#pragma once

#include <functional>

#include "mathanim/mobject.hpp"

// ---------------------------------------------------------------------------
// 缓动函数库（阶段 3）
// ---------------------------------------------------------------------------

namespace mathanim {
namespace easing {

using Function = std::function<double(double)>;

inline double linear(double t) { return t; }

inline double smooth_step(double t) { return t * t * (3.0 - 2.0 * t); }

inline double ease_in_cubic(double t) { return t * t * t; }

inline double ease_out_cubic(double t) {
    const double u = 1.0 - t;
    return 1.0 - u * u * u;
}

inline double ease_in_out_cubic(double t) {
    if (t < 0.5) return 4.0 * t * t * t;
    const double u = -2.0 * t + 2.0;
    return 1.0 - u * u * u / 2.0;
}

inline double ease_in_out_sine(double t) { return -(std::cos(PI * t) - 1.0) / 2.0; }

inline double ease_out_back(double t) {
    const double c1 = 1.70158;
    const double c3 = c1 + 1.0;
    const double u = t - 1.0;
    return 1.0 + c3 * u * u * u + c1 * u * u;
}

inline double ease_out_elastic(double t) {
    if (t <= 0.0) return 0.0;
    if (t >= 1.0) return 1.0;
    const double c4 = (2.0 * PI) / 3.0;
    return std::pow(2.0, -10.0 * t) * std::sin((t * 10.0 - 0.75) * c4) + 1.0;
}

inline double ease_out_bounce(double t) {
    const double n1 = 7.5625;
    const double d1 = 2.75;
    if (t < 1.0 / d1) return n1 * t * t;
    if (t < 2.0 / d1) {
        const double u = t - 1.5 / d1;
        return n1 * u * u + 0.75;
    }
    if (t < 2.5 / d1) {
        const double u = t - 2.25 / d1;
        return n1 * u * u + 0.9375;
    }
    const double u = t - 2.625 / d1;
    return n1 * u * u + 0.984375;
}

/// 把缓动函数作用在 [0,1] 的原始进度上
inline double apply(const Function& fn, double t) {
    if (!fn) return t;
    if (t <= 0.0) return 0.0;
    if (t >= 1.0) return 1.0;
    return fn(t);
}

}  // namespace easing
}  // namespace mathanim
