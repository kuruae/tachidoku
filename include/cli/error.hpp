#pragma once

#include <enchantum/enchantum.hpp>
#include <print>
#include <type_traits>
#include <variant>

namespace cli {

enum struct Error {
    Help,
    MissingArguments,
    TooManyArguments,
    UnknownOption,
    FileWriteError,
    JsonSerializationError,
};

template <typename E>
    requires std::is_enum_v<E>
constexpr auto report_error(E error) noexcept -> int {
    std::println(stderr,
                 "tachidoku: error [{}]: {}",
                 enchantum::raw_type_name<E>,
                 enchantum::to_string(error));
    return 1;
}

template <typename... Ts>
auto report_error(const std::variant<Ts...>& error) -> int {
    return std::visit([](const auto& err) { return report_error(err); }, error);
}

} // namespace cli
