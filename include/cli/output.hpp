#pragma once

#include <expected>
#include <filesystem>
#include <string_view>

#include "cli/convert.hpp"
#include "cli/error.hpp"
#include "formats/aidoku/backup.hpp"

namespace cli {

auto print_usage(std::string_view program_name = "./tachidoku") -> void;

auto print_summary(const ConvertResult& result) -> void;

[[nodiscard]] auto write_backup_file(const std::filesystem::path& path,
                                     const aidoku::Backup& backup) -> std::expected<void, Error>;

} // namespace cli
