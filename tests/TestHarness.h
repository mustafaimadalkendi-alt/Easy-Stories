/*
 * Umfeld Test Framework
 *
 * A minimal, header-only test framework with mock support.
 * No external dependencies required.
 *
 * Usage:
 *   #include "TestHarness.h"
 *
 *   TEST(Math, Addition) {
 *       CHECK_EQ(1 + 1, 2);
 *   }
 *
 * Build and run:
 *   cmake -B build -DBUILD_TESTING=ON
 *   cmake --build build
 *   ctest --test-dir build --output-on-failure
 */

#pragma once

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string>
#include <vector>
#include <sstream>
#include <exception>
#include <type_traits>

// ============================================================================
// Test Framework Core
// ============================================================================

class TestRegistry {
public:
    struct TestCase {
        const char* suite;
        const char* name;
        std::function<void()> fn;
    };

    static TestRegistry& instance() {
        static TestRegistry registry;
        return registry;
    }

    void addTest(const char* suite, const char* name, std::function<void()> fn) {
        tests.push_back({suite, name, fn});
    }

    const std::vector<TestCase>& getTests() const { return tests; }

    void reset() { tests.clear(); }

private:
    TestRegistry() = default;
    std::vector<TestCase> tests;
};

#define TEST(Suite, Name)                                                      \
    static void _test_##Suite##_##Name();                                     \
    static bool _reg_##Suite##_##Name = []() {                                \
        TestRegistry::instance().addTest(#Suite, #Name, _test_##Suite##_##Name); \
        return true;                                                           \
    }();                                                                      \
    static void _test_##Suite##_##Name()

// ============================================================================
// Assertions
// ============================================================================

namespace detail {
    struct AssertContext {
        const char* file;
        int line;
        const char* expr;
        bool passed;
    };

    inline std::vector<AssertContext>& getAssertLog() {
        static std::vector<AssertContext> log;
        return log;
    }

    inline void logAssert(const char* file, int line, const char* expr, bool passed) {
        getAssertLog().push_back({file, line, expr, passed});
    }
}

extern int g_test_pass;
extern int g_test_fail;
extern int g_test_skip;

#define CHECK(expr)                                                            \
    do {                                                                       \
        bool _result = !!(expr);                                               \
        detail::logAssert(__FILE__, __LINE__, #expr, _result);                 \
        if (_result) {                                                         \
            g_test_pass++;                                                     \
        } else {                                                               \
            fprintf(stderr, "  FAIL  %s:%d  %s\n", __FILE__, __LINE__, #expr); \
            g_test_fail++;                                                     \
        }                                                                      \
    } while (0)

#define CHECK_TRUE(expr) CHECK(expr)
#define CHECK_FALSE(expr) CHECK(!(expr))

#define CHECK_EQ(a, b)                                                         \
    do {                                                                       \
        auto _a = (a);                                                        \
        auto _b = (b);                                                        \
        bool _result = (_a == _b);                                             \
        detail::logAssert(__FILE__, __LINE__, #a " == " #b, _result);          \
        if (_result) {                                                         \
            g_test_pass++;                                                     \
        } else {                                                               \
            fprintf(stderr, "  FAIL  %s:%d  %s == %s  (got %s, expected %s)\n", \
                    __FILE__, __LINE__, #a, #b,                                \
                    std::to_string(_a).c_str(), std::to_string(_b).c_str());   \
            g_test_fail++;                                                     \
        }                                                                      \
    } while (0)

#define CHECK_NE(a, b)                                                         \
    do {                                                                       \
        auto _a = (a);                                                        \
        auto _b = (b);                                                        \
        bool _result = (_a != _b);                                             \
        detail::logAssert(__FILE__, __LINE__, #a " != " #b, _result);          \
        if (_result) {                                                         \
            g_test_pass++;                                                     \
        } else {                                                               \
            fprintf(stderr, "  FAIL  %s:%d  %s != %s\n",                       \
                    __FILE__, __LINE__, #a, #b);                               \
            g_test_fail++;                                                     \
        }                                                                      \
    } while (0)

#define CHECK_NEAR(a, b, eps)                                                  \
    do {                                                                       \
        auto _a = static_cast<float>(a);                                      \
        auto _b = static_cast<float>(b);                                      \
        auto _eps = static_cast<float>(eps);                                   \
        bool _result = (std::fabs(_a - _b) < _eps);                           \
        detail::logAssert(__FILE__, __LINE__, #a " ~= " #b, _result);          \
        if (_result) {                                                         \
            g_test_pass++;                                                     \
        } else {                                                               \
            fprintf(stderr, "  FAIL  %s:%d  %s ~= %s  (got %.6f, expected %.6f, eps=%.6f)\n", \
                    __FILE__, __LINE__, #a, #b, _a, _b, _eps);                \
            g_test_fail++;                                                     \
        }                                                                      \
    } while (0)

#define CHECK_ARRAY_EQ(a, b, n)                                               \
    do {                                                                       \
        bool _match = true;                                                    \
        for (size_t _i = 0; _i < (n); _i++) {                                 \
            if ((a)[_i] != (b)[_i]) { _match = false; break; }                \
        }                                                                      \
        detail::logAssert(__FILE__, __LINE__, #a " == " #b "[" #n "]", _match); \
        if (_match) {                                                         \
            g_test_pass++;                                                     \
        } else {                                                               \
            fprintf(stderr, "  FAIL  %s:%d  %s != %s (array mismatch)\n",     \
                    __FILE__, __LINE__, #a, #b);                               \
            g_test_fail++;                                                     \
        }                                                                      \
    } while (0)

#define CHECK_THROW(expr, ExType)                                              \
    do {                                                                       \
        bool _threw = false;                                                   \
        try {                                                                  \
            (void)(expr);                                                      \
        } catch (const ExType&) {                                              \
            _threw = true;                                                     \
        } catch (...) {                                                        \
            fprintf(stderr, "  FAIL  %s:%d  %s threw wrong exception type\n", \
                    __FILE__, __LINE__, #expr);                                \
            g_test_fail++;                                                     \
            break;                                                             \
        }                                                                      \
        detail::logAssert(__FILE__, __LINE__, #expr " throws " #ExType, _threw); \
        if (_threw) {                                                          \
            g_test_pass++;                                                     \
        } else {                                                               \
            fprintf(stderr, "  FAIL  %s:%d  %s did not throw %s\n",          \
                    __FILE__, __LINE__, #expr, #ExType);                       \
            g_test_fail++;                                                     \
        }                                                                      \
    } while (0)

#define SKIP(reason)                                                           \
    do {                                                                       \
        printf("  skip  %s: %s\n", __FILE__, (reason));                        \
        g_test_skip++;                                                         \
    } while (0)

// ============================================================================
// Test Fixtures
// ============================================================================

class TestFixture {
public:
    virtual ~TestFixture() = default;
    virtual void setUp() {}
    virtual void tearDown() {}
};

#define FIXTURE_TEST(Fixture, Name)                                            \
    struct _Fixture_##Fixture##_##Name : public Fixture {                      \
        void run();                                                            \
    };                                                                         \
    static bool _reg_Fixture_##Fixture##_##Name = []() {                       \
        TestRegistry::instance().addTest(#Fixture, #Name, []() {               \
            _Fixture_##Fixture##_##Name test;                                  \
            test.setUp();                                                      \
            test.run();                                                        \
            test.tearDown();                                                  \
        });                                                                    \
        return true;                                                           \
    }();                                                                       \
    void _Fixture_##Fixture##_##Name::run()

// ============================================================================
// Mock Base
// ============================================================================

class Mock {
public:
    virtual ~Mock() = default;
    virtual void reset() {}
    virtual void verify() {}
};

// ============================================================================
// Test Runner
// ============================================================================

struct TestOptions {
    const char* filter_suite = nullptr;
    const char* filter_name = nullptr;
    bool verbose = false;
};

class TestRunner {
public:
    static TestRunner& instance() {
        static TestRunner runner;
        return runner;
    }

    void setOptions(const TestOptions& opts) { options_ = opts; }

    int runAll() {
        const auto& tests = TestRegistry::instance().getTests();
        int pass = 0, fail = 0, skip = 0;

        printf("\n");
        printf("Running %zu test suites...\n\n", tests.size());

        for (const auto& test : tests) {
            if (options_.filter_suite && strcmp(test.suite, options_.filter_suite) != 0) {
                continue;
            }
            if (options_.filter_name && strcmp(test.name, options_.filter_name) != 0) {
                continue;
            }

            printf("[%s] %s\n", test.suite, test.name);
            fflush(stdout);

            detail::getAssertLog().clear();
            g_test_pass = 0;
            g_test_fail = 0;
            g_test_skip = 0;

            try {
                test.fn();
            } catch (const std::exception& e) {
                fprintf(stderr, "  EXCEPTION: %s\n", e.what());
                g_test_fail++;
            } catch (...) {
                fprintf(stderr, "  EXCEPTION: unknown\n");
                g_test_fail++;
            }

            pass += g_test_pass;
            fail += g_test_fail;
            skip += g_test_skip;
        }

        printf("\n%d passed  %d failed  %d skipped\n", pass, fail, skip);
        return fail > 0 ? EXIT_FAILURE : EXIT_SUCCESS;
    }

    void listTests() {
        const auto& tests = TestRegistry::instance().getTests();
        for (const auto& test : tests) {
            printf("[%s] %s\n", test.suite, test.name);
        }
    }

private:
    TestOptions options_;
};

// ============================================================================
// Main entry point helper
// ============================================================================

#define TEST_MAIN()                                                            \
    int g_test_pass = 0, g_test_fail = 0, g_test_skip = 0;                    \
    int main(int argc, char* argv[]) {                                          \
        TestOptions opts;                                                      \
        for (int i = 1; i < argc; i++) {                                       \
            if (strcmp(argv[i], "--list") == 0) {                               \
                TestRunner::instance().listTests();                             \
                return 0;                                                      \
            }                                                                  \
            if (strcmp(argv[i], "--filter") == 0 && i + 2 < argc) {             \
                opts.filter_suite = argv[++i];                                  \
                opts.filter_name = argv[++i];                                  \
            }                                                                  \
            if (strcmp(argv[i], "--verbose") == 0) {                            \
                opts.verbose = true;                                           \
            }                                                                  \
        }                                                                      \
        return TestRunner::instance().runAll();                                 \
    }
