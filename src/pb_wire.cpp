#include "pb_wire.hpp"

#include <bit>
#include <cstring>
#include <print>

namespace pb {

auto read_tag(ByteReader& reader) noexcept -> std::expected<Tag, Error> {
    auto raw = reader.read_varint();
    if (!raw) {
        return std::unexpected{raw.error()};
    }

    auto field_number = static_cast<std::uint32_t>(*raw >> 3);
    auto wire_raw = static_cast<std::uint8_t>(*raw & 0x07);

    if (field_number == 0) {
        return std::unexpected{Error::InvalidFieldNumber};
    }

    WireType wire_type;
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
            return std::unexpected{Error::DeprecatedWireType};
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
            auto len = reader.read_varint();
            if (!len) {
                return std::unexpected{len.error()};
            }
            auto res = reader.read_bytes(static_cast<std::size_t>(*len));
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

auto dump(ByteReader reader, std::size_t indent, std::size_t depth) -> std::expected<void, Error> {
    static constexpr auto max_depth = 50zu;
    if (depth >= max_depth) {
        std::println(stderr, "Max Depth Exceeded ({}/{})", depth, max_depth);
        return std::unexpected{Error::MaxDepthExceeded};
    }

    while (!reader.empty()) {
        auto tag = read_tag(reader);
        if (!tag) {
            std::println(stderr, "{}!! tag read failed", std::string(indent, ' '));
            return std::unexpected{tag.error()};
        }

        std::println(stderr, "{}field : {}", std::string(indent, ' '), tag->field_number);

        switch (tag->wire_type) {
            case WireType::Varint: {
                auto v = reader.read_varint();
                if (!v) {
                    std::println(stderr, "{}!! bad varint", std::string(indent, ' '));
                    return std::unexpected{v.error()};
                }
                std::println(stderr, "varint = {}", *v);
                break;
            }
            case WireType::Fixed64: {
                auto bytes = reader.read_bytes(8);
                if (!bytes) {
                    std::println(stderr, "{}!! truncated fixed64", std::string(indent, ' '));
                    return std::unexpected{bytes.error()};
                }
                std::uint64_t val{};
                std::memcpy(&val, bytes->data(), sizeof(val));
                if constexpr (std::endian::native != std::endian::little) {
                    val = std::byteswap(val);
                }
                std::println(stderr, "fixed64 = {} (0x{:x})", val, val);
                break;
            }
            case WireType::Fixed32: {
                auto bytes = reader.read_bytes(4);
                if (!bytes) {
                    std::println(stderr, "{}!! truncated fixed32", std::string(indent, ' '));
                    return std::unexpected{bytes.error()};
                }
                std::uint32_t val{};
                std::memcpy(&val, bytes->data(), sizeof(val));
                if constexpr (std::endian::native != std::endian::little) {
                    val = std::byteswap(val);
                }
                std::println(stderr, "fixed32 = {} (0x{:x})", val, val);
                break;
            }
            case WireType::LengthDelimited: {
                auto len = reader.read_varint();
                if (!len) {
                    std::println(stderr, "{}!! bad length", std::string(indent, ' '));
                    return std::unexpected{len.error()};
                }

                auto bytes = reader.read_bytes(*len);
                if (!bytes) {
                    std::println(stderr, "{}!! truncated payload", std::string(indent, ' '));
                    return std::unexpected{bytes.error()};
                }

                std::println(stderr, "length-delimited ({} bytes)", bytes->size());

                // Try parsing as nested sub-message
                ByteReader sub(*bytes);
                auto res = dump(sub, indent + 2, depth + 1);
                if (!res) {
                    return res;
                }
                break;
            }
        }
    }

    return {};
}

} // namespace pb
