#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "ir/model.hpp"

namespace transform {

struct NormalizeOptions {
    bool skip_unmapped_sources = false;
    std::string unmapped_source_id = "unmapped";
    bool infer_viewer_and_nsfw = true;
};

struct NormalizeReport {
    std::size_t mapped_manga_count = 0;
    std::size_t unmapped_preserved_count = 0;
    std::size_t skipped_manga_count = 0;
};

auto normalize_for_aidoku(ir::Library& lib,
                          std::vector<ir::Issue>& issues,
                          const NormalizeOptions& options = {}) -> NormalizeReport;

} // namespace transform
