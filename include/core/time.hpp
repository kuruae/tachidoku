#pragma once

#include <cstdint>
#include <optional>

namespace core {

[[nodiscard]] constexpr auto from_epoch_ms(std::int64_t ms) noexcept
    -> std::optional<std::int64_t> {
    if (ms <= 0) {
        return std::nullopt;
    }
    return ms / 1000;
}

[[nodiscard]] constexpr auto from_epoch_s(std::int64_t s) noexcept
    -> std::optional<std::int64_t> {
    if (s <= 0) {
        return std::nullopt;
    }
    return s;
}

} // namespace core
