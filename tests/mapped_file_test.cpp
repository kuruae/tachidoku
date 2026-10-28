/*
 * DISCLAIMER
 * This test file's writing was LLM-driven but human reviewed (by myself, of course).
 */
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/mapped_file.hpp"

namespace {

int g_failures = 0;

#define CHECK(cond)                                                                                \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            std::println(stderr, "FAIL: {} at {}:{}", #cond, __FILE__, __LINE__);                  \
            ++g_failures;                                                                          \
        }                                                                                          \
    } while (false)

#define REQUIRE(cond)                                                                              \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            std::println(stderr, "FAIL (FATAL): {} at {}:{}", #cond, __FILE__, __LINE__);          \
            ++g_failures;                                                                          \
            return;                                                                                \
        }                                                                                          \
    } while (false)

#define CHECK_EQ(actual, expected)                                                                 \
    do {                                                                                           \
        auto act_val = (actual);                                                                   \
        auto exp_val = (expected);                                                                 \
        if (act_val != exp_val) {                                                                  \
            std::println(stderr,                                                                   \
                         "FAIL: expected {} == {}, got {} at {}:{}",                               \
                         #actual,                                                                  \
                         #expected,                                                                \
                         act_val,                                                                  \
                         __FILE__,                                                                 \
                         __LINE__);                                                                \
            ++g_failures;                                                                          \
        }                                                                                          \
    } while (false)

struct TempFile {
    std::filesystem::path path;

    explicit TempFile(const std::string& name, const std::string& content = "") {
        path = std::filesystem::temp_directory_path() / name;
        std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
        if (!content.empty()) {
            ofs.write(content.data(), static_cast<std::streamsize>(content.size()));
        }
    }

    ~TempFile() {
        std::error_code ec;
        std::filesystem::remove(path, ec);
    }

    TempFile(const TempFile&) = delete;
    auto operator=(const TempFile&) -> TempFile& = delete;
    TempFile(TempFile&&) = delete;
    auto operator=(TempFile&&) -> TempFile& = delete;
};

void test_open_nonexistent() {
    auto res = MappedFile::open("/tmp/this_file_definitely_does_not_exist_tachidoku_test.bin");
    REQUIRE(!res.has_value());
    CHECK(res.error() == MmapError::OpenFailed);
}

void test_open_empty_file() {
    TempFile empty_file("tachidoku_test_empty.bin", "");
    auto res = MappedFile::open(empty_file.path);
    REQUIRE(!res.has_value());
    CHECK(res.error() == MmapError::EmptyFile);
}

void test_open_valid_file_and_read() {
    const std::string data = "Hello, Tachidoku Mmap Test!\nLine 2 with binary: \x00\x01\xFF";
    TempFile file("tachidoku_test_valid.bin", data);

    auto res = MappedFile::open(file.path);
    REQUIRE(res.has_value());

    auto& mapped = *res;
    CHECK_EQ(mapped.size(), data.size());
    CHECK(!mapped.bytes().empty());
    CHECK_EQ(mapped.bytes().size(), data.size());

    // Verify byte contents
    auto span = mapped.bytes();
    for (std::size_t i = 0; i < data.size(); ++i) {
        if (span[i] != static_cast<std::byte>(data[i])) {
            std::println(stderr, "FAIL: byte mismatch at index {}", i);
            ++g_failures;
            break;
        }
    }

    // Verify implicit conversion to span
    std::span<const std::byte> implicit_span = mapped;
    CHECK_EQ(implicit_span.size(), data.size());
}

void test_move_semantics() {
    const std::string data = "Move semantics test payload 1234567890";
    TempFile file("tachidoku_test_move.bin", data);

    auto res = MappedFile::open(file.path);
    REQUIRE(res.has_value());

    MappedFile original = std::move(*res);
    CHECK_EQ(original.size(), data.size());
    CHECK(original.bytes().data() != nullptr);

    // Move construct
    MappedFile moved_constructed(std::move(original));
    CHECK_EQ(moved_constructed.size(), data.size());
    CHECK(moved_constructed.bytes().data() != nullptr);
    CHECK_EQ(original.size(), std::size_t{0});
    CHECK(original.bytes().data() == nullptr);

    // Move assign
    MappedFile moved_assigned;
    moved_assigned = std::move(moved_constructed);
    CHECK_EQ(moved_assigned.size(), data.size());
    CHECK(moved_assigned.bytes().data() != nullptr);
    CHECK_EQ(moved_constructed.size(), std::size_t{0});
    CHECK(moved_constructed.bytes().data() == nullptr);

// Self-move assign should be safe
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wself-move"
    moved_assigned = std::move(moved_assigned);
#pragma GCC diagnostic pop
    CHECK_EQ(moved_assigned.size(), data.size());
    CHECK(moved_assigned.bytes().data() != nullptr);
}

} // namespace

int main() {
    test_open_nonexistent();
    test_open_empty_file();
    test_open_valid_file_and_read();
    test_move_semantics();

    if (g_failures == 0) {
        std::println("All mapped_file tests passed!");
    } else {
        std::println(stderr, "{} mapped_file tests failed!", g_failures);
    }
    return g_failures;
}
