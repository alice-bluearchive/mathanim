#include "mathanim/timeline.hpp"

#include <algorithm>
#include <unordered_map>

namespace mathanim {

namespace {

/// 动画在时刻 t 的局部进度（<0 表示还没开始）
double local_progress(const Animation& a, double t) {
    if (a.duration() > 1e-9) return (t - a.start_time()) / a.duration();
    // 零时长动画（Restore / AlwaysRedraw）：未到起点时同样算"尚未开始"，
    // 否则它会提前抢走 driver，把前面正在播放的动画顶掉
    return (t >= a.start_time()) ? 1.0 : -1.0;
}

}  // namespace

Timeline& Timeline::add(AnimationPtr anim, double start_time) {
    if (!anim) return *this;

    if (start_time < 0.0) {
        anim->set_start_time(cursor_);
        cursor_ = anim->start_time() + anim->duration();
    } else {
        anim->set_start_time(start_time);
        cursor_ = std::max(cursor_, start_time + anim->duration());
    }
    animations_.push_back(std::move(anim));
    return *this;
}

Timeline& Timeline::add_parallel(std::vector<AnimationPtr> anims) {
    if (anims.empty()) return *this;
    const double start = cursor_;
    double longest = 0.0;
    for (auto& a : anims) {
        if (!a) continue;
        longest = std::max(longest, a->duration());
        a->set_start_time(start);
        animations_.push_back(a);
    }
    cursor_ = start + longest;
    return *this;
}

Timeline& Timeline::add_lagged(std::vector<AnimationPtr> anims, double lag) {
    if (anims.empty()) return *this;
    const double start = cursor_;
    double last_end = start;
    for (std::size_t i = 0; i < anims.size(); ++i) {
        auto& a = anims[i];
        if (!a) continue;
        // 错开启动：第 i 个动画在 start + i*lag 开始（不是等前一个结束）
        a->set_start_time(start + static_cast<double>(i) * lag);
        last_end = std::max(last_end, a->start_time() + a->duration());
        animations_.push_back(a);
    }
    cursor_ = last_end;
    return *this;
}

Timeline& Timeline::wait(double seconds) {
    cursor_ += seconds;
    return *this;
}

double Timeline::duration() const {
    double d = cursor_;  // 末尾的等待也要算进去
    for (const auto& a : animations_) {
        if (a) d = std::max(d, a->start_time() + a->duration());
    }
    return d;
}

void Timeline::apply(double t) {
    // ------------------------------------------------------------------
    // 每个对象只由"最后一个已经开始的动画"驱动。
    //
    // 同一条链上连续 Transform 时，前一个动画的结束状态已经被后一个动画
    // 的起点快照吸收了（Scene 在加入动画前会把对象推进到当前时刻并重新
    // 抓快照）。如果把没开始的动画也照样应用一遍，它们会拿自己的旧快照
    // 把正在进行的形变覆盖掉 —— 表现为公式每一步都跳回最初的样子。
    // ------------------------------------------------------------------
    std::unordered_map<const Mobject*, const Animation*> driver;
    for (const auto& a : animations_) {
        if (!a) continue;
        if (local_progress(*a, t) < 0.0) continue;  // 还没开始
        for (const auto& tgt : a->targets()) driver[tgt.get()] = a.get();
    }

    // 每个对象"第一个定义预状态的动画"。
    //
    // 一个对象往往先淡入、后淡出；两个动画都会预设起始状态，而淡出的
    // 预状态是"完全可见"，会把淡入的预状态（不可见）覆盖掉。所以只让
    // 排在最前面的那一个来预设。
    std::unordered_map<const Mobject*, const Animation*> first_prestate;
    for (const auto& a : animations_) {
        if (!a || !a->defines_prestate()) continue;
        for (const auto& tgt : a->targets()) {
            if (first_prestate.find(tgt.get()) == first_prestate.end()) {
                first_prestate[tgt.get()] = a.get();
            }
        }
    }

    for (const auto& a : animations_) {
        if (!a) continue;
        const double local = local_progress(*a, t);

        if (local < 0.0) {
            // 还没开始：如果这个对象还没有开始播放的动画，就预设它的起始
            // 状态（否则对象会在自己的动画开始前就出现在画面上）。
            if (a->defines_prestate()) {
                bool owns = true;
                for (const auto& tgt : a->targets()) {
                    if (driver.count(tgt.get()) != 0) { owns = false; break; }
                    if (first_prestate[tgt.get()] != a.get()) { owns = false; break; }
                }
                if (owns) a->interpolate(0.0);
            }
            continue;
        }

        // 只有该对象上的"最后一个已经开始的动画"才真正驱动它
        bool driven = true;
        for (const auto& tgt : a->targets()) {
            if (driver[tgt.get()] != a.get()) {
                driven = false;
                break;
            }
        }

        if (driven) {
            if (local >= 1.0) {
                a->interpolate(1.0);  // 已结束：保持结束状态
            } else {
                a->interpolate(a->eased(local));
            }
        }
        if (local >= 1.0) a->finalize();
    }
}

}  // namespace mathanim
