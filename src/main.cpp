#include "cli/error.hpp"
#include "cli/options.hpp"
#include "cli/runner.hpp"

auto main(int argc, char* argv[]) -> int {
    return cli::parse_command(argc, argv)
        .and_then(cli::run_command)
        .transform_error(cli::report_error)
        .error_or(0);
}
