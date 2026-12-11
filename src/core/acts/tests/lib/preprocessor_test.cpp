#include <includes.hpp>

#include <catch2/catch_test_macros.hpp>
#include <core/preprocessor.hpp>
#include <tests/test_utils.hpp>

namespace {
    using core::preprocessor::PreProcessorOption;

    struct PreProcMessage {
        core::logs::loglevel level;
        size_t line;
        std::string text;
    };

    // apply the preprocessor, the messages are stored in the vector
    bool Apply(PreProcessorOption& opt, std::string& str, std::vector<PreProcMessage>& messages) {
        return opt.ApplyPreProcessor(
            str,
            [&messages](core::logs::loglevel lvl, size_t line, const std::string& message) {
                messages.push_back(PreProcMessage{ lvl, line, message });
            }
        );
    }

    // replace all the consecutive spaces/new lines by one space and trim, the preprocessor replaces the removed
    // elements by spaces
    std::string Squash(const std::string& str) {
        std::string res{};
        bool space{ true };
        for (char c : str) {
            if (isspace((unsigned char)c)) {
                space = true;
                continue;
            }
            if (space && !res.empty()) {
                res.push_back(' ');
            }
            space = false;
            res.push_back(c);
        }
        return res;
    }

    size_t CountLines(const std::string& str) { return (size_t)std::count(str.begin(), str.end(), '\n'); }

    // preprocess a string with the defines and return the squashed result
    std::string ApplyProcessor(const std::string& source, const std::vector<std::string>& defines = {}) {
        PreProcessorOption opt{};
        for (const std::string& define : defines) {
            opt.AddDefine(define);
        }
        std::string str{ source };
        std::vector<PreProcMessage> messages{};
        REQUIRE(Apply(opt, str, messages));
        return Squash(str);
    }
} // namespace

TEST_CASE("preprocessor: defines replacement", "[lib][preprocessor]") {
    PreProcessorOption opt{};

    SECTION("smaller value, the layout is kept") {
        opt.AddDefine("FOO", "42");
        std::string str{ "x = FOO;" };
        std::vector<PreProcMessage> messages{};
        REQUIRE(Apply(opt, str, messages));
        CHECK(str == "x = 42 ;");
    }

    SECTION("bigger value") {
        opt.AddDefine("A", "LONGER");
        std::string str{ "x = A;" };
        std::vector<PreProcMessage> messages{};
        REQUIRE(Apply(opt, str, messages));
        CHECK(str == "x = LONGER;");
    }

    SECTION("only the full identifiers are replaced") {
        opt.AddDefine("FOO", "1");
        std::string str{ "FOOBAR _FOO FOO2 FOO" };
        std::vector<PreProcMessage> messages{};
        REQUIRE(Apply(opt, str, messages));
        CHECK(Squash(str) == "FOOBAR _FOO FOO2 1");
    }

    SECTION("remove a define") {
        opt.AddDefine("FOO", "1");
        opt.RemoveDefine("FOO");
        opt.RemoveDefine(std::string{ "NOT_DEFINED" });
        std::string str{ "FOO" };
        std::vector<PreProcMessage> messages{};
        REQUIRE(Apply(opt, str, messages));
        CHECK(str == "FOO");
    }
}

TEST_CASE("preprocessor: #define directive", "[lib][preprocessor]") {
    PreProcessorOption opt{};
    std::string str{ "#define MY 5\nx = MY;" };
    std::vector<PreProcMessage> messages{};
    REQUIRE(Apply(opt, str, messages));

    CHECK(opt.defines.contains("MY"));
    // the directive is removed
    CHECK(Squash(str) == "x = 5;");
    // new lines are kept
    CHECK(CountLines(str) == 1);
}

TEST_CASE("preprocessor: #define as a language element", "[lib][preprocessor]") {
    PreProcessorOption opt{};
    opt.noDefineExpr = true;
    std::string str{ "#define MY 5\nx = MY;" };
    std::vector<PreProcMessage> messages{};
    REQUIRE(Apply(opt, str, messages));

    // the line isn't handled by the preprocessor
    CHECK_FALSE(opt.defines.contains("MY"));
    CHECK(str.starts_with("#define MY 5"));
}

TEST_CASE("preprocessor: define configs", "[lib][preprocessor]") {
    PreProcessorOption opt{};

    CHECK(opt.AddDefineConfig("A"));
    CHECK(opt.AddDefineConfig("B=1"));
    CHECK(opt.AddDefineConfig("C=hello world"));
    CHECK_FALSE(opt.AddDefineConfig(""));
    CHECK_FALSE(opt.AddDefineConfig("=value"));

    REQUIRE(opt.defines.contains("A"));
    CHECK(opt.defines["A"].empty());
    CHECK(opt.defines["B"] == "1");
    CHECK(opt.defines["C"] == "hello world");

    opt.AddDefineListConfig("");
    opt.AddDefineListConfig(nullptr);
    opt.AddDefineListConfig("D=4");
    CHECK(opt.defines["D"] == "4");
}

TEST_CASE("preprocessor: define list configs", "[lib][preprocessor]") {
    PreProcessorOption opt{};
    opt.AddDefineListConfig("A=1,B,C=3");

    CHECK(opt.defines.size() == 3);
    CHECK(opt.defines.contains("A"));
    CHECK(opt.defines.contains("B"));
    CHECK(opt.defines.contains("C"));
}

TEST_CASE("preprocessor: #ifdef, #ifndef and #else", "[lib][preprocessor]") {
    const std::string ifdef{ "#ifdef A\na_yes\n#else\na_no\n#endif" };
    CHECK(ApplyProcessor(ifdef, { "A" }) == "a_yes");
    CHECK(ApplyProcessor(ifdef) == "a_no");

    const std::string ifndef{ "#ifndef A\na_no\n#else\na_yes\n#endif" };
    CHECK(ApplyProcessor(ifndef, { "A" }) == "a_yes");
    CHECK(ApplyProcessor(ifndef) == "a_no");

    // no else
    const std::string noElse{ "start\n#ifdef A\ninside\n#endif\nend" };
    CHECK(ApplyProcessor(noElse, { "A" }) == "start inside end");
    CHECK(ApplyProcessor(noElse) == "start end");
}

TEST_CASE("preprocessor: nested #ifdef without #else", "[lib][preprocessor]") {
    const std::string source{ "#ifdef A\n#ifdef B\nab\n#endif\na\n#endif\nend" };
    CHECK(ApplyProcessor(source, { "A", "B" }) == "ab a end");
    CHECK(ApplyProcessor(source, { "A" }) == "a end");
    CHECK(ApplyProcessor(source, { "B" }) == "end");
    CHECK(ApplyProcessor(source) == "end");
}

TEST_CASE("preprocessor: nested #ifdef with #else", "[lib][preprocessor]") {
    const std::string source{ "#ifdef A\n#ifdef B\nab\n#else\na_only\n#endif\n#else\nnone\n#endif" };
    CHECK(ApplyProcessor(source, { "A", "B" }) == "ab");
    CHECK(ApplyProcessor(source, { "A" }) == "a_only");
    CHECK(ApplyProcessor(source, { "B" }) == "none");
    CHECK(ApplyProcessor(source) == "none");
}

TEST_CASE("preprocessor: removed lines are kept as blank lines", "[lib][preprocessor]") {
    PreProcessorOption opt{};
    std::string str{ "a\n#ifdef X\nb\n#endif\nc" };
    const size_t size{ str.size() };
    std::vector<PreProcMessage> messages{};
    REQUIRE(Apply(opt, str, messages));

    // the lines and the characters are at the same location (the error lines are correct for the next parsers)
    CHECK(str.size() == size);
    CHECK(CountLines(str) == 4);
    CHECK(str.starts_with("a\n"));
    CHECK(str.ends_with("\nc"));
    CHECK(Squash(str) == "a c");
}

TEST_CASE("preprocessor: comments", "[lib][preprocessor]") {
    PreProcessorOption opt{};
    std::string str{ "a // line comment\nb /* multi\nline */ c" };
    const size_t size{ str.size() };
    std::vector<PreProcMessage> messages{};
    REQUIRE(Apply(opt, str, messages));

    CHECK(Squash(str) == "a b c");
    CHECK(str.size() == size);
    CHECK(CountLines(str) == 2);
}

TEST_CASE("preprocessor: comment markers inside strings are ignored", "[lib][preprocessor]") {
    PreProcessorOption opt{};
    const std::string source{ "s = \"// not a comment\"; t = \"/* no */\"; u = \"a\\\"//b\";" };
    std::string str{ source };
    std::vector<PreProcMessage> messages{};
    REQUIRE(Apply(opt, str, messages));
    CHECK(str == source);
}

TEST_CASE("preprocessor: dev blocks as comments", "[lib][preprocessor]") {
    SECTION("disabled") {
        PreProcessorOption opt{};
        std::string str{ "a /# dev #/ b" };
        std::vector<PreProcMessage> messages{};
        REQUIRE(Apply(opt, str, messages));
        CHECK(str == "a /# dev #/ b");
    }
    SECTION("enabled") {
        PreProcessorOption opt{};
        opt.devBlockAsComment = true;
        std::string str{ "a /# dev #/ b" };
        std::vector<PreProcMessage> messages{};
        REQUIRE(Apply(opt, str, messages));
        CHECK(Squash(str) == "a b");
    }
    SECTION("enabled without end") {
        PreProcessorOption opt{};
        opt.devBlockAsComment = true;
        std::string str{ "a /# dev" };
        std::vector<PreProcMessage> messages{};
        CHECK_FALSE(Apply(opt, str, messages));
        REQUIRE(messages.size() == 1);
        CHECK(messages[0].level == core::logs::LVL_ERROR);
    }
}

TEST_CASE("preprocessor: #region", "[lib][preprocessor]") {
    CHECK(ApplyProcessor("#region my region\nx\n#endregion") == "x");
}

TEST_CASE("preprocessor: errors", "[lib][preprocessor]") {
    PreProcessorOption opt{};
    std::vector<PreProcMessage> messages{};

    SECTION("#error") {
        std::string str{ "a\n#error custom message\nb" };
        CHECK_FALSE(Apply(opt, str, messages));
        REQUIRE(messages.size() == 1);
        CHECK(messages[0].level == core::logs::LVL_ERROR);
        CHECK(messages[0].line == 2);
        CHECK(messages[0].text == "custom message");
    }

    SECTION("#warning isn't an error") {
        std::string str{ "a\n#warning be careful\nb" };
        CHECK(Apply(opt, str, messages));
        REQUIRE(messages.size() == 1);
        CHECK(messages[0].level == core::logs::LVL_WARNING);
        CHECK(messages[0].line == 2);
        CHECK(messages[0].text == "be careful");
    }

    SECTION("#endif without #ifdef") {
        std::string str{ "a\n#endif\n" };
        CHECK_FALSE(Apply(opt, str, messages));
        REQUIRE(messages.size() >= 1);
        CHECK(messages[0].line == 2);
    }

    SECTION("#else without #ifdef") {
        std::string str{ "#else\n" };
        CHECK_FALSE(Apply(opt, str, messages));
        CHECK(messages.size() >= 1);
    }

    SECTION("#else with parameters") {
        std::string str{ "#ifdef A\n#else extra\n#endif" };
        CHECK_FALSE(Apply(opt, str, messages));
        CHECK(messages.size() >= 1);
    }

    SECTION("missing #endif") {
        std::string str{ "#ifdef A\nx\n" };
        CHECK_FALSE(Apply(opt, str, messages));
        CHECK(messages.size() >= 1);
    }

    SECTION("#ifdef without a parameter") {
        std::string str{ "#ifdef\n#endif" };
        CHECK_FALSE(Apply(opt, str, messages));
        CHECK(messages.size() >= 1);
    }

    SECTION("#ifdef with more than one parameter") {
        std::string str{ "#ifdef A B\n#endif" };
        CHECK_FALSE(Apply(opt, str, messages));
        CHECK(messages.size() >= 1);
    }

    SECTION("#define without a parameter") {
        std::string str{ "#define\n" };
        CHECK_FALSE(Apply(opt, str, messages));
        CHECK(messages.size() >= 1);
    }

    SECTION("unterminated multiline comment") {
        std::string str{ "a /* never closed" };
        CHECK_FALSE(Apply(opt, str, messages));
        REQUIRE(messages.size() == 1);
        CHECK(messages[0].level == core::logs::LVL_ERROR);
    }
}

TEST_CASE("preprocessor: #insert", "[lib][preprocessor]") {
    acts_test::TempDir dir{ "preprocessor_insert" };
    PreProcessorOption opt{};
    opt.cwd = dir.Path();
    std::vector<PreProcMessage> messages{};

    SECTION("an inserted file can define values") {
        dir.Write("inc.gsh", "#define V 7\nfoo");
        std::string str{ "#insert inc.gsh;\nx = V;" };
        REQUIRE(Apply(opt, str, messages));
        CHECK(opt.defines.contains("V"));
        // the inserted text is kept (the defines are applied), and the inserted new lines are replaced by spaces
        CHECK(Squash(str) == "foo x = 7;");
        CHECK(CountLines(str) == 1);
    }

    SECTION("the inserted text is kept") {
        dir.Write("inc.gsh", "#constexpr C = 5;\n// a comment\n#define V 7\n");
        std::string str{ "#insert inc.gsh;\n#static_assert(C == V);" };
        REQUIRE(Apply(opt, str, messages));
        CHECK(Squash(str) == "#constexpr C = 5; #static_assert(C == 7);");
        CHECK(CountLines(str) == 1);
    }

    SECTION("the other search paths are used if the file isn't in the cwd") {
        dir.Write("other/inc.gsh", "#constexpr C = 5;");
        opt.insertSearchPaths.push_back(dir / "other");

        std::string str{ "#insert inc.gsh;" };
        REQUIRE(Apply(opt, str, messages));
        CHECK(Squash(str) == "#constexpr C = 5;");

        // the cwd is used first
        dir.Write("inc.gsh", "#constexpr D = 6;");
        str = "#insert inc.gsh;";
        REQUIRE(Apply(opt, str, messages));
        CHECK(Squash(str) == "#constexpr D = 6;");
    }

    SECTION("the file is read from a sub directory") {
        dir.Write("sub/inc.gsh", "inserted");
        std::string str{ "before #insert\nafter" };
        // not a directive (the line doesn't start with #insert)
        REQUIRE(Apply(opt, str, messages));
        CHECK(Squash(str) == "before #insert after");

        str = "#insert sub/inc.gsh;\nafter";
        REQUIRE(Apply(opt, str, messages));
        CHECK(Squash(str) == "inserted after");
    }

    SECTION("missing file") {
        std::string str{ "#insert missing.gsh;" };
        CHECK_FALSE(Apply(opt, str, messages));
        REQUIRE(messages.size() >= 1);
        CHECK(messages[0].level == core::logs::LVL_ERROR);
    }

    SECTION("cyclic inserts") {
        dir.Write("self.gsh", "#insert self.gsh;");
        std::string str{ "#insert self.gsh;" };
        CHECK_FALSE(Apply(opt, str, messages));
        CHECK(messages.size() >= 1);
    }

    SECTION("#insert without a parameter") {
        std::string str{ "#insert\n" };
        CHECK_FALSE(Apply(opt, str, messages));
        CHECK(messages.size() >= 1);
    }
}

TEST_CASE("preprocessor: string container", "[lib][preprocessor]") {
    acts_test::TempDir dir{ "preprocessor_container" };
    std::filesystem::path file1{ dir.Write("first.gsc", "a\nb") };
    std::filesystem::path file2{ dir.Write("second.gsc", "c") };
    std::filesystem::path missing{ dir / "missing.gsc" };

    core::preprocessor::StringContainer container{};

    REQUIRE(container.AppendFile(file1));
    REQUIRE(container.AppendFile(file2));

    // a new line is added at the end of each file
    CHECK(container.data == "a\nb\nc\n");
    REQUIRE(container.blocks.size() == 2);

    CHECK(container.blocks[0].start == 0);
    CHECK(container.blocks[0].startLine == 0);
    CHECK(container.blocks[0].sizeLine == 2);

    CHECK(container.blocks[1].start == 4);
    CHECK(container.blocks[1].startLine == 2);
    CHECK(container.blocks[1].sizeLine == 1);

    CHECK(container.currentLines == 3);

    CHECK(container.FindFile(0).filename == file1);
    CHECK(container.FindFile(1).filename == file1);
    CHECK(container.FindFile(2).filename == file2);
    // after the end, the last file is used
    CHECK(container.FindFile(100).filename == file2);

    SECTION("missing file") { CHECK_FALSE(container.AppendFile(missing)); }
}
