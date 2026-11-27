#include "pipeline/convert.hpp"

#include <utility>

#include "formats/aidoku/from_ir.hpp"
#include "formats/mihon/backup.hpp"
#include "formats/mihon/to_ir.hpp"
#include "transform/normalize.hpp"

namespace pipeline {

[[nodiscard]] auto convert_mihon_to_aidoku(std::span<const std::byte> decompressed_input,
                                           const ConvertOptions& options)
    -> std::expected<ConvertResult, pb::Error> {
    auto parsed_backup = mihon::parse_backup(decompressed_input);
    if (!parsed_backup) {
        return std::unexpected{parsed_backup.error()};
    }

    auto ir_result = mihon::to_ir(std::move(*parsed_backup));
    if (options.backup_date) {
        ir_result.library.created_at = *options.backup_date;
    }

    const transform::NormalizeOptions norm_opts{
        .skip_unmapped_sources = options.skip_unmapped_sources,
        .unmapped_source_id = options.unmapped_source_id,
        .infer_viewer_and_nsfw = options.infer_viewer_and_nsfw,
    };

    auto normalize_report =
        transform::normalize_for_aidoku(ir_result.library, ir_result.issues, norm_opts);

    auto aidoku_backup = aidoku::from_ir(std::move(ir_result.library), ir_result.issues);

    return ConvertResult{
        .backup = std::move(aidoku_backup),
        .normalize_report = normalize_report,
        .issues = std::move(ir_result.issues),
    };
}

} // namespace pipeline
