/*
 * DISCLAIMER
 * This test file's writing was LLM-driven but human reviewed (by myself, of course).
 */
#include <cstddef>
#include <cstdint>
#include <libdeflate.h>
#include <memory>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/gunzip.hpp"
#include "core/limits.hpp"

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

struct CompressorDeleter {
    void operator()(libdeflate_compressor* c) const noexcept { libdeflate_free_compressor(c); }
};
using CompressorPtr = std::unique_ptr<libdeflate_compressor, CompressorDeleter>;

// Helper to produce valid gzip payloads using libdeflate
auto gzip_compress(std::span<const std::byte> uncompressed, int level = 6)
    -> std::vector<std::byte> {
    CompressorPtr comp(libdeflate_alloc_compressor(level));
    if (!comp) {
        return {};
    }

    const auto max_out = libdeflate_gzip_compress_bound(comp.get(), uncompressed.size());
    std::vector<std::byte> output(max_out);

    const auto actual_out = libdeflate_gzip_compress(
        comp.get(), uncompressed.data(), uncompressed.size(), output.data(), output.size());

    if (actual_out == 0) {
        return {};
    }
    output.resize(actual_out);
    return output;
}

void test_empty_input() {
    std::vector<std::byte> empty;
    auto res = gunzip::decompress(empty);
    REQUIRE(!res.has_value());
    CHECK(res.error() == gunzip::Error::EmptyFile);
}

void test_invalid_header_magic() {
    // 1-byte input (not even 2 bytes)
    {
        std::vector<std::byte> one_byte = {std::byte{0x1F}};
        auto res = gunzip::decompress(one_byte);
        REQUIRE(!res.has_value());
        CHECK(res.error() == gunzip::Error::InvalidHeader);
    }
    // 2 bytes, wrong magic
    {
        std::vector<std::byte> bad_magic = {std::byte{0x00}, std::byte{0x8B}};
        auto res = gunzip::decompress(bad_magic);
        REQUIRE(!res.has_value());
        CHECK(res.error() == gunzip::Error::InvalidHeader);
    }
    // Random 10-byte non-gzip buffer
    {
        std::vector<std::byte> text(10, std::byte{'A'});
        auto res = gunzip::decompress(text);
        REQUIRE(!res.has_value());
        CHECK(res.error() == gunzip::Error::InvalidHeader);
    }
}

void test_truncated_header_or_footer() {
    // Starts with 0x1F 0x8B, but total size is < 18 bytes
    std::vector<std::byte> truncated = {std::byte{0x1F}, std::byte{0x8B}, std::byte{0x08}};
    truncated.resize(10, std::byte{0});

    auto res = gunzip::decompress(truncated);
    REQUIRE(!res.has_value());
    CHECK(res.error() == gunzip::Error::InvalidFooter);
}

void test_valid_round_trip() {
    const std::string text = "Tachidoku gunzip decompression test string with repeated words. "
                             "Repeated words compress very well with deflate algorithm! "
                             "Lorem ipsum dolor sit amet, consectetur adipiscing elit.";

    std::vector<std::byte> input(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        input[i] = static_cast<std::byte>(text[i]);
    }

    auto compressed = gzip_compress(input);
    REQUIRE(!compressed.empty());

    auto decompressed = gunzip::decompress(compressed);
    REQUIRE(decompressed.has_value());
    CHECK_EQ(decompressed->size(), input.size());

    for (std::size_t i = 0; i < input.size(); ++i) {
        if ((*decompressed)[i] != input[i]) {
            std::println(stderr, "FAIL: byte mismatch at {}", i);
            ++g_failures;
            break;
        }
    }
}

void test_corrupted_payload() {
    const std::string text = "Some payload to be corrupted after compression.";
    std::vector<std::byte> input(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        input[i] = static_cast<std::byte>(text[i]);
    }

    auto compressed = gzip_compress(input);
    REQUIRE(!compressed.empty());

    // Corrupt compressed bytes in the deflate payload stream (middle bytes)
    if (compressed.size() > 14) {
        compressed[11] ^= std::byte{0xFF};
        compressed[12] ^= std::byte{0xAA};
    }

    auto res = gunzip::decompress(compressed);
    REQUIRE(!res.has_value());
    CHECK(res.error() == gunzip::Error::CorruptedData);
}

void test_absurd_isize_expansion_guard() {
    // Create a tiny valid gzip of 5 bytes
    const std::string text = "hello";
    std::vector<std::byte> input(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        input[i] = static_cast<std::byte>(text[i]);
    }

    auto compressed = gzip_compress(input);
    REQUIRE(!compressed.empty());

    // Overwrite the last 4 bytes (ISIZE) with a spoofed huge size (e.g. 500 MB)
    // 500 MB = 0x1DCD6500
    const auto sz = compressed.size();
    compressed[sz - 4] = static_cast<std::byte>(0x00);
    compressed[sz - 3] = static_cast<std::byte>(0x65);
    compressed[sz - 2] = static_cast<std::byte>(0xCD);
    compressed[sz - 1] = static_cast<std::byte>(0x1D);

    auto res = gunzip::decompress(compressed);
    REQUIRE(!res.has_value());
    // Should be rejected by the expansion ratio guard without attempting a massive allocation
    CHECK(res.error() == gunzip::Error::CorruptedData);
}

void test_isize_larger_than_max_uncompressed() {
    // Create a tiny gzip
    const std::string text = "xyz";
    std::vector<std::byte> input(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        input[i] = static_cast<std::byte>(text[i]);
    }

    auto compressed = gzip_compress(input);
    REQUIRE(!compressed.empty());

    // Make ISIZE > max_uncompressed_size (2 GiB + 1 = 0x80000001)
    const auto sz = compressed.size();
    compressed[sz - 4] = static_cast<std::byte>(0x01);
    compressed[sz - 3] = static_cast<std::byte>(0x00);
    compressed[sz - 2] = static_cast<std::byte>(0x00);
    compressed[sz - 1] = static_cast<std::byte>(0x80);

    auto res = gunzip::decompress(compressed);
    REQUIRE(!res.has_value());
    CHECK(res.error() == gunzip::Error::OutputTooLarge);
}

} // namespace

int main() {
    test_empty_input();
    test_invalid_header_magic();
    test_truncated_header_or_footer();
    test_valid_round_trip();
    test_corrupted_payload();
    test_absurd_isize_expansion_guard();
    test_isize_larger_than_max_uncompressed();

    if (g_failures == 0) {
        std::println("All gunzip tests passed!");
    } else {
        std::println(stderr, "{} gunzip tests failed!", g_failures);
    }
    return g_failures;
}
