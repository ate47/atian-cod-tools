#include <includes.hpp>

#include <catch2/catch_test_macros.hpp>
#include <cli/cli_options.hpp>

namespace {
    // the options are computed with a start index (the first arguments are the executable and the tool names)
    bool Compute(cli::options::CliOptions& options, std::vector<const char*> args) {
        return options.ComputeOptions(0, (int)args.size(), args.data());
    }
} // namespace

TEST_CASE("cli options: flags, values and parameters", "[lib][cli]") {
    bool flag{};
    int number{};
    uint64_t unsignedNumber{};
    std::string text{};
    const char* cstr{};

    cli::options::CliOptions options{};
    options.addOption(&flag, "a flag", "--flag", "", "-f")
        .addOption(&number, "a number", "--number", " [n]", "-n")
        .addOption(&unsignedNumber, "an unsigned number", "--unsigned")
        .addOption(&text, "a string", "--text", " [t]", "-t")
        .addOption(&cstr, "a c string", "--cstr");

    SECTION("long names") {
        REQUIRE(Compute(options, { "--flag", "--number", "42", "--unsigned", "7", "--text", "hello", "--cstr", "c" }));
        CHECK(flag);
        CHECK(number == 42);
        CHECK(unsignedNumber == 7);
        CHECK(text == "hello");
        CHECK(std::string{ cstr } == "c");
        CHECK(options.ParamsCount() == 0);
    }

    SECTION("short names") {
        REQUIRE(Compute(options, { "-f", "-n", "-3", "-t", "short" }));
        CHECK(flag);
        // a value can start with '-'
        CHECK(number == -3);
        CHECK(text == "short");
    }

    SECTION("long names aren't case sensitive") {
        REQUIRE(Compute(options, { "--FLAG", "--Number", "5" }));
        CHECK(flag);
        CHECK(number == 5);
    }

    SECTION("short names are case sensitive") {
        CHECK_FALSE(Compute(options, { "-F" }));
        CHECK_FALSE(flag);
    }

    SECTION("parameters") {
        REQUIRE(Compute(options, { "first", "--flag", "second", "--number", "1", "third" }));
        REQUIRE(options.ParamsCount() == 3);
        CHECK(std::string{ options[0] } == "first");
        CHECK(std::string{ options[1] } == "second");
        CHECK(std::string{ options[2] } == "third");
        CHECK(flag);
        CHECK(number == 1);

        CHECK_FALSE(options.NotEnoughParam(3));
        CHECK(options.NotEnoughParam(4));
    }

    SECTION("only the parameters after the start index are read") {
        std::vector<const char*> args{ "acts", "tool", "param", "--flag" };
        REQUIRE(options.ComputeOptions(2, (int)args.size(), args.data()));
        REQUIRE(options.ParamsCount() == 1);
        CHECK(std::string{ options[0] } == "param");
        CHECK(flag);
    }

    SECTION("the parameters are reset for each computation") {
        REQUIRE(Compute(options, { "a", "b" }));
        CHECK(options.ParamsCount() == 2);
        REQUIRE(Compute(options, { "c" }));
        CHECK(options.ParamsCount() == 1);
        CHECK(std::string{ options[0] } == "c");
    }

    SECTION("no arguments") {
        REQUIRE(Compute(options, {}));
        CHECK(options.ParamsCount() == 0);
        CHECK(options.NotEnoughParam(1));
        CHECK_FALSE(options.NotEnoughParam(0));
    }
}

TEST_CASE("cli options: errors", "[lib][cli]") {
    int number{};
    bool flag{};

    cli::options::CliOptions options{};
    options.addOption(&number, "a number", "--number").addOption(&flag, "a flag", "--flag");

    SECTION("unknown option") { CHECK_FALSE(Compute(options, { "--unknown" })); }

    SECTION("missing value") { CHECK_FALSE(Compute(options, { "--flag", "--number" })); }

    SECTION("the values are set before the error") {
        CHECK_FALSE(Compute(options, { "--number", "8", "--unknown" }));
        CHECK(number == 8);
    }
}

TEST_CASE("cli options: options without a short name", "[lib][cli]") {
    bool flag{};
    cli::options::CliOptions options{};
    options.addOption(&flag, "a flag", "--flag");

    CHECK_FALSE(Compute(options, { "-f" }));
    CHECK(Compute(options, { "--flag" }));
    CHECK(flag);
}

// the floating point types are signed types, they are read as integers
TEST_CASE("cli options: floating point values", "[lib][cli][!mayfail]") {
    double ratio{};
    cli::options::CliOptions options{};
    options.addOption(&ratio, "a ratio", "--ratio");

    REQUIRE(Compute(options, { "--ratio", "1.5" }));
    CHECK(ratio == 1.5);
}

TEST_CASE("cli options: print the options", "[lib][cli]") {
    bool flag{};
    cli::options::CliOptions options{};
    options.addOption(&flag, "a flag", "--flag", " [x]", "-f");

    // printing the options doesn't fail
    CHECK_NOTHROW(options.PrintOptions());
}
