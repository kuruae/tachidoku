#include "pb_wire.hpp"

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
        case 5:
            wire_type = WireType::Fixed32;
            break;
        default:
            return std::unexpected{Error::InvalidWireType};
    }

    return Tag{field_number, wire_type};
}

void dump(ByteReader reader, std::size_t indent) {
    while (!reader.empty()) {
        auto tag = read_tag(reader);
        if (!tag) {
            std::println(stderr, "{}!! tag read failed", std::string(indent, ' '));
            return;
        }

        std::println(stderr, "{}field : {}", std::string(indent, ' '), tag->field_number);

        switch (tag->wire_type) {
            case WireType::Varint: {
                auto v = reader.read_varint();
                if (!v) {
                    std::println(stderr, "{}!! bad varint", std::string(indent, ' '));
                    return;
                }
                std::println(stderr, "varint = {}", *v);
                break;
            }
            case WireType::Fixed64: {
                auto bytes = reader.read_bytes(8);
                if (!bytes) {
                    std::println(stderr, "{}!! truncated fixed64", std::string(indent, ' '));
                    return;
                }
                std::println(stderr, "fixed64 ({} bytes)", bytes->size());
                break;
            }
            case WireType::Fixed32: {
                auto bytes = reader.read_bytes(4);
                if (!bytes) {
                    std::println(stderr, "{}!! truncated fixed32", std::string(indent, ' '));
                    return;
                }
                std::println(stderr, "fixed32 ({} bytes)", bytes->size());
                break;
            }
            case WireType::LengthDelimited: {
                auto len = reader.read_varint();
                if (!len) {
                    std::println(stderr, "!! bad length");
                    return;
                }

                auto bytes = reader.read_bytes(*len);
                if (!bytes) {
                    std::println(stderr, "!! truncated payload");
                    return;
                }

                std::println(stderr, "length-delimited ({} bytes)", bytes->size());

                // Try parsing as nested sub-message
                ByteReader sub(*bytes);
                dump(sub, indent + 2);
                break;
            }
        }
    }
}

} // namespace pb
