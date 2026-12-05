#include <filesystem>
#include <fstream>
#include <print>
#include <span>
#include <string>
#include <vector>

#include "cli/error.hpp"
#include "cli/options.hpp"
#include "cli/output.hpp"
#include "cli/runner.hpp"
#include "formats/aidoku/backup.hpp"
#include "test_helpers.hpp"

namespace {

void test_cli_parsing() {
    // Basic convert
    {
        const char* argv[] = {"tachidoku", "convert", "input.tachibk", "output.aib"};
        auto cmd = cli::parse_command(4, const_cast<char**>(argv));
        REQUIRE(cmd.has_value());
        REQUIRE(std::holds_alternative<cli::ConvertCommand>(*cmd));
        const auto& c = std::get<cli::ConvertCommand>(*cmd);
        CHECK_EQ(c.input_path.string(), "input.tachibk");
        CHECK_EQ(c.output_path.string(), "output.aib");
        CHECK_EQ(c.skip_unmapped, false);
        CHECK_EQ(c.no_infer, false);
    }

    // Flags: --skip-unmapped and --no-infer
    {
        const char* argv[] = {
            "tachidoku", "convert", "in.tachibk", "out.aib", "--skip-unmapped", "--no-infer"};
        auto cmd = cli::parse_command(6, const_cast<char**>(argv));
        REQUIRE(cmd.has_value());
        REQUIRE(std::holds_alternative<cli::ConvertCommand>(*cmd));
        const auto& c = std::get<cli::ConvertCommand>(*cmd);
        CHECK_EQ(c.skip_unmapped, true);
        CHECK_EQ(c.no_infer, true);
    }

    // Missing positional argument
    {
        const char* argv[] = {"tachidoku", "convert", "only_one.tachibk"};
        auto cmd = cli::parse_command(3, const_cast<char**>(argv));
        REQUIRE(!cmd.has_value());
        CHECK(std::holds_alternative<cli::CliError>(cmd.error().code));
        CHECK(std::get<cli::CliError>(cmd.error().code) == cli::CliError::MissingArguments);
    }

    // Too many positional arguments
    {
        const char* argv[] = {"tachidoku", "convert", "one", "two", "three"};
        auto cmd = cli::parse_command(5, const_cast<char**>(argv));
        REQUIRE(!cmd.has_value());
        CHECK(std::holds_alternative<cli::CliError>(cmd.error().code));
        CHECK(std::get<cli::CliError>(cmd.error().code) == cli::CliError::TooManyArguments);
    }

    // Unknown option
    {
        const char* argv[] = {"tachidoku", "convert", "in", "out", "--unknown-flag"};
        auto cmd = cli::parse_command(5, const_cast<char**>(argv));
        REQUIRE(!cmd.has_value());
        CHECK(std::holds_alternative<cli::CliError>(cmd.error().code));
        CHECK(std::get<cli::CliError>(cmd.error().code) == cli::CliError::UnknownOption);
    }

    // Help command
    {
        const char* argv[] = {"tachidoku", "convert", "--help"};
        auto cmd = cli::parse_command(3, const_cast<char**>(argv));
        REQUIRE(cmd.has_value());
        REQUIRE(std::holds_alternative<cli::HelpCommand>(*cmd));
        CHECK_EQ(std::get<cli::HelpCommand>(*cmd).topic.value_or(""), "convert");
    }

    // Version command
    {
        const char* argv[] = {"tachidoku", "--version"};
        auto cmd = cli::parse_command(2, const_cast<char**>(argv));
        REQUIRE(cmd.has_value());
        REQUIRE(std::holds_alternative<cli::VersionCommand>(*cmd));
    }
    {
        const char* argv[] = {"tachidoku", "-v"};
        auto cmd = cli::parse_command(2, const_cast<char**>(argv));
        REQUIRE(cmd.has_value());
        REQUIRE(std::holds_alternative<cli::VersionCommand>(*cmd));
    }

    // Force flag
    {
        const char* argv[] = {"tachidoku", "convert", "in.tachibk", "out.aib", "--force"};
        auto cmd = cli::parse_command(5, const_cast<char**>(argv));
        REQUIRE(cmd.has_value());
        REQUIRE(std::holds_alternative<cli::ConvertCommand>(*cmd));
        CHECK(std::get<cli::ConvertCommand>(*cmd).force == true);
    }
    {
        const char* argv[] = {"tachidoku", "convert", "in.tachibk", "out.aib", "-f"};
        auto cmd = cli::parse_command(5, const_cast<char**>(argv));
        REQUIRE(cmd.has_value());
        REQUIRE(std::holds_alternative<cli::ConvertCommand>(*cmd));
        CHECK(std::get<cli::ConvertCommand>(*cmd).force == true);
    }
    {
        const char* argv[] = {"tachidoku", "version"};
        auto cmd = cli::parse_command(2, const_cast<char**>(argv));
        REQUIRE(cmd.has_value());
        REQUIRE(std::holds_alternative<cli::VersionCommand>(*cmd));
    }

    // Dump command
    {
        const char* argv[] = {"tachidoku", "dump", "input.tachibk"};
        auto cmd = cli::parse_command(3, const_cast<char**>(argv));
        REQUIRE(cmd.has_value());
        REQUIRE(std::holds_alternative<cli::DumpCommand>(*cmd));
        CHECK_EQ(std::get<cli::DumpCommand>(*cmd).input_path.string(), "input.tachibk");
    }
}

void test_same_file_detection() {
    const std::filesystem::path test_file = "test_same_file.tmp";
    {
        std::ofstream ofs(test_file);
        ofs << "dummy";
    }

    cli::ConvertCommand cmd{
        .input_path = test_file,
        .output_path = test_file,
    };

    auto res = cli::run_command(cmd);
    REQUIRE(!res.has_value());
    CHECK(std::holds_alternative<cli::CliError>(res.error().code));
    CHECK(std::get<cli::CliError>(res.error().code) == cli::CliError::SameFileError);

    std::filesystem::remove(test_file);
}

void test_atomic_file_write() {
    const std::filesystem::path test_dir = "test_atomic_dir";
    const std::filesystem::path target_file = test_dir / "backup.aib";

    std::filesystem::remove_all(test_dir);

    aidoku::Backup backup{};
    backup.name = "Test Backup";
    backup.date = 123456789;

    auto res = cli::write_backup_file(target_file, backup);
    REQUIRE(res.has_value());
    CHECK(std::filesystem::exists(target_file));
    CHECK(std::filesystem::file_size(target_file) > 0);

    // Verify no leftover .tmp files
    for (const auto& entry : std::filesystem::directory_iterator(test_dir)) {
        CHECK(entry.path() == target_file);
    }

    std::filesystem::remove_all(test_dir);
}

} // namespace

int main() {
    test_cli_parsing();
    test_same_file_detection();
    test_atomic_file_write();

    if (test::exit_code() == 0) {
        std::println("All cli tests passed!");
    }
    return test::exit_code();
}
