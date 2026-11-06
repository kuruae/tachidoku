#include "cli/convert.hpp"
#include "cli/error.hpp"
#include "cli/options.hpp"
#include "cli/output.hpp"
#include "core/gunzip.hpp"
#include "core/mapped_file.hpp"
#include "pb/dump.hpp"
#include "pb/wire.hpp"

auto main(int argc, char* argv[]) -> int {
    auto options = cli::get_options(argc, argv);
    if (!options) {
        if (options.error() == cli::Error::Help) {
            cli::print_usage();
            return 0;
        }

        cli::report_error(options.error());
        cli::print_usage();
        return 1;
    }

    auto mapped_input = core::MappedFile::open(options->input_path);
    if (!mapped_input) {
        return cli::report_error(mapped_input.error());
    }

    auto decompressed = core::gunzip::decompress(*mapped_input);
    if (!decompressed) {
        return cli::report_error(decompressed.error());
    }

    if (options->is_raw) {
        auto byte_reader = pb::ByteReader{*decompressed};
        auto dump_result = pb::dump(byte_reader);
        if (!dump_result) {
            return cli::report_error(dump_result.error());
        }
        return 0;
    }

    auto convert_result = cli::convert_mihon_to_aidoku(*decompressed, *options);
    if (!convert_result) {
        return cli::report_error(convert_result.error());
    }

    if (options->output_path) {
        auto write_result = cli::write_backup_file(*options->output_path, convert_result->backup);
        if (!write_result) {
            return cli::report_error(write_result.error());
        }
    }

    cli::print_summary(*convert_result);
    return 0;
}
