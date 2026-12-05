#include "cli/runner.hpp"

#include <chrono>
#include <filesystem>
#include <print>
#include <system_error>

#include "cli/output.hpp"
#include "core/gunzip.hpp"
#include "core/mapped_file.hpp"
#include "pb/dump.hpp"
#include "pb/wire.hpp"
#include "pipeline/convert.hpp"
#include "version.hpp"

namespace cli {

namespace {

[[nodiscard]] auto read_backup_file(const std::filesystem::path& path)
    -> std::expected<std::vector<std::byte>, AppError> {
    return core::MappedFile::open(path)
        .transform_error([&](core::MmapError err) { return AppError{err, path.string()}; })
        .and_then([&](const core::MappedFile& mapped) {
            return core::gunzip::decompress(mapped).transform_error(
                [&](core::gunzip::Error err) { return AppError{err, path.string()}; });
        });
}

[[nodiscard]] auto input_backup_timestamp(const std::filesystem::path& path) -> std::int64_t {
    std::error_code ec;
    const auto ftime = std::filesystem::last_write_time(path, ec);

    // can't use clock_cast because apparently it's not portable on macos?
    if (!ec) {
        const auto sys_time = std::chrono::system_clock::now() +
                              (ftime - std::filesystem::file_time_type::clock::now());
        return std::chrono::duration_cast<std::chrono::seconds>(sys_time.time_since_epoch())
            .count();
    }
    const auto now = std::chrono::system_clock::now();
    return std::chrono::duration_cast<std::chrono::seconds>(now.time_since_epoch()).count();
}

[[nodiscard]] auto run_convert(const ConvertCommand& cmd) -> std::expected<void, AppError> {
    std::error_code ec;
    const bool same_file =
        (cmd.input_path == cmd.output_path) ||
        (std::filesystem::equivalent(cmd.input_path, cmd.output_path, ec) && !ec);
    if (same_file) {
        return std::unexpected{AppError{
            CliError::SameFileError,
            std::format("input and output paths must be different: {}", cmd.input_path.string())}};
    }

    if (!cmd.force && std::filesystem::exists(cmd.output_path, ec) && !ec) {
        return std::unexpected{
            AppError{CliError::FileAlreadyExists,
                     std::format("output file already exists (use --force to overwrite): {}",
                                 cmd.output_path.string())}};
    }

    const auto backup_date = input_backup_timestamp(cmd.input_path);

    return read_backup_file(cmd.input_path)
        .and_then([&](const std::vector<std::byte>& decompressed) {
            const pipeline::ConvertOptions opts{
                .skip_unmapped_sources = cmd.skip_unmapped,
                .infer_viewer_and_nsfw = !cmd.no_infer,
                .backup_date = backup_date,
            };

            return pipeline::convert_mihon_to_aidoku(decompressed, opts)
                .transform_error(
                    [](pb::Error err) { return AppError{err, "Mihon protobuf backup parsing"}; });
        })
        .and_then([&](const pipeline::ConvertResult& result) {
            return write_backup_file(cmd.output_path, result.backup)
                .transform([&] { print_summary(result); })
                .transform_error(
                    [&](CliError err) { return AppError{err, cmd.output_path.string()}; });
        });
}

[[nodiscard]] auto run_dump(const DumpCommand& cmd) -> std::expected<void, AppError> {
    return read_backup_file(cmd.input_path)
        .and_then([](const std::vector<std::byte>& decompressed) -> std::expected<void, AppError> {
            auto byte_reader = pb::ByteReader{decompressed};
            auto dump_result = pb::dump(byte_reader);
            if (!dump_result.text.empty()) {
                std::print(stderr, "{}", dump_result.text);
            }
            if (!dump_result.status) {
                return std::unexpected{AppError{dump_result.status.error(), "Wire protobuf dump"}};
            }
            return {};
        });
}

[[nodiscard]] auto run_help(const HelpCommand& cmd) -> std::expected<void, AppError> {
    print_usage(cmd.topic);
    return {};
}

[[nodiscard]] auto run_version() -> std::expected<void, AppError> {
    std::println(stdout, "tachidoku {}", version::string);
    return {};
}

} // namespace

[[nodiscard]] auto run_command(const Command& command) -> std::expected<void, AppError> {
    return std::visit(
        [](const auto& cmd) -> std::expected<void, AppError> {
            using T = std::decay_t<decltype(cmd)>;
            if constexpr (std::is_same_v<T, ConvertCommand>) {
                return run_convert(cmd);
            } else if constexpr (std::is_same_v<T, DumpCommand>) {
                return run_dump(cmd);
            } else if constexpr (std::is_same_v<T, HelpCommand>) {
                return run_help(cmd);
            } else if constexpr (std::is_same_v<T, VersionCommand>) {
                return run_version();
            }
        },
        command);
}

} // namespace cli
