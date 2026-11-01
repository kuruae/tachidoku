#pragma once

#include "formats/mihon/backup.hpp"
#include "ir/model.hpp"

namespace mihon {

[[nodiscard]] auto to_ir(mihon::Backup&& backup) -> ir::ConversionResults;

} // namespace mihon
