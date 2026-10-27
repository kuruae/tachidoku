#include <enchantum/enchantum.hpp>
#include <expected>
#include <filesystem>
#include <optional>
#include <print>
#include <span>
#include <string_view>
#include <type_traits>

#include "core/debug_utils.hpp"
#include "core/gunzip.hpp"
#include "core/mapped_file.hpp"
#include "pb/dump.hpp"
#include "pb/wire.hpp"

using namespace std::literals::string_view_literals;
using namespace std::filesystem;

struct CliOptions {
    path input_path;
    std::optional<path> output_path;
    bool is_raw;
};

enum struct CliError {
    Help,
    MissingArguments,
    TooManyArguments,
};

template <typename E>
    requires std::is_enum_v<E>
constexpr auto report_error(E error) noexcept -> int {
    std::println(stderr,
                 "tachidoku: error [{}]: {}",
                 enchantum::raw_type_name<E>,
                 enchantum::to_string(error));
    return 1;
}

[[nodiscard]] constexpr auto parse_args(int argc, char* argv[])
    -> std::expected<CliOptions, CliError> {
    if (argc <= 1) {
        return std::unexpected{CliError::Help};
    }

    const auto args = std::span{argv + 1, static_cast<std::size_t>(argc - 1)};

    if (args[0] == "-h"sv || args[0] == "--help"sv) {
        return std::unexpected{CliError::Help};
    }

    const bool is_raw = (args[0] == "-r"sv || args[0] == "--raw"sv);

    if (args.size() < 2) {
        return std::unexpected{CliError::MissingArguments};
    }
    if (args.size() > 2) {
        return std::unexpected{CliError::TooManyArguments};
    }

    if (is_raw) {
        return CliOptions{
            .input_path = args[1],
            .output_path = std::nullopt,
            .is_raw = true,
        };
    }

    return CliOptions{
        .input_path = args[0],
        .output_path = args[1],
        .is_raw = false,
    };
}

constexpr auto print_usage() -> void {
    const char* program_name{"./tachidoku"};
    std::println(stderr, "Usage: {} <input.tachibk> <output.aib>", program_name);
    std::println(stderr, "       {} -r <input.tachibk>", program_name);
    std::println(stderr, "Options:");
    std::println(stderr, "  -h, --help    Show this help message");
    std::println(stderr, "  -r, --raw     Dump wire structure to stderr (no output argument)");
}

auto main(int argc, char* argv[]) -> int {
    auto options = parse_args(argc, argv);

    if (!options) {
        if (options.error() == CliError::Help) {
            print_usage();
            return 0;
        }

        report_error(options.error());
        print_usage();
        return 1;
    }

    auto mapped_input = MappedFile::open(options->input_path);
    if (!mapped_input) {
        return report_error(mapped_input.error());
    }

    auto decompressed_file = gunzip::decompress(*mapped_input);
    if (!decompressed_file) {
        return report_error(decompressed_file.error());
    }

    auto byte_reader = pb::ByteReader{*decompressed_file};
    auto dump_result = pb::dump(byte_reader);
    if (!dump_result) {
        return report_error(dump_result.error());
    }

    return 0;
}
