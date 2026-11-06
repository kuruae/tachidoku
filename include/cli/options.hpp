#pragma once

#include <expected>
#include <filesystem>
#include <optional>

#include "cli/error.hpp"

namespace cli {

struct Options {
    std::filesystem::path input_path;
    std::optional<std::filesystem::path> output_path;
    bool is_raw = false;
    bool skip_unmapped = false;
};

[[nodiscard]] auto get_options(int argc, char* argv[]) -> std::expected<Options, Error>;

} // namespace cli
