#pragma once

#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <variant>

#include "cli/error.hpp"

namespace cli {

struct ConvertCommand {
    std::filesystem::path input_path;
    std::filesystem::path output_path;
    bool skip_unmapped = false;
    bool no_infer = false;
    bool force = false;
};

struct DumpCommand {
    std::filesystem::path input_path;
};

struct HelpCommand {
    std::optional<std::string> topic;
};

struct VersionCommand {};

using Command = std::variant<ConvertCommand, DumpCommand, HelpCommand, VersionCommand>;

[[nodiscard]] auto parse_command(int argc, char* argv[]) -> std::expected<Command, AppError>;

} // namespace cli
