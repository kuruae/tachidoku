#pragma once

#include <expected>

#include "cli/error.hpp"
#include "cli/options.hpp"

namespace cli {

[[nodiscard]] auto run_command(const Command& command) -> std::expected<void, AppError>;

} // namespace cli
