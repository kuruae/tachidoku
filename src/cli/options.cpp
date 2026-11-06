#include "cli/options.hpp"

#include <vector>

namespace cli {

using namespace std::literals::string_view_literals;

[[nodiscard]] auto get_options(int argc, char* argv[]) -> std::expected<Options, Error> {
    if (argc <= 1) {
        return std::unexpected{Error::Help};
    }

    const std::span args{argv + 1, static_cast<std::size_t>(argc - 1)};
    Options opt{};
    std::vector<std::string_view> io{};

    for (const auto raw_arg : args) {
        const std::string_view arg{raw_arg};
        if (arg == "-h"sv || arg == "--help"sv) {
            return std::unexpected{Error::Help};
        }

        if (arg == "-r"sv || arg == "--raw"sv) {
            opt.is_raw = true;
        } else if (arg == "--skip-unmapped"sv) {
            opt.skip_unmapped = true;
        } else if (arg.starts_with('-')) {
            return std::unexpected{Error::UnknownOption};
        } else {
            io.push_back(arg);
        }
    }

    if (opt.is_raw) {
        if (io.size() != 1) {
            return std::unexpected{io.empty() ? Error::MissingArguments : Error::TooManyArguments};
        }
        opt.input_path = io[0];
        opt.output_path = std::nullopt;
        return opt;
    }

    if (io.size() < 2) {
        return std::unexpected{Error::MissingArguments};
    }
    if (io.size() > 2) {
        return std::unexpected{Error::TooManyArguments};
    }

    opt.input_path = io[0];
    opt.output_path = io[1];
    return opt;
}

} // namespace cli
