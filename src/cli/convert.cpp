#include "cli/convert.hpp"

#include <utility>

#include "formats/aidoku/from_ir.hpp"
#include "formats/mihon/backup.hpp"
#include "formats/mihon/to_ir.hpp"
#include "transform/normalize.hpp"

namespace cli {

[[nodiscard]] auto convert_mihon_to_aidoku(std::span<const std::byte> decompressed_input,
                                           const Options& options)
    -> std::expected<ConvertResult, pb::Error> {
    auto parsed_backup = mihon::parse_backup(decompressed_input);
    if (!parsed_backup) {
        return std::unexpected{parsed_backup.error()};
    }

    auto ir_result = mihon::to_ir(std::move(*parsed_backup));

    const transform::NormalizeOptions norm_opts{
        .skip_unmapped_sources = options.skip_unmapped,
        .unmapped_source_id = "mihon",
        .infer_viewer_and_nsfw = true,
    };

    auto normalize_report =
        transform::normalize_for_aidoku(ir_result.library, ir_result.issues, norm_opts);

    auto aidoku_result = aidoku::from_ir(std::move(ir_result.library));
    for (auto& issue : aidoku_result.issues) {
        ir_result.issues.push_back(std::move(issue));
    }

    return ConvertResult{
        .backup = std::move(aidoku_result.backup),
        .normalize_report = normalize_report,
        .issues = std::move(ir_result.issues),
    };
}

} // namespace cli
