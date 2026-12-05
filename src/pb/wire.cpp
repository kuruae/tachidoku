#include "pb/wire.hpp"

namespace pb {
namespace {

// protobuf max field number is 2^29 - 1 (536,870,911)
constexpr std::uint64_t max_field_number = (1ULL << 29) - 1;

} // namespace

[[nodiscard]] auto ByteReader::read_byte() noexcept -> std::expected<std::byte, Error> {
    if (data_.empty()) {
        return std::unexpected{Error::UnexpectedEof};
    }
    std::byte b = data_.front();
    data_ = data_.subspan(1);
    return b;
}

[[nodiscard]] auto ByteReader::read_bytes(std::size_t n) noexcept
    -> std::expected<std::span<const std::byte>, Error> {
    if (data_.size() < n) {
        return std::unexpected{Error::UnexpectedEof};
    }
    auto out = data_.subspan(0, n);
    data_ = data_.subspan(n);
    return out;
}

[[nodiscard]] auto ByteReader::read_varint() noexcept -> std::expected<std::uint64_t, Error> {
    std::uint64_t result = 0;
    int shift = 0;

    // varints encode at most 64 bits over up to 10 bytes
    for (std::size_t i{}; i < 10; ++i) {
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

auto read_tag(ByteReader& reader) noexcept -> std::expected<Tag, Error> {
    auto raw = reader.read_varint();
    if (!raw) {
        return std::unexpected{raw.error()};
    }

    std::uint64_t fn = *raw >> 3;
    if (fn == 0 || fn > max_field_number) {
        return std::unexpected{Error::InvalidFieldNumber};
    }

    auto field_number = static_cast<std::uint32_t>(fn);
    auto wire_raw = static_cast<std::uint8_t>(*raw & 0x07);

    WireType wire_type{};
    switch (wire_raw) {
        case 0:
            wire_type = WireType::Varint;
            break;
        case 1:
            wire_type = WireType::Fixed64;
            break;
        case 2:
            wire_type = WireType::LengthDelimited;
            break;
        case 3:
        case 4:
            return std::unexpected{Error::DeprecatedWireType};
        case 5:
            wire_type = WireType::Fixed32;
            break;
        default:
            return std::unexpected{Error::InvalidWireType};
    }

    return Tag{field_number, wire_type};
}

auto skip_field(ByteReader& reader, WireType type) noexcept -> std::expected<void, Error> {
    switch (type) {
        case WireType::Varint: {
            auto res = reader.read_varint();
            if (!res) {
                return std::unexpected{res.error()};
            }
            return {};
        }
        case WireType::Fixed64: {
            auto res = reader.read_bytes(8);
            if (!res) {
                return std::unexpected{res.error()};
            }
            return {};
        }
        case WireType::LengthDelimited: {
            auto raw_len = reader.read_varint();
            if (!raw_len) {
                return std::unexpected{raw_len.error()};
            }
            auto len = to_size(*raw_len);
            if (!len) {
                return std::unexpected{len.error()};
            }
            auto res = reader.read_bytes(*len);
            if (!res) {
                return std::unexpected{res.error()};
            }
            return {};
        }
        case WireType::Fixed32: {
            auto res = reader.read_bytes(4);
            if (!res) {
                return std::unexpected{res.error()};
            }
            return {};
        }
    }
    return std::unexpected{Error::InvalidWireType};
}

} // namespace pb
