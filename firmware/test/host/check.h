/* =========================================================
 * Minimal test helpers for the host tests (no external library,
 * so the tests build anywhere a C++17 compiler and CMake exist).
 *   TEST(name) { CHECK(cond); CHECK_EQ(a, b); }
 * Each test runs once; a failed CHECK prints file:line and the
 * values, and the program exits with code 1 at the end.
 * ========================================================= */
#pragma once

#include <cstdio>
#include <functional>
#include <vector>

namespace check {

struct Test { const char* name; std::function<void()> fn; };

inline std::vector<Test>& registry() { static std::vector<Test> t; return t; }
inline int& failures() { static int f = 0; return f; }

struct Add { Add(const char* n, std::function<void()> f) { registry().push_back({ n, f }); } };

inline int run_all()
{
    int failed_tests = 0;
    for (auto& t : registry()) {
        int before = failures();
        t.fn();
        bool ok = failures() == before;
        if (!ok) failed_tests++;
        std::printf("[%s] %s\n", ok ? " OK " : "FAIL", t.name);
    }
    std::printf("\n%zu tests, %d failed\n", registry().size(), failed_tests);
    return failed_tests ? 1 : 0;
}

} // namespace check

#define CHECK_CAT2(a, b) a##b
#define CHECK_CAT(a, b) CHECK_CAT2(a, b)
#define TEST(name)                                                         \
    static void name();                                                    \
    static check::Add CHECK_CAT(add_, name)(#name, name);                  \
    static void name()

#define CHECK(cond)                                                        \
    do { if (!(cond)) {                                                    \
        std::printf("  %s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #cond); \
        check::failures()++; } } while (0)

#define CHECK_EQ(a, b)                                                     \
    do { long long va_ = (long long)(a), vb_ = (long long)(b);             \
        if (va_ != vb_) {                                                  \
        std::printf("  %s:%d: CHECK_EQ(%s, %s): %lld != %lld\n",           \
                    __FILE__, __LINE__, #a, #b, va_, vb_);                 \
        check::failures()++; } } while (0)
