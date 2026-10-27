/*
 * DISCLAIMER
 * This test file's writing was LLM-driven but human reviewed (by myself, of course).
 */

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <print>
#include <string_view>
#include <vector>

#include "pb/wire.hpp"

using namespace std::literals::string_view_literals;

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
            std::println(stderr, "FAIL: {} at {}:{}", #cond, __FILE__, __LINE__);                  \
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

auto make_bytes(std::initializer_list<std::uint8_t> bytes) -> std::vector<std::byte> {
    std::vector<std::byte> result;
    result.reserve(bytes.size());
    for (auto b : bytes) {
        result.push_back(static_cast<std::byte>(b));
    }
    return result;
}

void test_varint_edge_cases() {
    struct VarintCase {
        std::vector<std::byte> bytes;
        std::uint64_t expected;
    };

    std::vector<VarintCase> cases = {
        {make_bytes({0x00}), 0ull},
        {make_bytes({0x01}), 1ull},
        {make_bytes({0x7F}), 127ull},
        {make_bytes({0x80, 0x01}), 128ull},
        {make_bytes({0xAC, 0x02}), 300ull},
    };

    for (const auto& tc : cases) {
        pb::ByteReader reader{tc.bytes};
        auto result = reader.read_varint();
        REQUIRE(result.has_value());
        CHECK_EQ(*result, tc.expected);
        CHECK(reader.empty());
    }

    // UINT64_MAX: 10 bytes FF FF FF FF FF FF FF FF FF 01 -> all bits set
    {
        auto buf = make_bytes({0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x01});
        pb::ByteReader reader{buf};
        auto val = reader.read_varint();
        REQUIRE(val.has_value());
        CHECK_EQ(*val, UINT64_MAX);
        CHECK(reader.empty());
    }

    // bit63 set: 10-byte encoding of 0x8000000000000000 (bytes 80 80 80 80 80 80 80 80 80 01)
    {
        auto buf = make_bytes({0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x01});
        pb::ByteReader reader{buf};
        auto val = reader.read_varint();
        REQUIRE(val.has_value());
        CHECK_EQ(*val, 0x8000000000000000ull);
        CHECK(reader.empty());
    }

    // truncated: single byte 0x80 then end of buffer -> Error::UnexpectedEof
    {
        auto buf = make_bytes({0x80});
        pb::ByteReader reader{buf};
        auto val = reader.read_varint();
        REQUIRE(!val.has_value());
        CHECK(val.error() == pb::Error::UnexpectedEof);
    }

    // 10 continuation bytes (all 0x80) -> Error::MalformedVarint
    {
        auto buf = make_bytes({0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80});
        pb::ByteReader reader{buf};
        auto val = reader.read_varint();
        REQUIRE(!val.has_value());
        CHECK(val.error() == pb::Error::MalformedVarint);
    }

    // 10th byte payload > 1: bytes FF FF FF FF FF FF FF FF FF 02 -> Error::MalformedVarint
    {
        auto buf = make_bytes({0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x02});
        pb::ByteReader reader{buf};
        auto val = reader.read_varint();
        REQUIRE(!val.has_value());
        CHECK(val.error() == pb::Error::MalformedVarint);
    }

    // after a successful read, reader advanced exactly the encoded byte count
    {
        auto buf = make_bytes({0xAC, 0x02, 0x55});
        pb::ByteReader reader{buf};
        auto val = reader.read_varint();
        REQUIRE(val.has_value());
        CHECK_EQ(*val, 300ull);
        CHECK_EQ(reader.remaining().size(), 1zu);
        auto next_byte = reader.read_byte();
        REQUIRE(next_byte.has_value());
        CHECK_EQ(std::to_integer<std::uint8_t>(*next_byte), 0x55);
        CHECK(reader.empty());
    }
}

void test_skip_field() {
    {
        auto buf = make_bytes({42});
        pb::ByteReader reader{buf};
        auto res = pb::skip_field(reader, pb::WireType::Varint);
        CHECK(res.has_value());
        CHECK(reader.empty());
    }

    {
        auto buf = make_bytes({0x11, 0x22, 0x33, 0x44});
        pb::ByteReader reader{buf};
        auto res = pb::skip_field(reader, pb::WireType::Fixed32);
        CHECK(res.has_value());
        CHECK(reader.empty());
    }

    {
        auto buf = make_bytes({0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08});
        pb::ByteReader reader{buf};
        auto res = pb::skip_field(reader, pb::WireType::Fixed64);
        CHECK(res.has_value());
        CHECK(reader.empty());
    }

    {
        auto buf = make_bytes({0x05, 'h', 'e', 'l', 'l', 'o'});
        pb::ByteReader reader{buf};
        auto res = pb::skip_field(reader, pb::WireType::LengthDelimited);
        CHECK(res.has_value());
        CHECK(reader.empty());
    }

    // Forward-compat sequence:
    // tag(field 1, varint) value 10: (1 << 3) | 0 = 0x08, value 10 = 0x0A
    // tag(field 99, LengthDelimited) + "hello": (99 << 3) | 2 = 794 = 0x031A -> varint: 0x9A, 0x06;
    // len 5, "hello" tag(field 2, varint) value 20: (2 << 3) | 0 = 0x10, value 20 = 0x14
    {
        auto buf = make_bytes({
            0x08,
            0x0A, // field 1, varint = 10
            0x9A,
            0x06,
            0x05,
            'h',
            'e',
            'l',
            'l',
            'o', // field 99, LD = "hello"
            0x10,
            0x14 // field 2, varint = 20
        });
        pb::ByteReader reader{buf};

        // Read tag 1, consume varint
        auto tag1 = pb::read_tag(reader);
        REQUIRE(tag1.has_value());
        CHECK_EQ(tag1->field_number, 1u);
        CHECK(tag1->wire_type == pb::WireType::Varint);
        auto val1 = reader.read_varint();
        REQUIRE(val1.has_value());
        CHECK_EQ(*val1, 10ull);

        // Read tag 99 (unknown), skip_field(LD)
        auto tag99 = pb::read_tag(reader);
        REQUIRE(tag99.has_value());
        CHECK_EQ(tag99->field_number, 99u);
        CHECK(tag99->wire_type == pb::WireType::LengthDelimited);
        auto skip_res = pb::skip_field(reader, tag99->wire_type);
        CHECK(skip_res.has_value());

        // Read tag 2 -> must be field_number==2 and varint value 20
        auto tag2 = pb::read_tag(reader);
        REQUIRE(tag2.has_value());
        CHECK_EQ(tag2->field_number, 2u);
        CHECK(tag2->wire_type == pb::WireType::Varint);
        auto val2 = reader.read_varint();
        REQUIRE(val2.has_value());
        CHECK_EQ(*val2, 20ull);
        CHECK(reader.empty());
    }

    // Truncated LD: length varint 100 but only 3 bytes left -> skip_field returns
    // Error::UnexpectedEof
    {
        auto buf = make_bytes({100, 0x01, 0x02, 0x03});
        pb::ByteReader reader{buf};
        auto res = pb::skip_field(reader, pb::WireType::LengthDelimited);
        REQUIRE(!res.has_value());
        CHECK(res.error() == pb::Error::UnexpectedEof);
    }

    // Empty reader skip varint -> UnexpectedEof
    {
        auto buf = make_bytes({});
        pb::ByteReader reader{buf};
        auto res = pb::skip_field(reader, pb::WireType::Varint);
        REQUIRE(!res.has_value());
        CHECK(res.error() == pb::Error::UnexpectedEof);
    }

    // skip_field(Fixed32) on a 3-byte buffer -> UnexpectedEof
    {
        auto buf = make_bytes({0x01, 0x02, 0x03});
        pb::ByteReader reader{buf};
        auto res = pb::skip_field(reader, pb::WireType::Fixed32);
        REQUIRE(!res.has_value());
        CHECK(res.error() == pb::Error::UnexpectedEof);
    }

    // skip_field(Fixed64) on a 7-byte buffer -> UnexpectedEof
    {
        auto buf = make_bytes({0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07});
        pb::ByteReader reader{buf};
        auto res = pb::skip_field(reader, pb::WireType::Fixed64);
        REQUIRE(!res.has_value());
        CHECK(res.error() == pb::Error::UnexpectedEof);
    }

    // Zero-length LengthDelimited: length 0 -> success, reader empty
    {
        auto buf = make_bytes({0x00});
        pb::ByteReader reader{buf};
        auto res = pb::skip_field(reader, pb::WireType::LengthDelimited);
        CHECK(res.has_value());
        CHECK(reader.empty());
    }
}

void test_fixed32_float_decoding() {
    {
        auto buf = make_bytes({0x00, 0x00, 0x80, 0x3F});
        {
            pb::ByteReader r1{buf};
            auto val = r1.read_fixed<std::uint32_t>();
            REQUIRE(val.has_value());
            CHECK_EQ(*val, 0x3F800000u);
            CHECK(r1.empty());
        }
        {
            pb::ByteReader r2{buf};
            auto val = r2.read_float();
            REQUIRE(val.has_value());
            CHECK_EQ(*val, 1.0f);
            CHECK(r2.empty());
        }
    }

    {
        auto buf = make_bytes({0x00, 0x00, 0x20, 0xC0});
        pb::ByteReader reader{buf};
        auto val = reader.read_float();
        REQUIRE(val.has_value());
        CHECK_EQ(*val, -2.5f);
        CHECK(reader.empty());
    }

    {
        auto buf = make_bytes({0x00, 0x00, 0x00, 0x00});
        pb::ByteReader reader{buf};
        auto val = reader.read_float();
        REQUIRE(val.has_value());
        CHECK_EQ(*val, 0.0f);
        CHECK(reader.empty());
    }

    {
        auto buf = make_bytes({0x00, 0x00, 0x80, 0x7F});
        pb::ByteReader reader{buf};
        auto val = reader.read_float();
        REQUIRE(val.has_value());
        CHECK(std::isinf(*val));
        CHECK(*val > 0.0f);
        CHECK(reader.empty());
    }

    {
        auto buf = make_bytes({0x00, 0x00, 0xC0, 0x7F});
        pb::ByteReader reader{buf};
        auto val = reader.read_float();
        REQUIRE(val.has_value());
        CHECK(std::isnan(*val));
        CHECK(reader.empty());
    }

    // truncated (3 bytes) -> UnexpectedEof
    {
        auto buf = make_bytes({0x00, 0x00, 0x80});
        pb::ByteReader reader{buf};
        auto val = reader.read_float();
        REQUIRE(!val.has_value());
        CHECK(val.error() == pb::Error::UnexpectedEof);
    }

    // Fixed-width truncation additions: 0, 1, 2, 3 bytes available
    {
        std::vector<std::vector<std::byte>> trunc_buffers = {
            make_bytes({}),
            make_bytes({0x11}),
            make_bytes({0x11, 0x22}),
            make_bytes({0x11, 0x22, 0x33}),
        };

        for (const auto& b : trunc_buffers) {
            pb::ByteReader reader{b};
            auto val = reader.read_fixed<std::uint32_t>();
            REQUIRE(!val.has_value());
            CHECK(val.error() == pb::Error::UnexpectedEof);
            CHECK_EQ(reader.remaining().size(), b.size());
        }
    }
}

void test_read_fixed64() {
    {
        auto buf = make_bytes({0x08, 0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01});
        pb::ByteReader reader{buf};
        auto val = reader.read_fixed<std::uint64_t>();
        REQUIRE(val.has_value());
        CHECK_EQ(*val, 0x0102030405060708ull);
        CHECK(reader.empty());
    }
    {
        auto buf = make_bytes({0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07});
        pb::ByteReader reader{buf};
        auto val = reader.read_fixed<std::uint64_t>();
        REQUIRE(!val.has_value());
        CHECK(val.error() == pb::Error::UnexpectedEof);
    }
}

void test_read_bool() {
    {
        auto b0 = make_bytes({0});
        pb::ByteReader r0{b0};
        auto v0 = r0.read_bool();
        REQUIRE(v0.has_value());
        CHECK_EQ(*v0, false);

        auto b1 = make_bytes({1});
        pb::ByteReader r1{b1};
        auto v1 = r1.read_bool();
        REQUIRE(v1.has_value());
        CHECK_EQ(*v1, true);

        auto b2 = make_bytes({2});
        pb::ByteReader r2{b2};
        auto v2 = r2.read_bool();
        REQUIRE(v2.has_value());
        CHECK_EQ(*v2, true);
    }
}

void test_read_sint64() {
    // read_sint64 ZigZag pairs: 0->0, 1->-1, 2->1, 3->-2, 42->21, 43->-22, UINT64_MAX->INT64_MIN
    struct Case {
        std::vector<std::byte> encoded;
        std::int64_t expected;
    };

    std::vector<Case> cases = {
        {make_bytes({0}), 0},
        {make_bytes({1}), -1},
        {make_bytes({2}), 1},
        {make_bytes({3}), -2},
        {make_bytes({42}), 21},
        {make_bytes({43}), -22},
        {make_bytes({0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x01}), INT64_MIN},
    };

    for (const auto& tc : cases) {
        pb::ByteReader reader{tc.encoded};
        auto val = reader.read_sint64();
        REQUIRE(val.has_value());
        CHECK_EQ(*val, tc.expected);
        CHECK(reader.empty());
    }
}

void test_read_string_view() {
    {
        auto buf = make_bytes({0x05, 'h', 'e', 'l', 'l', 'o'});
        pb::ByteReader reader{buf};
        auto val = reader.read_string_view();
        REQUIRE(val.has_value());
        CHECK_EQ(*val, "hello"sv);
        CHECK(reader.empty());
    }

    {
        auto buf = make_bytes({0x03, 'a', 0x00, 'b'});
        pb::ByteReader reader{buf};
        auto val = reader.read_string_view();
        REQUIRE(val.has_value());
        CHECK_EQ(val->size(), 3zu);
        std::string_view expected{"a\0b", 3};
        CHECK_EQ(*val, expected);
        CHECK(reader.empty());
    }

    {
        auto buf = make_bytes({0x05, 'a', 'b', 'c'});
        pb::ByteReader reader{buf};
        auto val = reader.read_string_view();
        REQUIRE(!val.has_value());
        CHECK(val.error() == pb::Error::UnexpectedEof);
    }

    // Zero-length LengthDelimited: length 0 -> success, view empty (size 0), reader empty
    {
        auto buf = make_bytes({0x00});
        pb::ByteReader reader{buf};
        auto val = reader.read_string_view();
        REQUIRE(val.has_value());
        CHECK(val->empty());
        CHECK_EQ(val->size(), 0zu);
        CHECK(reader.empty());
    }
}

void test_read_tag() {
    // tag byte 0x00 (field 0, varint) -> Error::InvalidFieldNumber
    {
        auto buf = make_bytes({0x00});
        pb::ByteReader reader{buf};
        auto tag = pb::read_tag(reader);
        REQUIRE(!tag.has_value());
        CHECK(tag.error() == pb::Error::InvalidFieldNumber);
    }

    // tag byte 0x0B (field 1, wire type 3) -> Error::DeprecatedWireType
    {
        auto buf = make_bytes({0x0B});
        pb::ByteReader reader{buf};
        auto tag = pb::read_tag(reader);
        REQUIRE(!tag.has_value());
        CHECK(tag.error() == pb::Error::DeprecatedWireType);
    }

    // tag byte 0x0C (field 1, wire type 4) -> Error::DeprecatedWireType
    {
        auto buf = make_bytes({0x0C});
        pb::ByteReader reader{buf};
        auto tag = pb::read_tag(reader);
        REQUIRE(!tag.has_value());
        CHECK(tag.error() == pb::Error::DeprecatedWireType);
    }

    // tag byte 0x0E (field 1, wire type 6) -> Error::InvalidWireType
    {
        auto buf = make_bytes({0x0E});
        pb::ByteReader reader{buf};
        auto tag = pb::read_tag(reader);
        REQUIRE(!tag.has_value());
        CHECK(tag.error() == pb::Error::InvalidWireType);
    }

    // tag byte 0x0F (field 1, wire type 7) -> Error::InvalidWireType
    {
        auto buf = make_bytes({0x0F});
        pb::ByteReader reader{buf};
        auto tag = pb::read_tag(reader);
        REQUIRE(!tag.has_value());
        CHECK(tag.error() == pb::Error::InvalidWireType);
    }

    // positive: tag byte 0x2D (field 5, Fixed32) -> field_number==5, wire_type==WireType::Fixed32
    {
        auto buf = make_bytes({0x2D});
        pb::ByteReader reader{buf};
        auto tag = pb::read_tag(reader);
        REQUIRE(tag.has_value());
        CHECK_EQ(tag->field_number, 5u);
        CHECK(tag->wire_type == pb::WireType::Fixed32);
        CHECK(reader.empty());
    }

    // truncated: empty reader -> Error::UnexpectedEof
    {
        auto buf = make_bytes({});
        pb::ByteReader reader{buf};
        auto tag = pb::read_tag(reader);
        REQUIRE(!tag.has_value());
        CHECK(tag.error() == pb::Error::UnexpectedEof);
    }
}

// Policy: read_byte/read_bytes consume nothing on failure (bounds-check before advancing);
// read_varint is streaming — bytes consumed before EOF/malformed stay consumed (no backtracking).
void test_reader_state_after_error() {
    // read_bytes via read_fixed<std::uint32_t> on a 3-byte buffer {0x11,0x22,0x33} -> UnexpectedEof AND
    // remaining().size()==3 (no consumption)
    {
        auto buf = make_bytes({0x11, 0x22, 0x33});
        pb::ByteReader reader{buf};
        auto val = reader.read_fixed<std::uint32_t>();
        REQUIRE(!val.has_value());
        CHECK(val.error() == pb::Error::UnexpectedEof);
        CHECK_EQ(reader.remaining().size(), 3zu);
    }

    // truncated varint on {0x80, 0x80} -> UnexpectedEof AND reader.empty() (both bytes were
    // streamed)
    {
        auto buf = make_bytes({0x80, 0x80});
        pb::ByteReader reader{buf};
        auto val = reader.read_varint();
        REQUIRE(!val.has_value());
        CHECK(val.error() == pb::Error::UnexpectedEof);
        CHECK(reader.empty());
    }

    // malformed 10-byte varint {FF FF FF FF FF FF FF FF FF 02} followed by 0x55: MalformedVarint
    // AND remaining().size()==1 (the trailing 0x55 survives)
    {
        auto buf = make_bytes({0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x02, 0x55});
        pb::ByteReader reader{buf};
        auto val = reader.read_varint();
        REQUIRE(!val.has_value());
        CHECK(val.error() == pb::Error::MalformedVarint);
        CHECK_EQ(reader.remaining().size(), 1zu);
        auto next_byte = reader.read_byte();
        REQUIRE(next_byte.has_value());
        CHECK_EQ(std::to_integer<std::uint8_t>(*next_byte), 0x55);
        CHECK(reader.empty());
    }
}

} // namespace

int main() {
    test_varint_edge_cases();
    test_skip_field();
    test_fixed32_float_decoding();
    test_read_fixed64();
    test_read_bool();
    test_read_sint64();
    test_read_string_view();
    test_read_tag();
    test_reader_state_after_error();

    if (g_failures == 0) {
        std::println("All pb_wire unit tests passed.");
    } else {
        std::println(stderr, "pb_wire unit tests FAILED with {} failure(s).", g_failures);
    }
    return g_failures == 0 ? 0 : 1;
}
