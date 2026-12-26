#pragma once

#include <memory>
#include <string>

#include "mathanim/animation.hpp"
#include "mathanim/export.hpp"
#include "mathanim/mobject.hpp"
#include "mathanim/text.hpp"

namespace mathanim {

// ---------------------------------------------------------------------------
// 数值对象（阶段 5 扩展）
//
//   ValueTracker       —— 只携带一个 double 的不可见对象，可被动画插值
//   DecimalNumber      —— 把 ValueTracker 的值格式化成文字实时显示（依赖 updater）
//   Integer            —— 小数位为 0 的 DecimalNumber
//   ChangeNumericValue —— 把 ValueTracker 从当前值平滑改到目标值的动画
//
// 典型用法（Manim 的 ValueTracker + DecimalNumber + always_redraw 套路）：
//
//   auto t = std::make_shared<ValueTracker>(0.0);
//   auto num = std::make_shared<DecimalNumber>(0.0, 2);
//   num->watch(t);                        // 每帧自动跟随 tracker
//   scene.add(t, num);
//   scene.play(ChangeNumericValue(t, 3.14), 2.0);
//
// 由于更新器拿的是**场景绝对时间**、每帧从快照重算，渲染保持确定性。
// ---------------------------------------------------------------------------
class MATHANIM_API ValueTracker : public Mobject {
public:
    explicit ValueTracker(double value = 0.0);

    double get_value() const { return value_; }
    ValueTracker& set_value(double v);
    ValueTracker& increment_value(double delta);

    void interpolate(const Mobject& other, float alpha) override;
    void blend(const Mobject& a, const Mobject& b, float alpha) override;
    void copy_state_from(const Mobject& other) override;
    std::unique_ptr<Mobject> clone() const override;

private:
    double value_{0.0};
};

/// 把数值格式化为文字显示的对象。内容变化时重建字形轮廓。
/// 小数位固定（四舍五入），不会因 locale 不同产生逗号小数点。
class MATHANIM_API DecimalNumber : public Text {
public:
    explicit DecimalNumber(double value = 0.0, int num_decimal_places = 2, float font_size = 1.0f,
                           std::shared_ptr<FontSet> fonts = nullptr);

    double get_value() const { return value_; }
    int num_decimal_places() const { return decimals_; }

    DecimalNumber& set_value(double v);
    DecimalNumber& set_num_decimal_places(int n);

    /// 绑定 ValueTracker：添加一个每帧把 tracker 值同步到本对象的 updater
    DecimalNumber& watch(const std::shared_ptr<ValueTracker>& tracker);

    void copy_state_from(const Mobject& other) override;
    std::unique_ptr<Mobject> clone() const override;

private:
    void refresh();

    double value_{0.0};
    int decimals_{2};
};

/// 整数显示（小数位为 0）
class MATHANIM_API Integer : public DecimalNumber {
public:
    explicit Integer(int value = 0, float font_size = 1.0f,
                     std::shared_ptr<FontSet> fonts = nullptr);

    int get_int_value() const { return static_cast<int>(get_value() >= 0.0 ? get_value() + 0.5
                                                                          : get_value() - 0.5); }
    Integer& set_int_value(int v) {
        set_value(static_cast<double>(v));
        return *this;
    }
    std::unique_ptr<Mobject> clone() const override;
};

/// 数值动画：ValueTracker 的值从当前值（或显式起点）平滑过渡到 target
class MATHANIM_API ChangeNumericValue : public Animation {
public:
    ChangeNumericValue(std::shared_ptr<ValueTracker> tracker, double target_value,
                       double duration = 1.0);
    ChangeNumericValue(std::shared_ptr<ValueTracker> tracker, double start_value,
                       double target_value, double duration);

    std::shared_ptr<Animation> clone() const override;
    void recapture_start() override;
    void interpolate(double alpha) override;

    double target_value() const { return target_; }
    double start_value() const { return from_; }

private:
    std::shared_ptr<ValueTracker> tracker_;
    double start_{0.0};
    double target_{0.0};
    double from_{0.0};
    bool fixed_start_{false};
};

/// Manim 对照：`ChangeDecimalToValue`
using ChangeDecimalToValue = ChangeNumericValue;

/// ManimGL 对照：CountInFrom —— 数值从 start_value "数"到目标当前值。
///
/// 和 ChangeNumericValue 的区别是方向：ChangeNumericValue 是"从当前值到目标"，
/// CountInFrom 是"从指定起点数到当前值"（先把目标重置到 start_value 再动画）。
/// 目标可以是 ValueTracker（数值）或 DecimalNumber / Integer（显示文字同步刷新）。
///
///   auto tracker = std::make_shared<ValueTracker>(12.0);
///   scene.play(CountInFrom(tracker, 0.0, 1.0));    // 0 → 12
///   auto n = std::make_shared<Integer>(10);
///   scene.play(CountInFrom(n, 3.0, 0.8));          // 3 → 10，文字逐帧刷新
class MATHANIM_API CountInFrom : public Animation {
public:
    CountInFrom(std::shared_ptr<ValueTracker> tracker, double start_value = 0.0,
                double duration = 1.0);
    CountInFrom(std::shared_ptr<DecimalNumber> number, double start_value = 0.0,
                double duration = 1.0);

    std::shared_ptr<Animation> clone() const override;
    void recapture_start() override;
    void interpolate(double alpha) override;
    bool defines_prestate() const override { return true; }

    double start_value() const { return start_; }
    double target_value() const { return end_; }

private:
    std::shared_ptr<ValueTracker> tracker_;
    std::shared_ptr<DecimalNumber> number_;
    double start_{0.0};
    double end_{0.0};
};

}  // namespace mathanim
