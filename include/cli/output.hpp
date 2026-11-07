#pragma once

#include <expected>
#include <filesystem>
#include <optional>
#include <string_view>

#include "cli/error.hpp"
#include "formats/aidoku/backup.hpp"
#include "pipeline/convert.hpp"

namespace cli {

auto print_usage(std::optional<std::string_view> topic = std::nullopt) -> void;

auto print_summary(const pipeline::ConvertResult& result) -> void;

[[nodiscard]] auto write_backup_file(const std::filesystem::path& path,
                                     const aidoku::Backup& backup) -> std::expected<void, CliError>;

} // namespace cli
