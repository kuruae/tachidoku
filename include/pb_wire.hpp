#pragma once

#include <cstddef>
#include <cstdint>
#include <expected>
#include <span>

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
    MalformedVarint,
    InvalidWireType,
    InvalidFieldNumber,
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
        for (int i{}; i < 10; ++i) {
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

private:
    std::span<const std::byte> data_;
};

[[nodiscard]] auto read_tag(ByteReader& reader) noexcept -> std::expected<Tag, Error>;
void dump(ByteReader reader, std::size_t indent = 0);

} // namespace pb
