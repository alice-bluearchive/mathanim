#pragma once

// 极简测试框架：不想给库引入 gtest 依赖（阶段 0 副任务的"零第三方依赖"原则）

#include <cmath>
#include <cstdio>

namespace mathanim_test {

inline int g_failures = 0;
inline int g_checks = 0;

inline void check(bool ok, const char* expr, const char* file, int line) {
    ++g_checks;
    if (!ok) {
        ++g_failures;
        std::printf("  [FAIL] %s   (%s:%d)\n", expr, file, line);
    }
}

inline void check_near(double a, double b, double eps, const char* expr, const char* file,
                       int line) {
    ++g_checks;
    if (!(std::fabs(a - b) <= eps)) {
        ++g_failures;
        std::printf("  [FAIL] %s : %.9g != %.9g (eps %.3g)   (%s:%d)\n", expr, a, b, eps, file,
                    line);
    }
}

inline int summary(const char* name) {
    std::printf("%s : %d checks, %d failure(s)\n", name, g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}

}  // namespace mathanim_test

#define CHECK(cond) ::mathanim_test::check((cond), #cond, __FILE__, __LINE__)
#define CHECK_NEAR(a, b, eps) \
    ::mathanim_test::check_near((a), (b), (eps), #a " ~= " #b, __FILE__, __LINE__)
