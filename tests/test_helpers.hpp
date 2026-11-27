#pragma once

#include <cstddef>
#include <cstdint>
#include <print>
#include <string>
#include <type_traits>

namespace test {

inline int g_failures = 0;

template <typename T>
auto format_val(const T& val) {
    if constexpr (std::is_same_v<T, std::byte>) {
        return static_cast<std::uint32_t>(static_cast<std::uint8_t>(val));
    } else if constexpr (requires {
                             val.value();
                             val.has_value();
                         }) {
        if (val.has_value()) {
            return format_val(*val);
        }
        return std::string{"nullopt"};
    } else if constexpr (requires { val.string(); }) {
        return val.string();
    } else if constexpr (std::is_pointer_v<T>) {
        return static_cast<const void*>(val);
    } else if constexpr (std::is_enum_v<T>) {
        return static_cast<std::int64_t>(static_cast<std::underlying_type_t<T>>(val));
    } else {
        return val;
    }
}

inline auto exit_code() noexcept -> int {
    return g_failures == 0 ? 0 : 1;
}

} // namespace test

#define REQUIRE(cond)                                                                              \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            std::println(                                                                          \
                stderr, "FAIL (FATAL): {}:{} - REQUIRE({}) failed", __FILE__, __LINE__, #cond);    \
            ++::test::g_failures;                                                                  \
            return;                                                                                \
        }                                                                                          \
    } while (0)

#define CHECK(cond)                                                                                \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            std::println(stderr, "FAIL: {}:{} - CHECK({}) failed", __FILE__, __LINE__, #cond);     \
            ++::test::g_failures;                                                                  \
        }                                                                                          \
    } while (0)

#define CHECK_EQ(actual, expected)                                                                 \
    do {                                                                                           \
        auto _a = (actual);                                                                        \
        auto _e = (expected);                                                                      \
        if (_a != _e) {                                                                            \
            std::println(stderr,                                                                   \
                         "FAIL: {}:{} - {} != {} (got {}, expected {})",                           \
                         __FILE__,                                                                 \
                         __LINE__,                                                                 \
                         #actual,                                                                  \
                         #expected,                                                                \
                         ::test::format_val(_a),                                                   \
                         ::test::format_val(_e));                                                  \
            ++::test::g_failures;                                                                  \
        }                                                                                          \
    } while (0)
