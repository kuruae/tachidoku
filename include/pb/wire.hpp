#pragma once

#include <bit>
#include <cstdint>
#include <cstring>
#include <expected>
#include <span>
#include <string>
#include <string_view>
#include <utility>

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

[[nodiscard]] inline constexpr auto to_size(std::uint64_t len) noexcept
    -> std::expected<std::size_t, Error> {
    if (!std::in_range<std::size_t>(len)) {
        return std::unexpected{Error::UnexpectedEof};
    }
    return static_cast<std::size_t>(len);
}

class ByteReader {
public:
    constexpr explicit ByteReader(std::span<const std::byte> data) noexcept : data_(data) {}

    [[nodiscard]] constexpr bool empty() const noexcept { return data_.empty(); }
    [[nodiscard]] constexpr std::size_t size() const noexcept { return data_.size(); }
    [[nodiscard]] constexpr std::span<const std::byte> remaining() const noexcept { return data_; }

    [[nodiscard]] auto read_byte() noexcept -> std::expected<std::byte, Error>;
    [[nodiscard]] auto read_bytes(std::size_t n) noexcept
        -> std::expected<std::span<const std::byte>, Error>;
    [[nodiscard]] auto read_varint() noexcept -> std::expected<std::uint64_t, Error>;

    template <typename T>
        requires(sizeof(T) == 4 || sizeof(T) == 8) && std::is_trivially_copyable_v<T>
    [[nodiscard]] auto read_fixed() noexcept -> std::expected<T, Error> {
        auto bytes = read_bytes(sizeof(T));
        if (!bytes) {
            return std::unexpected{bytes.error()};
        }

        auto raw = std::conditional_t<sizeof(T) == 4, std::uint32_t, std::uint64_t>{};
        std::memcpy(&raw, bytes->data(), sizeof(raw));

        if constexpr (std::endian::native != std::endian::little) {
            raw = std::byteswap(raw);
        }
        return std::bit_cast<T>(raw);
    }

    [[nodiscard]] auto read_uint64() noexcept -> std::expected<std::uint64_t, Error> {
        return read_varint();
    }

    [[nodiscard]] auto read_uint32() noexcept -> std::expected<std::uint32_t, Error> {
        return read_varint().transform([](auto v) { return static_cast<std::uint32_t>(v); });
    }

    [[nodiscard]] auto read_int64() noexcept -> std::expected<std::int64_t, Error> {
        return read_varint().transform([](auto v) { return static_cast<std::int64_t>(v); });
    }

    [[nodiscard]] auto read_int32() noexcept -> std::expected<std::int32_t, Error> {
        return read_varint().transform([](auto v) { return static_cast<std::int32_t>(v); });
    }

    [[nodiscard]] auto read_sint64() noexcept -> std::expected<std::int64_t, Error> {
        return read_varint().transform([](auto v) {
            const auto mask = std::uint64_t{0} - (v & 1);
            return std::bit_cast<std::int64_t>((v >> 1) ^ mask);
        });
    }

    [[nodiscard]] auto read_float() noexcept -> std::expected<float, Error> {
        return read_fixed<float>();
    }

    [[nodiscard]] auto read_bool() noexcept -> std::expected<bool, Error> {
        return read_varint().transform([](auto v) { return v != 0; });
    }

    [[nodiscard]] auto read_len_bytes() noexcept
        -> std::expected<std::span<const std::byte>, Error> {
        auto len = read_varint();
        if (!len)
            return std::unexpected{len.error()};

        if (*len > std::numeric_limits<std::size_t>::max()) {
            return std::unexpected{Error::UnexpectedEof};
        }

        return read_bytes(static_cast<std::size_t>(*len));
    }

    [[nodiscard]] auto read_string() -> std::expected<std::string, Error> {
        return read_len_bytes().transform([](std::span<const std::byte> b) {
            return std::string{reinterpret_cast<const char*>(b.data()), b.size()};
        });
    }

    // caller must have just read a LengthDelimited tag
    // returned view aliases the reader's underlying buffer (valid while that buffer is alive)
    [[nodiscard]] auto read_string_view() noexcept -> std::expected<std::string_view, Error> {
        return read_varint()
            .and_then([this](auto len) { return read_bytes(static_cast<size_t>(len)); })
            .transform([](auto bytes) {
                return std::string_view{reinterpret_cast<const char*>(bytes.data()), bytes.size()};
            });
    }

private:
    std::span<const std::byte> data_;
};

[[nodiscard]] auto read_tag(ByteReader& reader) noexcept -> std::expected<Tag, Error>;
[[nodiscard]] auto skip_field(ByteReader& reader, WireType type) noexcept
    -> std::expected<void, Error>;

} // namespace pb
