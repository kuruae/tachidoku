#include "pb/dump.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <format>
#include <iterator>

namespace pb {
namespace {

// probes whether a byte span is a structurally valid protobuf message
// to distinguish nested sub messgaes from byte strings.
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

[[nodiscard]] auto
dump_impl(std::string& out, ByteReader& reader, std::size_t indent, std::size_t depth)
    -> std::expected<void, Error> {
    static constexpr auto max_depth = 50zu;
    if (depth >= max_depth) {
        std::format_to(std::back_inserter(out), "Max Depth Exceeded ({}/{})\n", depth, max_depth);
        return std::unexpected{Error::MaxDepthExceeded};
    }

    while (!reader.empty()) {
        auto tag = read_tag(reader);
        if (!tag) {
            std::format_to(std::back_inserter(out), "{:{}}!! tag read failed\n", "", indent);
            return std::unexpected{tag.error()};
        }

        std::format_to(std::back_inserter(out), "{:{}}field {}: ", "", indent, tag->field_number);

        switch (tag->wire_type) {
            case WireType::Varint: {
                auto v = reader.read_varint();
                if (!v) {
                    std::format_to(std::back_inserter(out), "!! bad varint\n");
                    return std::unexpected{v.error()};
                }
                std::format_to(std::back_inserter(out), "varint = {}\n", *v);
                break;
            }
            case WireType::Fixed64: {
                auto bytes = reader.read_bytes(8);
                if (!bytes) {
                    std::format_to(std::back_inserter(out), "!! truncated fixed64\n");
                    return std::unexpected{bytes.error()};
                }
                std::uint64_t val{};
                std::memcpy(&val, bytes->data(), sizeof(val));
                if constexpr (std::endian::native != std::endian::little) {
                    val = std::byteswap(val);
                }
                std::format_to(std::back_inserter(out), "fixed64 = {} (0x{:x})\n", val, val);
                break;
            }
            case WireType::Fixed32: {
                auto bytes = reader.read_bytes(4);
                if (!bytes) {
                    std::format_to(std::back_inserter(out), "!! truncated fixed32\n");
                    return std::unexpected{bytes.error()};
                }
                std::uint32_t val{};
                std::memcpy(&val, bytes->data(), sizeof(val));
                if constexpr (std::endian::native != std::endian::little) {
                    val = std::byteswap(val);
                }
                std::format_to(std::back_inserter(out), "fixed32 = {} (0x{:x})\n", val, val);
                break;
            }
            case WireType::LengthDelimited: {
                auto raw_len = reader.read_varint();
                if (!raw_len) {
                    std::format_to(std::back_inserter(out), "!! bad length\n");
                    return std::unexpected{raw_len.error()};
                }
                auto len = to_size(*raw_len);
                if (!len) {
                    std::format_to(std::back_inserter(out), "!! length overflow\n");
                    return std::unexpected{len.error()};
                }

                auto bytes = reader.read_bytes(*len);
                if (!bytes) {
                    std::format_to(std::back_inserter(out), "!! truncated payload\n");
                    return std::unexpected{bytes.error()};
                }

                // if it's a valid sub-message and not purely printable text, recurse into it
                // otherwise print it as string or opaque byte blob.
                ByteReader sub(*bytes);
                if (!bytes->empty() && !is_printable_ascii(*bytes) &&
                    is_valid_message(sub, depth + 1)) {
                    std::format_to(
                        std::back_inserter(out), "message ({} bytes) {{\n", bytes->size());
                    auto res = dump_impl(out, sub, indent + 2, depth + 1);
                    if (!res) {
                        return res;
                    }
                    std::format_to(std::back_inserter(out), "{:{}}}}\n", "", indent);
                } else if (is_printable_ascii(*bytes)) {
                    std::string_view sv{reinterpret_cast<const char*>(bytes->data()),
                                        bytes->size()};
                    std::format_to(std::back_inserter(out), "string = \"{}\"\n", sv);
                } else {
                    std::format_to(std::back_inserter(out), "bytes ({} bytes)\n", bytes->size());
                }
                break;
            }
        }
    }

    return {};
}

} // namespace

auto dump(ByteReader reader, std::size_t indent, std::size_t depth) -> DumpResult {
    std::string out;
    auto status = dump_impl(out, reader, indent, depth);
    return {.text = std::move(out), .status = status};
}

} // namespace pb
