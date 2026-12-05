#pragma once

#include <enchantum/enchantum.hpp>
#include <print>
#include <string>
#include <variant>

#include "core/gunzip.hpp"
#include "core/mapped_file.hpp"
#include "pb/wire.hpp"

namespace cli {

enum struct CliError {
    MissingCommand,
    UnknownCommand,
    MissingArguments,
    TooManyArguments,
    UnknownOption,
    FileWriteError,
    FileRenameError,
    FileAlreadyExists,
    SameFileError,
    JsonSerializationError,
};

using ErrorVariant = std::variant<CliError, core::MmapError, core::gunzip::Error, pb::Error>;

struct AppError {
    ErrorVariant code;
    std::string context{};
};

inline auto report_error(const AppError& app_error) -> int {
    std::visit(
        [&app_error](const auto& err) {
            using E = std::decay_t<decltype(err)>;
            if (app_error.context.empty()) {
                std::println(stderr,
                             "tachidoku: error [{}]: {}",
                             enchantum::raw_type_name<E>,
                             enchantum::to_string(err));
            } else {
                std::println(stderr,
                             "tachidoku: error [{}]: {} ({})",
                             enchantum::raw_type_name<E>,
                             enchantum::to_string(err),
                             app_error.context);
            }
        },
        app_error.code);
    return 1;
}

} // namespace cli
