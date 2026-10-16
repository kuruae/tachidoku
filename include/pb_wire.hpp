#pragma once

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <span>
#include <string_view>

namespace pb {

enum class WireType : std::uint8_t {
    Varint = 0,
    Fixed64 = 1,
    LengthDelimited = 2,
    Fixed32 = 5,
};

struct Tag {
    std::uint32_t field_number;
    WireType wire_type;
};

enum class Error {
    UnexpectedEof,
    DeprecatedWireType,
    MalformedVarint,
    InvalidWireType,
    InvalidFieldNumber,
    MaxDepthExceeded,
};

class ByteReader {
public:
    constexpr explicit ByteReader(std::span<const std::byte> data) noexcept : data_(data) {}

    [[nodiscard]] constexpr bool empty() const noexcept {
        return data_.empty();
    }
    [[nodiscard]] constexpr std::size_t size() const noexcept {
        return data_.size();
    }
    [[nodiscard]] constexpr std::span<const std::byte> remaining() const noexcept {
        return data_;
    }

    [[nodiscard]] auto read_byte() noexcept -> std::expected<std::byte, Error> {
        if (data_.empty()) {
            return std::unexpected{Error::UnexpectedEof};
        }
        std::byte b = data_.front();
        data_ = data_.subspan(1);
        return b;
    }

    [[nodiscard]] auto read_bytes(std::size_t n) noexcept
        -> std::expected<std::span<const std::byte>, Error> {
        if (data_.size() < n) {
            return std::unexpected{Error::UnexpectedEof};
        }
        auto out = data_.subspan(0, n);
        data_ = data_.subspan(n);
        return out;
    }

    [[nodiscard]] auto read_varint() noexcept -> std::expected<std::uint64_t, Error> {
        std::uint64_t result = 0;
        int shift = 0;

        // varints encode at most 64 bits over up to 10 bytes
        for (size_t i{}; i < 10; ++i) {
            auto current_byte = read_byte();
            if (!current_byte) {
                return std::unexpected{current_byte.error()};
            }

            auto val = std::to_integer<std::uint8_t>(*current_byte);
            auto payload = static_cast<std::uint64_t>(val & 0x7F);

            // on the 10th byte (i == 9, shift == 63), only the lowest bit can be set for 64bit int
            if (i == 9 && payload > 1) {
                return std::unexpected{Error::MalformedVarint};
            }

            result |= (payload << shift);

            if ((val & 0x80) == 0) {
                return result; // Terminal byte
            }

            shift += 7;
        }

        // exceeded 10 bytes without encountering a terminal byte (0x80 clear)
        return std::unexpected{Error::MalformedVarint};
    }

    [[nodiscard]] auto read_fixed32() noexcept -> std::expected<std::uint32_t, Error> {
        auto bytes = read_bytes(4);
        if (!bytes) {
            return std::unexpected{bytes.error()};
        }
        std::uint32_t val{};
        std::memcpy(&val, bytes->data(), sizeof(val));
        if constexpr (std::endian::native != std::endian::little) {
            val = std::byteswap(val);
        }
        return val;
    }

    [[nodiscard]] auto read_fixed64() noexcept -> std::expected<std::uint64_t, Error> {
        auto bytes = read_bytes(8);
        if (!bytes) {
            return std::unexpected{bytes.error()};
        }
        std::uint64_t val{};
        std::memcpy(&val, bytes->data(), sizeof(val));
        if constexpr (std::endian::native != std::endian::little) {
            val = std::byteswap(val);
        }
        return val;
    }

    [[nodiscard]] auto read_float() noexcept -> std::expected<float, Error> {
        auto val = read_fixed32();
        if (!val) {
            return std::unexpected{val.error()};
        }
        return std::bit_cast<float>(*val);
    }

    [[nodiscard]] auto read_bool() noexcept -> std::expected<bool, Error> {
        auto val = read_varint();
        if (!val) {
            return std::unexpected{val.error()};
        }
        return *val != 0;
    }

    [[nodiscard]] auto read_sint64() noexcept -> std::expected<std::int64_t, Error> {
        auto val = read_varint();
        if (!val) {
            return std::unexpected{val.error()};
        }
        auto u = *val;
        auto sign_mask = static_cast<std::uint64_t>(0) - (u & static_cast<std::uint64_t>(1));
        auto decoded = (u >> 1) ^ sign_mask;
        return static_cast<std::int64_t>(decoded);
    }

    // Caller must have just read a LengthDelimited tag.
    // The returned view aliases the reader's underlying buffer (valid while that buffer is alive).
    [[nodiscard]] auto read_string_view() noexcept -> std::expected<std::string_view, Error> {
        auto len = read_varint();
        if (!len) {
            return std::unexpected{len.error()};
        }
        auto bytes = read_bytes(static_cast<std::size_t>(*len));
        if (!bytes) {
            return std::unexpected{bytes.error()};
        }
        return std::string_view{reinterpret_cast<const char*>(bytes->data()), bytes->size()};
    }

private:
    std::span<const std::byte> data_;
};

[[nodiscard]] auto read_tag(ByteReader& reader) noexcept -> std::expected<Tag, Error>;
[[nodiscard]] auto skip_field(ByteReader& reader, WireType type) noexcept
    -> std::expected<void, Error>;
[[nodiscard]] auto dump(ByteReader reader, std::size_t indent = 0, std::size_t depth = 0)
    -> std::expected<void, Error>;

} // namespace pb
