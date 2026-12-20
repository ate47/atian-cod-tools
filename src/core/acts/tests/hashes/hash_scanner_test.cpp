#include <includes.hpp>

#include <catch2/catch_test_macros.hpp>
#include <tools/hashes/hash_scanner.hpp>
#include <tools/tools.hpp>
#include <tests/test_utils.hpp>

namespace {
    namespace scanner = tool::hash::scanner;

    int RunSortFile(std::vector<const char*> args) {
        std::vector<const char*> argv{ "acts", "sort_file" };
        argv.insert(argv.end(), args.begin(), args.end());
        return tool::HandleCommand((int)argv.size(), argv.data());
    }

    std::string ReadAll(const std::filesystem::path& path) {
        std::ifstream is{ path, std::ios::binary };
        std::string content{ std::istreambuf_iterator<char>(is), std::istreambuf_iterator<char>() };
        // the tool may write CRLF line endings
        content.erase(std::remove(content.begin(), content.end(), '\r'), content.end());
        return content;
    }

    std::string HashLine(const char* str) {
        return std::format("{:x},{}\n", ::hash::Hash64A(str) & ::hash::MASK60, str);
    }
} // namespace

TEST_CASE("hash scanner: ReadVmHashes names", "[lib][hash]") {
    CHECK(scanner::ReadVmHashes("bo4") == scanner::HASH_BLACKOPS4);
    CHECK(scanner::ReadVmHashes("BO4") == scanner::HASH_BLACKOPS4);
    CHECK(scanner::ReadVmHashes("bo3") == scanner::HASH_BLACKOPS3);
    CHECK(scanner::ReadVmHashes("bo6scr") == scanner::HASH_SCR_T10);
    CHECK(scanner::ReadVmHashes("bo7scr") == scanner::HASH_SCR_T10);
    CHECK(scanner::ReadVmHashes("x64") == scanner::HASH_FNVA);
    CHECK(scanner::ReadVmHashes("x32") == scanner::HASH_FNVA32);
    CHECK(scanner::ReadVmHashes("all") == scanner::HASH_ALL);
    CHECK(scanner::ReadVmHashes("all32") == scanner::HASH_ALL32);
}

TEST_CASE("hash scanner: ReadVmHashes lists", "[lib][hash]") {
    CHECK(scanner::ReadVmHashes("bo4,djb2") == (scanner::HASH_BLACKOPS4 | scanner::HASH_DJB2));
    CHECK(scanner::ReadVmHashes("bo4,bo3,prime") == (scanner::HASH_FNVA | scanner::HASH_T7 | scanner::HASH_PRIME));
    // empty elements are ignored
    CHECK(scanner::ReadVmHashes(",bo4,,djb2,") == (scanner::HASH_BLACKOPS4 | scanner::HASH_DJB2));
    // unknown elements are ignored when another element is valid
    CHECK(scanner::ReadVmHashes("bo4,nope") == scanner::HASH_BLACKOPS4);
}

TEST_CASE("hash scanner: ReadVmHashes invalid", "[lib][hash]") {
    // fallback to all the hashes
    CHECK(scanner::ReadVmHashes("nope") == scanner::HASH_ALL);
    CHECK(scanner::ReadVmHashes("") == scanner::HASH_ALL);
    CHECK(scanner::ReadVmHashes(",,,") == scanner::HASH_ALL);
    // none gives nothing, so it falls back to all
    CHECK(scanner::ReadVmHashes("none") == scanner::HASH_ALL);
    CHECK(scanner::ReadVmHashes("none,bo4") == scanner::HASH_BLACKOPS4);
}

TEST_CASE("hash scanner: ValidateTestHashes", "[lib][hash]") {
    const char* str{ "hello_world" };
    uint64_t fnv{ ::hash::Hash64A(str) };

    CHECK(scanner::ValidateTestHashes(scanner::HASH_FNVA, str, fnv));
    CHECK_FALSE(scanner::ValidateTestHashes(scanner::HASH_FNVA, "other", fnv));
    // the algorithm must be enabled
    CHECK_FALSE(scanner::ValidateTestHashes(scanner::HASH_DJB2, str, fnv));
    CHECK_FALSE(scanner::ValidateTestHashes(0, str, fnv));
    // masks apply to both sides
    CHECK(scanner::ValidateTestHashes(scanner::HASH_FNVA, str, fnv, ::hash::MASK60));
    CHECK(scanner::ValidateTestHashes(scanner::HASH_FNVA, str, fnv | (0xFull << 60), ::hash::MASK60));
    CHECK_FALSE(scanner::ValidateTestHashes(scanner::HASH_FNVA, str, fnv ^ 1, ::hash::MASK60));

    // other algorithms
    CHECK(scanner::ValidateTestHashes(scanner::HASH_DJB2, str, ::hash::HashDJB2(str)));
    CHECK(scanner::ValidateTestHashes(scanner::HASH_FNVA32, str, ::hash::HashX32(str)));
    // any enabled algorithm can match
    CHECK(scanner::ValidateTestHashes(scanner::HASH_FNVA | scanner::HASH_DJB2, str, ::hash::HashDJB2(str)));
}

TEST_CASE("hash file: sort_file sorts, dedups and cleans", "[lib][hash]") {
    acts_test::TempDir dir{ "sort_file_sort" };
    std::string a{ HashLine("aaa") }, b{ HashLine("bbb") };
    uint64_t ha{ ::hash::Hash64A("aaa") & ::hash::MASK60 }, hb{ ::hash::Hash64A("bbb") & ::hash::MASK60 };
    if (ha > hb) {
        std::swap(a, b);
    }
    // b is the highest, written first, then a, then a duplicate of a
    std::filesystem::path csv{ dir.Write("hashes.csv", b + a + a) };

    REQUIRE(RunSortFile({ dir.Path().string().c_str(), "--validate" }) == tool::BASIC_ERROR);
    REQUIRE(ReadAll(csv) == b + a + a); // validate doesn't modify

    REQUIRE(RunSortFile({ dir.Path().string().c_str() }) == tool::OK);
    CHECK(ReadAll(csv) == a + b);

    CHECK(RunSortFile({ dir.Path().string().c_str(), "--validate" }) == tool::OK);
}

TEST_CASE("hash file: sort_file --hash-file removes unknown hashes", "[lib][hash]") {
    acts_test::TempDir dir{ "sort_file_hashfile" };
    std::string good{ HashLine("good_string") };
    std::string bad{ std::format("{:x},not_matching\n", (::hash::Hash64A("other") + 1) & ::hash::MASK60) };
    std::string both{ good + bad };
    uint64_t hg{ ::hash::Hash64A("good_string") & ::hash::MASK60 };
    uint64_t hbad{ (::hash::Hash64A("other") + 1) & ::hash::MASK60 };
    if (hg > hbad) {
        both = bad + good; // keep the file sorted so only the unknown entry is reported
    }

    dir.Write("a.csv", both);
    // one entry without extension and one with the full name
    dir.Write("b.csv", both);
    dir.Write("hashes.json", R"({"__comment__": "x", "a": "bo4", "b.csv": "bo4"})");
    std::string hashFile{ (dir / "hashes.json").string() };
    std::string dirStr{ dir.Path().string() };

    SECTION("validate fails") {
        CHECK(RunSortFile({ dirStr.c_str(), "--validate", "--hash-file", hashFile.c_str() }) == tool::BASIC_ERROR);
        CHECK(ReadAll(dir / "a.csv") == both);
    }
    SECTION("rewrite removes unknown") {
        CHECK(RunSortFile({ dirStr.c_str(), "--hash-file", hashFile.c_str(), "--max-errors", "1" }) == tool::OK);
        CHECK(ReadAll(dir / "a.csv") == good);
        CHECK(ReadAll(dir / "b.csv") == good);
        CHECK(RunSortFile({ dirStr.c_str(), "--validate", "--hash-file", hashFile.c_str() }) == tool::OK);
    }
}

TEST_CASE("hash file: sort_file --hash-file nested objects", "[lib][hash]") {
    acts_test::TempDir dir{ "sort_file_nested" };
    std::string bad{ "1234,not_matching\n" };
    dir.Write("sub/a.csv", bad);
    dir.Write("hashes.json", R"({"sub": {"a": "bo4"}})");
    std::string hashFile{ (dir / "hashes.json").string() };
    std::string subDir{ (dir.Path() / "sub").string() };

    CHECK(RunSortFile({ subDir.c_str(), "--validate", "--hash-file", hashFile.c_str() }) == tool::BASIC_ERROR);
}

TEST_CASE("hash file: sort_file missing entry in hash file", "[lib][hash]") {
    acts_test::TempDir dir{ "sort_file_missing" };
    std::string line{ HashLine("abc") };
    dir.Write("a.csv", line);
    dir.Write("hashes.json", R"({"other": "bo4"})");
    std::string hashFile{ (dir / "hashes.json").string() };
    std::string dirStr{ dir.Path().string() };

    // the file isn't in the hash file: error in validate mode, no check done
    CHECK(RunSortFile({ dirStr.c_str(), "--validate", "--hash-file", hashFile.c_str() }) == tool::BASIC_ERROR);
}
