#pragma once

#include <vector>

#include "formats/aidoku/backup.hpp"
#include "ir/model.hpp"

namespace aidoku {

struct Result {
    Backup backup;
    std::vector<ir::Issue> issues;
};

[[nodiscard]] auto from_ir(ir::Library&& library) -> Result;
[[nodiscard]] auto from_ir(const ir::Library& library) -> Result;

} // namespace aidoku
