#include "mathanim/value.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace mathanim {

// ---------------------------------------------------------------------------
// ValueTracker
// ---------------------------------------------------------------------------
ValueTracker::ValueTracker(double value) : value_(value) {}

ValueTracker& ValueTracker::set_value(double v) {
    value_ = v;
    return *this;
}

ValueTracker& ValueTracker::increment_value(double delta) {
    value_ += delta;
    return *this;
}

void ValueTracker::interpolate(const Mobject& other, float alpha) {
    Mobject::interpolate(other, alpha);
    if (const auto* t = dynamic_cast<const ValueTracker*>(&other)) {
        value_ = lerp(value_, t->value_, alpha);
    }
}

void ValueTracker::blend(const Mobject& a, const Mobject& b, float alpha) {
    Mobject::blend(a, b, alpha);
    const auto* ta = dynamic_cast<const ValueTracker*>(&a);
    const auto* tb = dynamic_cast<const ValueTracker*>(&b);
    if (ta && tb) value_ = lerp(ta->value_, tb->value_, alpha);
}

void ValueTracker::copy_state_from(const Mobject& other) {
    Mobject::copy_state_from(other);
    if (const auto* t = dynamic_cast<const ValueTracker*>(&other)) value_ = t->value_;
}

std::unique_ptr<Mobject> ValueTracker::clone() const {
    auto c = std::make_unique<ValueTracker>(value_);
    c->copy_state_from(*this);
    return c;
}

// ---------------------------------------------------------------------------
// DecimalNumber / Integer
// ---------------------------------------------------------------------------
namespace {

std::string format_fixed(double value, int decimals) {
    const int d = std::clamp(decimals, 0, 12);
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.*f", d, value);
    std::string s(buf);
    // 避免 "-0.00" 这种负零显示
    if (!s.empty() && s[0] == '-') {
        bool all_zero = true;
        for (char c : s) {
            if (c >= '1' && c <= '9') {
                all_zero = false;
                break;
            }
        }
        if (all_zero) s.erase(0, 1);
    }
    return s;
}

}  // namespace

DecimalNumber::DecimalNumber(double value, int num_decimal_places, float font_size,
                             std::shared_ptr<FontSet> fonts)
    : Text(format_fixed(value, num_decimal_places), font_size, std::move(fonts)),
      value_(value), decimals_(std::clamp(num_decimal_places, 0, 12)) {}

void DecimalNumber::refresh() {
    const std::string s = format_fixed(value_, decimals_);
    if (s != content()) set_content(s);
}

DecimalNumber& DecimalNumber::set_value(double v) {
    value_ = v;
    refresh();
    return *this;
}

DecimalNumber& DecimalNumber::set_num_decimal_places(int n) {
    decimals_ = std::clamp(n, 0, 12);
    refresh();
    return *this;
}

DecimalNumber& DecimalNumber::watch(const std::shared_ptr<ValueTracker>& tracker) {
    if (!tracker) return *this;
    const std::weak_ptr<ValueTracker> weak = tracker;
    add_updater([weak](Mobject& self, double) {
        const std::shared_ptr<ValueTracker> t = weak.lock();
        auto* num = dynamic_cast<DecimalNumber*>(&self);
        if (t && num) num->set_value(t->get_value());
    });
    return *this;
}

void DecimalNumber::copy_state_from(const Mobject& other) {
    Text::copy_state_from(other);
    if (const auto* d = dynamic_cast<const DecimalNumber*>(&other)) {
        value_ = d->value_;
        decimals_ = d->decimals_;
    }
}

std::unique_ptr<Mobject> DecimalNumber::clone() const {
    auto c = std::make_unique<DecimalNumber>(*this);
    return c;
}

Integer::Integer(int value, float font_size, std::shared_ptr<FontSet> fonts)
    : DecimalNumber(static_cast<double>(value), 0, font_size, std::move(fonts)) {}

std::unique_ptr<Mobject> Integer::clone() const {
    auto c = std::make_unique<Integer>(static_cast<int>(get_value()), font_size(), fonts());
    c->copy_state_from(*this);
    return c;
}

// ---------------------------------------------------------------------------
// ChangeNumericValue
// ---------------------------------------------------------------------------
ChangeNumericValue::ChangeNumericValue(std::shared_ptr<ValueTracker> tracker, double target_value,
                                       double duration)
    : Animation(tracker, duration), tracker_(std::move(tracker)), target_(target_value) {
    recapture_start();
}

ChangeNumericValue::ChangeNumericValue(std::shared_ptr<ValueTracker> tracker, double start_value,
                                       double target_value, double duration)
    : Animation(tracker, duration), tracker_(std::move(tracker)), start_(start_value),
      target_(target_value), fixed_start_(true), from_(start_value) {}

std::shared_ptr<Animation> ChangeNumericValue::clone() const {
    return std::make_shared<ChangeNumericValue>(*this);
}

void ChangeNumericValue::recapture_start() {
    if (!tracker_) return;
    if (!fixed_start_) from_ = tracker_->get_value();
}

void ChangeNumericValue::interpolate(double alpha) {
    if (!tracker_) return;
    const double a = std::clamp(alpha, 0.0, 1.0);
    tracker_->set_value(from_ + (target_ - from_) * a);
}

// ---------------------------------------------------------------------------
// CountInFrom：从 start 数到目标当前值（ValueTracker / DecimalNumber）
// ---------------------------------------------------------------------------
CountInFrom::CountInFrom(std::shared_ptr<ValueTracker> tracker, double start_value,
                         double duration)
    : Animation(tracker, duration), tracker_(std::move(tracker)), start_(start_value) {
    recapture_start();
}

CountInFrom::CountInFrom(std::shared_ptr<DecimalNumber> number, double start_value,
                         double duration)
    : Animation(number, duration), number_(std::move(number)), start_(start_value) {
    recapture_start();
}

std::shared_ptr<Animation> CountInFrom::clone() const {
    return std::make_shared<CountInFrom>(*this);
}

void CountInFrom::recapture_start() {
    if (tracker_) {
        end_ = tracker_->get_value();
    } else if (number_) {
        end_ = number_->get_value();
    }
}

void CountInFrom::interpolate(double alpha) {
    const double a = std::clamp(alpha, 0.0, 1.0);
    const double v = start_ + (end_ - start_) * a;
    if (tracker_) {
        tracker_->set_value(v);
    } else if (number_) {
        number_->set_value(v);
    }
}

}  // namespace mathanim
