#pragma once

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "core/limits.hpp"
#include "pb/wire.hpp"

namespace pb {

namespace detail {

template <typename T>
struct is_optional : std::false_type {};

template <typename T>
struct is_optional<std::optional<T>> : std::true_type {};

template <typename T>
inline constexpr bool is_optional_v = is_optional<T>::value;

template <typename T>
struct is_vector : std::false_type {};

template <typename T>
struct is_vector<std::vector<T>> : std::true_type {};

template <typename T>
inline constexpr bool is_vector_v = is_vector<T>::value;

[[nodiscard]] inline auto expect_wire(const Tag& tag, WireType wanted) noexcept
    -> std::expected<void, Error> {
    if (tag.wire_type != wanted) {
        return std::unexpected{Error::InvalidWireType};
    }
    return {};
}

template <typename Scalar>
[[nodiscard]] auto read_scalar(ByteReader& reader, const Tag& tag) -> std::expected<Scalar, Error> {
    if constexpr (std::same_as<Scalar, std::string>) {
        if (auto st = expect_wire(tag, WireType::LengthDelimited); !st) {
            return std::unexpected{st.error()};
        }
        return reader.read_string();
    } else if constexpr (std::same_as<Scalar, std::int64_t>) {
        if (auto st = expect_wire(tag, WireType::Varint); !st) {
            return std::unexpected{st.error()};
        }
        return reader.read_int64();
    } else if constexpr (std::same_as<Scalar, std::int32_t>) {
        if (auto st = expect_wire(tag, WireType::Varint); !st) {
            return std::unexpected{st.error()};
        }
        return reader.read_int32();
    } else if constexpr (std::same_as<Scalar, std::uint64_t>) {
        if (auto st = expect_wire(tag, WireType::Varint); !st) {
            return std::unexpected{st.error()};
        }
        return reader.read_varint();
    } else if constexpr (std::same_as<Scalar, bool>) {
        if (auto st = expect_wire(tag, WireType::Varint); !st) {
            return std::unexpected{st.error()};
        }
        return reader.read_bool();
    } else if constexpr (std::same_as<Scalar, float>) {
        if (auto st = expect_wire(tag, WireType::Fixed32); !st) {
            return std::unexpected{st.error()};
        }
        return reader.read_float();
    } else if constexpr (std::same_as<Scalar, std::vector<std::byte>>) {
        if (auto st = expect_wire(tag, WireType::LengthDelimited); !st) {
            return std::unexpected{st.error()};
        }
        auto bytes = reader.read_len_bytes();
        if (!bytes) {
            return std::unexpected{bytes.error()};
        }
        return std::vector<std::byte>(bytes->begin(), bytes->end());
    } else {
        static_assert(sizeof(Scalar) == 0, "Unsupported protobuf scalar field type");
    }
}

[[nodiscard]] inline auto
read_packed_or_unpacked_int64(ByteReader& reader, const Tag& tag, std::vector<std::int64_t>& out)
    -> std::expected<void, Error> {
    if (tag.wire_type == WireType::Varint) {
        if (out.size() >= core::limits::max_categories) {
            return std::unexpected{Error::ResourceLimitExceeded};
        }
        auto val = reader.read_int64();
        if (!val) {
            return std::unexpected{val.error()};
        }
        out.push_back(*val);
        return {};
    }
    if (tag.wire_type == WireType::LengthDelimited) {
        auto bytes = reader.read_len_bytes();
        if (!bytes) {
            return std::unexpected{bytes.error()};
        }
        ByteReader packed{*bytes};
        while (!packed.empty()) {
            if (out.size() >= core::limits::max_categories) {
                return std::unexpected{Error::ResourceLimitExceeded};
            }
            auto val = packed.read_int64();
            if (!val) {
                return std::unexpected{val.error()};
            }
            out.push_back(*val);
        }
        return {};
    }
    return std::unexpected{Error::InvalidWireType};
}

} // namespace detail

template <std::uint32_t FieldNum,
          typename Message,
          typename Member,
          typename ParserFn = std::nullptr_t>
struct Field {
    static constexpr std::uint32_t number = FieldNum;
    Member Message::* member;
    ParserFn parser = nullptr;

    [[nodiscard]] auto parse(ByteReader& reader, const Tag& tag, Message& out) const
        -> std::expected<void, Error> {
        if constexpr (!std::same_as<ParserFn, std::nullptr_t>) {
            if (auto st = detail::expect_wire(tag, WireType::LengthDelimited); !st) {
                return std::unexpected{st.error()};
            }
            auto bytes = reader.read_len_bytes();
            if (!bytes) {
                return std::unexpected{bytes.error()};
            }
            auto parsed = parser(*bytes);
            if (!parsed) {
                return std::unexpected{parsed.error()};
            }
            if constexpr (detail::is_vector_v<Member>) {
                (out.*member).push_back(std::move(*parsed));
            } else {
                out.*member = std::move(*parsed);
            }
            return {};
        } else if constexpr (std::same_as<Member, std::vector<std::int64_t>>) {
            return detail::read_packed_or_unpacked_int64(reader, tag, out.*member);
        } else if constexpr (std::same_as<Member, std::vector<std::byte>>) {
            auto val = detail::read_scalar<Member>(reader, tag);
            if (!val) {
                return std::unexpected{val.error()};
            }
            out.*member = std::move(*val);
            return {};
        } else if constexpr (detail::is_vector_v<Member>) {
            using ValueType = typename Member::value_type;
            auto val = detail::read_scalar<ValueType>(reader, tag);
            if (!val) {
                return std::unexpected{val.error()};
            }
            (out.*member).push_back(std::move(*val));
            return {};
        } else if constexpr (detail::is_optional_v<Member>) {
            using ValueType = typename Member::value_type;
            auto val = detail::read_scalar<ValueType>(reader, tag);
            if (!val) {
                return std::unexpected{val.error()};
            }
            out.*member = std::move(*val);
            return {};
        } else {
            auto val = detail::read_scalar<Member>(reader, tag);
            if (!val) {
                return std::unexpected{val.error()};
            }
            out.*member = std::move(*val);
            return {};
        }
    }
};

template <std::uint32_t FieldNum, typename Message, typename Member>
[[nodiscard]] constexpr auto field(Member Message::* member) noexcept
    -> Field<FieldNum, Message, Member> {
    return {member, nullptr};
}

template <std::uint32_t FieldNum, typename Message, typename Member, typename ParserFn>
[[nodiscard]] constexpr auto field(Member Message::* member, ParserFn parser) noexcept
    -> Field<FieldNum, Message, Member, ParserFn> {
    return {member, parser};
}

template <typename Message, typename... Fields>
[[nodiscard]] auto decode(std::span<const std::byte> bytes, const Fields&... fields)
    -> std::expected<Message, Error> {
    ByteReader reader{bytes};
    Message out{};

    while (!reader.empty()) {
        auto tag = read_tag(reader);
        if (!tag) {
            return std::unexpected{tag.error()};
        }

        bool matched = false;
        std::expected<void, Error> status{};

        (([&] {
             if (!matched && tag->field_number == Fields::number) {
                 matched = true;
                 status = fields.parse(reader, *tag, out);
             }
         }()),
         ...);

        if (!matched) {
            status = skip_field(reader, tag->wire_type);
        }
        if (!status) {
            return std::unexpected{status.error()};
        }
    }

    return out;
}

} // namespace pb
