#include "pb_wire.hpp"

#include <algorithm>
#include <bit>
#include <cctype>
#include <cstring>
#include <limits>
#include <print>
#include <string>
#include <string_view>

namespace pb {
namespace {

// protobuf max field number is 2^29 - 1 (536,870,911)
constexpr std::uint64_t max_field_number = (1ULL << 29) - 1;

[[nodiscard]] constexpr auto to_size(std::uint64_t len) noexcept
    -> std::expected<std::size_t, Error> {
    if (len > std::numeric_limits<std::size_t>::max()) {
        return std::unexpected{Error::UnexpectedEof};
    }
    return static_cast<std::size_t>(len);
}

// probes whether a byte span is a structurally valid protobuf message.
// used by `dump()` to distinguish nested sub messgaes from byte strings.
[[nodiscard]] auto is_valid_message(ByteReader reader, std::size_t depth) noexcept -> bool {
    static constexpr std::size_t max_depth = 50zu;
    if (reader.empty() || depth >= max_depth) {
        return false;
    }

    while (!reader.empty()) {
        auto tag = read_tag(reader);
        if (!tag) {
            return false;
        }
        if (!skip_field(reader, tag->wire_type)) {
            return false;
        }
    }
    return true;
}

[[nodiscard]] auto is_printable_ascii(std::span<const std::byte> bytes) noexcept -> bool {
    return std::ranges::all_of(bytes, [](std::byte b) {
        auto c = std::to_integer<unsigned char>(b);
        return std::isprint(c) != 0 || c == '\n' || c == '\r' || c == '\t';
    });
}

} // namespace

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

auto dump(ByteReader reader, std::size_t indent, std::size_t depth) -> std::expected<void, Error> {
    static constexpr auto max_depth = 50zu;
    if (depth >= max_depth) {
        std::println(stderr, "Max Depth Exceeded ({}/{})", depth, max_depth);
        return std::unexpected{Error::MaxDepthExceeded};
    }

    const std::string pad(indent, ' ');

    while (!reader.empty()) {
        auto tag = read_tag(reader);
        if (!tag) {
            std::println(stderr, "{}!! tag read failed", pad);
            return std::unexpected{tag.error()};
        }

        std::print(stderr, "{}field {}: ", pad, tag->field_number);

        switch (tag->wire_type) {
            case WireType::Varint: {
                auto v = reader.read_varint();
                if (!v) {
                    std::println(stderr, "!! bad varint");
                    return std::unexpected{v.error()};
                }
                std::println(stderr, "varint = {}", *v);
                break;
            }
            case WireType::Fixed64: {
                auto bytes = reader.read_bytes(8);
                if (!bytes) {
                    std::println(stderr, "!! truncated fixed64");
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
                    std::println(stderr, "!! truncated fixed32");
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
                auto raw_len = reader.read_varint();
                if (!raw_len) {
                    std::println(stderr, "!! bad length");
                    return std::unexpected{raw_len.error()};
                }
                auto len = to_size(*raw_len);
                if (!len) {
                    std::println(stderr, "!! length overflow");
                    return std::unexpected{len.error()};
                }

                auto bytes = reader.read_bytes(*len);
                if (!bytes) {
                    std::println(stderr, "!! truncated payload");
                    return std::unexpected{bytes.error()};
                }

                // if it's a valid sub-message and not purely printable text, recurse into it
                // otherwise print it as string or opaque byte blob.
                ByteReader sub(*bytes);
                if (!bytes->empty() && !is_printable_ascii(*bytes) &&
                    is_valid_message(sub, depth + 1)) {
                    std::println(stderr, "message ({} bytes) {{", bytes->size());
                    auto res = dump(sub, indent + 2, depth + 1);
                    if (!res) {
                        return res;
                    }
                    std::println(stderr, "{}}}", pad);
                } else if (is_printable_ascii(*bytes)) {
                    std::string_view sv{reinterpret_cast<const char*>(bytes->data()),
                                        bytes->size()};
                    std::println(stderr, "string = \"{}\"", sv);
                } else {
                    std::println(stderr, "bytes ({} bytes)", bytes->size());
                }
                break;
            }
        }
    }

    return {};
}

} // namespace pb
