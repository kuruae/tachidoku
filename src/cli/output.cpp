#include "cli/output.hpp"

#include <atomic>
#include <format>
#include <glaze/glaze.hpp>
#include <print>
#include <unistd.h>

namespace cli {

using namespace std::literals::string_view_literals;

auto print_usage(std::optional<std::string_view> topic) -> void {
    if (topic == "convert"sv) {
        std::println(stderr, "Usage: tachidoku convert <input.tachibk> <output.aib> [options]");
        std::println(stderr, "\nOptions:");
        std::println(stderr, "  -h, --help           Show this help message");
        std::println(
            stderr,
            "      --skip-unmapped  Skip unmapped manga instead of assigning a placeholder value");
        std::println(stderr,
                     "      --no-infer       Disable automatic viewer mode and NSFW content rating "
                     "inference");
        std::println(stderr, "  -f, --force          Overwrite output file if it already exists");
        return;
    }

    if (topic == "dump"sv) {
        std::println(stderr, "Usage: tachidoku dump <input.tachibk>");
        std::println(stderr, "\nOptions:");
        std::println(stderr, "  -h, --help           Show this help message");
        return;
    }

    std::println(stderr, "tachidoku - convert Mihon / Tachiyomi backups to Aidoku backups\n");
    std::println(stderr, "Usage: tachidoku <command> [arguments] [options]\n");
    std::println(stderr, "Commands:");
    std::println(
        stderr, "  convert <input> <output>  Convert a .tachibk backup into an Aidoku .aib backup");
    std::println(stderr, "  dump <input>              Dump raw Protobuf wire structure to stderr");
    std::println(stderr,
                 "  help [command]            Show help for tachidoku or a specific command");
    std::println(stderr, "\nOptions:");
    std::println(stderr, "  -h, --help                Show this help message");
    std::println(stderr, "  -v, --version             Show version information");
}

auto print_summary(const pipeline::ConvertResult& result) -> void {
    const auto& report = result.normalize_report;
    const auto& backup = result.backup;

    std::println(stdout, "Conversion completed successfully:");
    std::println(stdout, "  Manga converted (mapped)   : {}", report.mapped_manga_count);
    if (report.unmapped_preserved_count > 0) {
        std::println(stdout, "  Manga preserved (unmapped) : {}", report.unmapped_preserved_count);
    }
    if (report.skipped_manga_count > 0) {
        std::println(stdout, "  Manga skipped (unmapped)   : {}", report.skipped_manga_count);
    }
    std::println(stdout, "  Total manga in backup      : {}", backup.manga.size());
    std::println(stdout, "  Total chapters             : {}", backup.chapters.size());
    std::println(stdout, "  Total history entries      : {}", backup.history.size());
    std::println(stdout, "  Total categories           : {}", backup.categories.size());
    std::println(stdout, "  Total sources              : {}", backup.sources.size());
    std::println(stdout, "  Total trackings            : {}", backup.track_items.size());

    if (!result.issues.empty()) {
        std::println(stderr, "\nWarnings / Issues encountered ({}):", result.issues.size());
        for (const auto& issue : result.issues) {
            std::println(stderr, "  [{}] {}", issue.context, issue.message);
        }
    }
}

[[nodiscard]] auto write_backup_file(const std::filesystem::path& path,
                                     const aidoku::Backup& backup)
    -> std::expected<void, CliError> {
    const auto parent_dir = path.parent_path().empty() ? std::filesystem::path{"."}
                                                       : path.parent_path();
    std::error_code ec;
    std::filesystem::create_directories(parent_dir, ec);
    if (ec) {
        return std::unexpected{CliError::FileWriteError};
    }

    static std::atomic<std::uint64_t> s_temp_counter{0};
    const auto tmp_path =
        parent_dir / std::format(".{}.tmp.{}.{}",
                                 path.filename().string(),
                                 ::getpid(),
                                 s_temp_counter.fetch_add(1, std::memory_order_relaxed));

    std::string scratch_buffer{};
    const auto error_ctx = glz::write_file_json(backup, tmp_path.string(), scratch_buffer);
    if (error_ctx) {
        std::filesystem::remove(tmp_path, ec);
        return std::unexpected{CliError::FileWriteError};
    }

    std::filesystem::rename(tmp_path, path, ec);
    if (ec) {
        std::filesystem::remove(tmp_path, ec);
        return std::unexpected{CliError::FileRenameError};
    }

    return {};
}

} // namespace cli
