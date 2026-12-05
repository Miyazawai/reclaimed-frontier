#pragma once

#include <cmath>
#include <iostream>
#include <string>
#include <vector>

namespace RfTest {

struct TestCase {
    std::string name;
    void (*fn)();
};

inline std::vector<TestCase>& Registry() {
    static std::vector<TestCase> tests;
    return tests;
}

inline int& FailureCount() {
    static int failures = 0;
    return failures;
}

struct Registrar {
    Registrar(const char* name, void (*fn)()) {
        Registry().push_back({name, fn});
    }
};

inline void Fail(const char* expr, const char* file, int line, const std::string& msg = "") {
    ++FailureCount();
    std::cerr << "  [FAIL] " << file << ":" << line << " -> " << expr;
    if (!msg.empty()) std::cerr << " (" << msg << ")";
    std::cerr << "\n";
}

} // namespace RfTest

#define RF_TEST(name) \
    static void test_##name(); \
    static RfTest::Registrar reg_##name(#name, &test_##name); \
    static void test_##name()

#define RF_EXPECT_TRUE(cond) \
    do { if (!(cond)) { RfTest::Fail(#cond, __FILE__, __LINE__); return; } } while (false)

#define RF_EXPECT_FALSE(cond) \
    do { if (cond) { RfTest::Fail("!(" #cond ")", __FILE__, __LINE__); return; } } while (false)

#define RF_EXPECT_EQ(a, b) \
    do { if (!((a) == (b))) { RfTest::Fail(#a " == " #b, __FILE__, __LINE__); return; } } while (false)

#define RF_EXPECT_NEAR(a, b, eps) \
    do { if (std::fabs(static_cast<double>(a) - static_cast<double>(b)) > static_cast<double>(eps)) { RfTest::Fail(#a " ~= " #b, __FILE__, __LINE__); return; } } while (false)

#define RF_RUN_ALL_TESTS() \
    int main() { \
        int passed = 0; \
        int total = static_cast<int>(RfTest::Registry().size()); \
        for (const auto& t : RfTest::Registry()) { \
            int before = RfTest::FailureCount(); \
            t.fn(); \
            if (RfTest::FailureCount() == before) { \
                ++passed; \
                std::cout << "[PASS] " << t.name << "\n"; \
            } else { \
                std::cout << "[FAIL] " << t.name << "\n"; \
            } \
        } \
        std::cout << "Summary: " << passed << "/" << total << " passed.\n"; \
        return RfTest::FailureCount() == 0 ? 0 : 1; \
    }
