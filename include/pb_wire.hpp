#pragma once

#include <cstddef>
#include <cstdint>
#include <expected>
#include <span>

namespace pb {

enum struct Error { UnexpectedEof, MalformedVarint };

enum struct WireType : std::uint8_t {
    Varint = 0,
    Fixed64 = 1,
    LengthDelimited = 2,
    StartGroup = 3,
    EndGroup = 4,
    Fixed32 = 5
};

struct Tag {
    std::uint32_t field_number;
    WireType wire_type;
};

struct ByteReader {
    explicit ByteReader(std::span<const std::byte> data) : data_(data) {};

    [[nodiscard]] auto empty() const noexcept -> bool { return data_.empty(); }
    [[nodiscard]] auto size() const noexcept -> std::size_t { return data_.size(); }

    [[nodiscard]] auto read_byte() noexcept -> std::expected<std::byte, Error> {
        if (data_.empty()) {
            return std::unexpected{Error::UnexpectedEof};
        }

        auto byte_to_read = data_[0];
        data_ = data_.subspan(1);
        return byte_to_read;
    }

    [[nodiscard]] auto read_bytes(std::size_t n) noexcept
        -> std::expected<std::span<const std::byte>, Error> {
        if (data_.size() < n) {
            return std::unexpected{Error::UnexpectedEof};
        }

        auto bytes_to_read = data_.first(n);
        data_ = data_.subspan(n);
        return bytes_to_read;
    }

    [[nodiscard]] auto read_varint() noexcept -> std::expected<std::uint64_t, Error> {
        std::uint64_t result = 0;
        for (int shift = 0; shift < 64; shift += 7) {
            auto byte = read_byte();
            if (!byte) {
                return std::unexpected{byte.error()};
            }
            auto lower7 = std::to_integer<std::uint64_t>(*byte & std::byte{0x7F});
            result |= (lower7 << shift);
            if ((*byte & std::byte{0x80}) == std::byte{0}) {
                return result; // no continuation bit: we're done
            }
        }
        return std::unexpected{Error::MalformedVarint}; // ran past 10 bytes, corrupt
    }

  private:
    std::span<const std::byte> data_;
};

} // namespace pb
