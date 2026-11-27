#pragma once

#include <expected>
#include <span>
#include <string>
#include <vector>

#include "formats/aidoku/backup.hpp"
#include "ir/model.hpp"
#include "pb/wire.hpp"
#include "transform/normalize.hpp"

namespace pipeline {

struct ConvertOptions {
    bool skip_unmapped_sources = false;
    std::string unmapped_source_id = "unmapped";
    bool infer_viewer_and_nsfw = true;
    std::optional<std::int64_t> backup_date = std::nullopt;
};

struct ConvertResult {
    aidoku::Backup backup;
    transform::NormalizeReport normalize_report;
    std::vector<ir::Issue> issues;
};

[[nodiscard]] auto convert_mihon_to_aidoku(std::span<const std::byte> decompressed_input,
                                           const ConvertOptions& options = {})
    -> std::expected<ConvertResult, pb::Error>;

} // namespace pipeline
