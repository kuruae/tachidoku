#pragma once

#include <algorithm>
#include <string_view>

namespace core {

[[nodiscard]] constexpr auto ascii_tolower(char c) noexcept -> char {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + ('a' - 'A')) : c;
}

[[nodiscard]] constexpr auto iequals(std::string_view a, std::string_view b) noexcept -> bool {
    return std::ranges::equal(
        a, b, [](char x, char y) { return ascii_tolower(x) == ascii_tolower(y); });
}

} // namespace core
