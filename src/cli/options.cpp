#include "cli/options.hpp"

#include <array>
#include <span>
#include <string_view>

namespace cli {

using namespace std::literals::string_view_literals;

namespace {

[[nodiscard]] auto parse_convert(std::span<const std::string_view> args)
    -> std::expected<Command, AppError> {
    ConvertCommand cmd{};
    std::array<std::string_view, 2> positionals{};
    std::size_t positional_count = 0;

    for (const auto arg : args) {
        if (arg == "-h"sv || arg == "--help"sv) {
            return HelpCommand{.topic = "convert"};
        }
        if (arg == "--skip-unmapped"sv) {
            cmd.skip_unmapped = true;
        } else if (arg == "--no-infer"sv) {
            cmd.no_infer = true;
        } else if (arg == "-f"sv || arg == "--force"sv) {
            cmd.force = true;
        } else if (arg.starts_with('-')) {
            return std::unexpected{AppError{CliError::UnknownOption, std::string{arg}}};
        } else {
            if (positional_count < 2) {
                positionals[positional_count] = arg;
            }
            ++positional_count;
        }
    }

    if (positional_count < 2) {
        return std::unexpected{
            AppError{CliError::MissingArguments, "expected <input.tachibk> and <output.aib>"}};
    }
    if (positional_count > 2) {
        return std::unexpected{
            AppError{CliError::TooManyArguments, "unexpected additional arguments"}};
    }

    cmd.input_path = positionals[0];
    cmd.output_path = positionals[1];
    return cmd;
}

[[nodiscard]] auto parse_dump(std::span<const std::string_view> args)
    -> std::expected<Command, AppError> {
    DumpCommand cmd{};
    std::string_view positional{};
    std::size_t positional_count = 0;

    for (const auto arg : args) {
        if (arg == "-h"sv || arg == "--help"sv) {
            return HelpCommand{.topic = "dump"};
        }
        if (arg.starts_with('-')) {
            return std::unexpected{AppError{CliError::UnknownOption, std::string{arg}}};
        }
        if (positional_count == 0) {
            positional = arg;
        }
        ++positional_count;
    }

    if (positional_count == 0) {
        return std::unexpected{AppError{CliError::MissingArguments, "expected <input.tachibk>"}};
    }
    if (positional_count > 1) {
        return std::unexpected{
            AppError{CliError::TooManyArguments, "unexpected additional arguments"}};
    }

    cmd.input_path = positional;
    return cmd;
}

} // namespace

[[nodiscard]] auto parse_command(int argc, char* argv[]) -> std::expected<Command, AppError> {
    if (argc <= 1) {
        return HelpCommand{.topic = std::nullopt};
    }

    const std::size_t count = static_cast<std::size_t>(argc - 1);
    std::vector<std::string_view> tokens;
    tokens.reserve(count);
    for (std::size_t i = 1; i < static_cast<std::size_t>(argc); ++i) {
        tokens.emplace_back(argv[i]);
    }

    const auto command_name = tokens.front();

    if (command_name == "-h"sv || command_name == "--help"sv || command_name == "help"sv) {
        if (tokens.size() > 1) {
            return HelpCommand{.topic = std::string{tokens[1]}};
        }
        return HelpCommand{.topic = std::nullopt};
    }

    if (command_name == "-v"sv || command_name == "--version"sv || command_name == "version"sv) {
        return VersionCommand{};
    }

    const std::span<const std::string_view> remaining{tokens.data() + 1, tokens.size() - 1};

    if (command_name == "convert"sv) {
        return parse_convert(remaining);
    }
    if (command_name == "dump"sv) {
        return parse_dump(remaining);
    }

    return std::unexpected{AppError{CliError::UnknownCommand, std::string{command_name}}};
}

} // namespace cli
