#pragma once

#include <vector>

#include "formats/aidoku/backup.hpp"
#include "ir/model.hpp"

namespace aidoku {

enum class MangaContentRating : std::int32_t {
    Safe = 0,
    Suggestive = 1,
    Nsfw = 2,
};

struct Result {
    Backup backup;
    std::vector<ir::Issue> issues;
};

[[nodiscard]] auto from_ir(ir::Library&& library) -> Result;
[[nodiscard]] auto from_ir(const ir::Library& library) -> Result;

[[nodiscard]] auto from_ir(ir::Library&& library, std::vector<ir::Issue>& issues) -> Backup;
[[nodiscard]] auto from_ir(const ir::Library& library, std::vector<ir::Issue>& issues) -> Backup;

} // namespace aidoku
