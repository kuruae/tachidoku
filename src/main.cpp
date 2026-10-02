#include <enchantum/enchantum.hpp>
#include <expected>
#include <print>
#include <span>
#include <string_view>

#include "debug_utils.hpp"
#include "gunzip.hpp"
#include "mapped_file.hpp"
#include "pb_wire.hpp"

using namespace std::literals;

enum struct CliError {
    Help,
    Raw,
    MissingArguments,
    TooManyArguments,
};

template <typename E>
    requires std::is_enum_v<E>
constexpr auto report_error(E error) noexcept -> int {
    std::println(stderr, "error: {}", enchantum::to_string(error));
    return 1;
}

[[nodiscard]] constexpr auto parse_args(int argc, char* argv[])
    -> std::expected<std::tuple<std::string_view, std::string_view>, CliError> {
    if (argc <= 1) {
        return std::unexpected{CliError::Help};
    }

    const auto args = std::span{argv + 1, static_cast<std::size_t>(argc - 1)};

    if (args.at(0) == "-h"sv || args.at(0) == "--help"sv) {
        return std::unexpected{CliError::Help};
    }
    if (args.at(0) == "-r"sv || args.at(0) == "--raw"sv) {
        return std::unexpected{CliError::Raw};
    }

    if (args.size() < 2) {
        return std::unexpected{CliError::MissingArguments};
    }
    if (args.size() > 2) {
        return std::unexpected{CliError::TooManyArguments};
    }

    return std::tuple{args[0], args[1]};
}

constexpr auto print_usage() -> void {
    const char* program_name{"./tachidoku"};
    std::println(stderr, "Usage: {} <input.tachibk> <ouput.aib>", program_name);
    std::println(stderr, "Options:");
    std::println(stderr, "  -h, --help    Show this help message");
    std::println(stderr, "  -r, --raw     ");
}

auto main(int argc, char* argv[]) -> int {
    const auto parsing_result = parse_args(argc, argv);
    if (!parsing_result) {
        switch (parsing_result.error()) {
            case CliError::Help:
                print_usage();
                return 0;
            default:
                report_error(parsing_result.error());
                print_usage();
                return 1;
        }
    }

    const auto [input_path, output_path] = *parsing_result;

    auto mapped_input = MappedFile::open(input_path);
    if (!mapped_input) {
        return report_error(mapped_input.error());
    }

    auto decompressed_file = gunzip::decompress(*mapped_input);
    if (!decompressed_file) {
        return report_error(decompressed_file.error());
    }

    auto byte_reader = pb::ByteReader{*decompressed_file};

    pb::dump(byte_reader);

    // dump_data("backup.pb", *decompressed_file);
}
