#pragma once

#include <iostream>
#include <string_view>
#include <source_location>
#include <cstdlib>

namespace logicpp::test {

inline int total_tests = 0;
inline int passed_tests = 0;
inline int failed_tests = 0;

inline void report_assertion_failure(std::string_view expr,
                                    std::string_view msg,
                                    std::source_location loc = std::source_location::current()) {
    std::cerr << "  [FAIL] " << loc.file_name() << ":" << loc.line()
              << " Assertion failed: (" << expr << ") " << msg << "\n";
    failed_tests++;
}

#define TEST_ASSERT(expr) \
    do { \
        if (!(expr)) { \
            ::logicpp::test::report_assertion_failure(#expr, ""); \
            return; \
        } \
    } while (false)

#define TEST_ASSERT_MSG(expr, msg) \
    do { \
        if (!(expr)) { \
            ::logicpp::test::report_assertion_failure(#expr, msg); \
            return; \
        } \
    } while (false)

#define TEST_ASSERT_EQ(a, b) \
    do { \
        if (!((a) == (b))) { \
            ::logicpp::test::report_assertion_failure(#a " == " #b, ""); \
            return; \
        } \
    } while (false)

#define RUN_TEST(fn) \
    do { \
        ::logicpp::test::total_tests++; \
        std::cout << "[RUN ] " << #fn << "...\n"; \
        int prev_failed = ::logicpp::test::failed_tests; \
        fn(); \
        if (::logicpp::test::failed_tests == prev_failed) { \
            ::logicpp::test::passed_tests++; \
            std::cout << "[PASS] " << #fn << "\n"; \
        } \
    } while (false)

inline int test_summary() {
    std::cout << "\n==========================================\n";
    std::cout << "Test Summary: " << passed_tests << "/" << total_tests << " tests passed";
    if (failed_tests > 0) {
        std::cout << " (" << failed_tests << " FAILED)\n";
        std::cout << "==========================================\n";
        return 1;
    }
    std::cout << " (100% PASS)\n";
    std::cout << "==========================================\n";
    return 0;
}

} // namespace logicpp::test
