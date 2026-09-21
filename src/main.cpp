#include "mapped_file.hpp"
#include <cctype>
#include <expected>
#include <print>
#include <span>
#include <string_view>

using namespace std::literals;

enum class CliError {
    Help,
    MissingArguments,
    TooManyArguments,
};

[[nodiscard]] constexpr auto parse_args(int argc, char *argv[])
    -> std::expected<std::tuple<std::string_view, std::string_view>, CliError> {
    if (argc <= 1) {
        return std::unexpected(CliError::Help);
    }

    const auto args = std::span{argv + 1, static_cast<std::size_t>(argc - 1)};

    for (const std::string_view arg : args) {
        if (arg == "-h"sv || arg == "--help"sv) {
            return std::unexpected(CliError::Help);
        }
    }

    if (args.size() < 2) {
        return std::unexpected{CliError::MissingArguments};
    }
    if (args.size() > 2) {
        return std::unexpected{CliError::TooManyArguments};
    }

    return std::tuple{args[0], args[1]};
}

auto print_usage() -> void {
    const char *program_name{"./tachidoku"};
    std::println(stderr, "Usage: {} <input.tachibk> <ouput.aib>", program_name);
    std::println(stderr, "Options:");
    std::println(stderr, "  -h, --help    Show this help message");
}

auto main(int argc, char *argv[]) -> int {

    const auto result = parse_args(argc, argv);

    if (!result) {
        switch (result.error()) {
        case CliError::Help:
            print_usage();
            return 0;
        case CliError::MissingArguments:
            std::println(stderr, "Error: missing required positional arguments.\n");
            print_usage();
            return 1;
        case CliError::TooManyArguments:
            std::println(stderr, "Error: too many arguments supplied.\n");
            print_usage();
            return 1;
        }
    }
}
