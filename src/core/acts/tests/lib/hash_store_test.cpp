#include <includes.hpp>

#include <catch2/catch_test_macros.hpp>
#include <core/hashes/hash_store.hpp>
#include <core/hashes/hash_lookup.hpp>
#include <core/hashes/hash_names.hpp>
#include <core/hashes/raw_file_extractor.hpp>
#include <core/raw_file.hpp>
#include <tests/test_utils.hpp>

/*
 * The hash store is a global container, the tests use specific strings (prefixed with acts_test_) to not collide with
 * the other tests.
 */

namespace {
    // hash a string, a pointer to the Hash64 function can't be used (default values)
    uint64_t TestHashAsset(const char* name) { return hash::Hash64(name); }

    std::string ExtractToString(const char* type, uint64_t hash) {
        char buffer[0x100]{};
        core::hashes::Extract(type, hash, buffer, sizeof(buffer));
        return buffer;
    }
} // namespace

TEST_CASE("hash store: precomputed hashes", "[lib][hashstore]") {
    const char* str{ "acts_test_precomputed_value" };
    const uint64_t h{ hash::Hash64(str) };

    CHECK(core::hashes::ExtractPtr(h) == nullptr);

    const char* stored{ core::hashes::AddPrecomputed(h, str) };
    REQUIRE(stored != nullptr);
    CHECK(std::string{ stored } == str);
    // the string is cloned
    CHECK(stored != str);

    CHECK(core::hashes::ExtractPtr(h) == stored);

    // the first string is kept
    CHECK(core::hashes::AddPrecomputed(h, "acts_test_other_value") == stored);
    CHECK(core::hashes::ExtractPtr(h) == stored);

    // only 60 bits are used for the lookups
    CHECK(core::hashes::ExtractPtr(h | (0xFull << 60)) == stored);

    // the map contains the value
    CHECK(core::hashes::GetMap().contains(h & hash::MASK60));
}

TEST_CASE("hash store: precomputed hashes without clone", "[lib][hashstore]") {
    const char* str{ "acts_test_precomputed_literal" };
    const uint64_t h{ hash::Hash64(str) };

    CHECK(core::hashes::AddPrecomputed(h, str, false) == str);
    CHECK(core::hashes::ExtractPtr(h) == str);
}

TEST_CASE("hash store: extract", "[lib][hashstore]") {
    const char* str{ "acts_test_extract_value" };
    const uint64_t h{ hash::Hash64(str) };
    core::hashes::AddPrecomputed(h, str);

    char buffer[0x100]{};

    SECTION("known hash") {
        CHECK(core::hashes::Extract("hash", h, buffer, sizeof(buffer)));
        CHECK(std::string{ buffer } == str);
    }

    SECTION("unknown hash") {
        const uint64_t unknown{ hash::Hash64("acts_test_never_added") };
        CHECK_FALSE(core::hashes::Extract("hash", unknown, buffer, sizeof(buffer)));
        CHECK(std::string{ buffer } == std::format("hash_{:x}", unknown));

        // the type is the prefix
        CHECK_FALSE(core::hashes::Extract("var", unknown, buffer, sizeof(buffer)));
        CHECK(std::string{ buffer } == std::format("var_{:x}", unknown));
    }

    SECTION("zero") {
        std::strcpy(buffer, "not empty");
        CHECK(core::hashes::Extract("hash", 0, buffer, sizeof(buffer)));
        CHECK(buffer[0] == 0);
    }

    SECTION("small buffers are truncated") {
        char small[8]{};
        CHECK(core::hashes::Extract("hash", h, small, sizeof(small)));
        CHECK(std::string{ small } == "acts_te");
    }

    SECTION("temporary strings") {
        std::pair<bool, char*> known{ core::hashes::ExtractTmpPair("hash", h) };
        CHECK(known.first);
        CHECK(std::string{ known.second } == str);

        const uint64_t unknown{ hash::Hash64("acts_test_never_added") };
        std::pair<bool, char*> missing{ core::hashes::ExtractTmpPair("hash", unknown) };
        CHECK_FALSE(missing.first);
        CHECK(std::string{ missing.second } == std::format("hash_{:x}", unknown));

        // the temporary buffers are different for the successive calls
        char* a{ core::hashes::ExtractTmp("hash", h) };
        char* b{ core::hashes::ExtractTmp("hash", unknown) };
        CHECK(a != b);
        CHECK(std::string{ a } == str);
    }
}

TEST_CASE("hash store: add a string", "[lib][hashstore]") {
    const std::string str{ "acts_test_add_string" };

    CHECK(core::hashes::Add(str.c_str(), false, false, false, true));

    const char* byHash64{ core::hashes::ExtractPtr(hash::Hash64(str.c_str())) };
    REQUIRE(byHash64 != nullptr);
    CHECK(std::string{ byHash64 } == str);
    // the string is cloned
    CHECK(byHash64 != str.c_str());

    // the strings with only [a-zA-Z0-9_] can be 32 bits hashes
    const char* byT7{ core::hashes::ExtractPtr(hash::HashT7(str.c_str())) };
    REQUIRE(byT7 != nullptr);
    CHECK(std::string{ byT7 } == str);
    const char* byT89{ core::hashes::ExtractPtr(hash::HashT89Scr(str.c_str())) };
    REQUIRE(byT89 != nullptr);
    CHECK(std::string{ byT89 } == str);
}

TEST_CASE("hash store: add a string with the IW hashes", "[lib][hashstore]") {
    const std::string str{ "acts_test_add_iw_string" };

    CHECK(core::hashes::Add(str.c_str(), false, true, false, true));

    CHECK(std::string{ core::hashes::ExtractPtr(hash::Hash64(str.c_str())) } == str);
    CHECK(std::string{ core::hashes::ExtractPtr(hash::HashIWAsset(str.c_str())) } == str);
    CHECK(std::string{ core::hashes::ExtractPtr(hash::HashJupScr(str.c_str())) } == str);
    CHECK(std::string{ core::hashes::ExtractPtr(hash::HashIWDVar(str.c_str())) } == str);
    CHECK(std::string{ core::hashes::ExtractPtr(hash::HashT10Scr(str.c_str())) } == str);
    CHECK(std::string{ core::hashes::ExtractPtr(hash::HashT10ScrSP(str.c_str())) } == str);
    CHECK(std::string{ core::hashes::ExtractPtr(hash::HashT10OmnVar(str.c_str())) } == str);
}

TEST_CASE("hash store: strings which aren't 32 bits candidates", "[lib][hashstore]") {
    const std::string str{ "acts_test/add-path.with chars" };

    CHECK(core::hashes::Add(str.c_str(), false, false, false, true));

    CHECK(std::string{ core::hashes::ExtractPtr(hash::Hash64(str.c_str())) } == str);
    // not a candidate for the 32 bits hashes
    CHECK(core::hashes::ExtractPtr(hash::HashT7(str.c_str())) == nullptr);
    CHECK(core::hashes::ExtractPtr(hash::HashT89Scr(str.c_str())) == nullptr);
}

TEST_CASE("hash names store", "[lib][hashstore]") {
    core::hashes::names::NamesStore store{ TestHashAsset };

    const uint64_t first{ hash::Hash64("acts_test_name_first") };
    const uint64_t second{ hash::Hash64("acts_test_name_second") };
    const uint64_t other{ hash::Hash64("acts_test_name_other") };

    SECTION("empty store contains everything") {
        CHECK(store.Contains(first, false));
        CHECK(store.Contains(other, true));
    }

    SECTION("loaded names") {
        store.LoadConfig("acts_test_name_first,acts_test_name_second");

        CHECK(store.Contains(first, true));
        CHECK(store.Contains(second, false));
        CHECK_FALSE(store.Contains(other, true));

        // the names are added in the hash store
        const char* stored{ core::hashes::ExtractPtr(first) };
        REQUIRE(stored != nullptr);
        CHECK(std::string{ stored } == "acts_test_name_first");

        // a second is unreferenced
        CHECK_NOTHROW(store.WarnMissings());
    }

    SECTION("hash patterns") {
        store.LoadConfig("hash_1234,file_ff");
        CHECK(store.Contains(0x1234, false));
        CHECK(store.Contains(0xff, false));
        CHECK_FALSE(store.Contains(0x4321, false));
    }

    SECTION("loading a new config replaces the previous one") {
        store.LoadConfig("acts_test_name_first");
        CHECK_FALSE(store.Contains(second, false));

        store.LoadConfig("acts_test_name_second");
        CHECK_FALSE(store.Contains(first, false));
        CHECK(store.Contains(second, false));

        // an empty config removes the filter
        store.LoadConfig("");
        CHECK(store.Contains(first, false));
        store.LoadConfig(nullptr);
        CHECK(store.Contains(other, false));
    }
}

TEST_CASE("hash lookup: find the start value of a FNV1A hash", "[lib][hashstore]") {
    const uint64_t start{ 0x0123456789ABCDEFull };
    const uint64_t key{ hash::Hash64A("lookup", start, hash::IV_DEFAULT) };

    CHECK(core::hashes::lookup::LookupFNV1A64<64>("lookup", key) == start);

    // another iv
    const uint64_t keyIv{ hash::Hash64A("lookup", start, hash::IV_TYPE2) };
    CHECK(core::hashes::lookup::LookupFNV1A64<64>("lookup", keyIv, hash::IV_TYPE2) == start);
}

TEST_CASE("hash lookup: find the start value of a DJB2 hash", "[lib][hashstore]") {
    const uint32_t start{ 0x12345678 };
    const uint32_t key{ hash::HashDJB2("lookup", start, 33) };

    CHECK(core::hashes::lookup::LookupDJB2("lookup", key, 33) == start);
}

TEST_CASE("raw file extractor: hashes are replaced by their strings", "[lib][hashstore][rawfile]") {
    const uint64_t known{ hash::Hash64("acts_test_raw_known") };
    const uint64_t unknown{ hash::Hash64("acts_test_raw_unknown") };
    const uint64_t withBackslashes{ hash::Hash64("acts_test_raw_path") };

    core::hashes::AddPrecomputed(known, "acts_test_raw_known");
    core::hashes::AddPrecomputed(withBackslashes, "acts_test\\raw\\path");

    SECTION("known hash") {
        core::raw_file::RawFileWriter writer{};
        writer << "value: #\"" << core::raw_file::RFHash{ known } << "\"";
        std::vector<byte> data{ writer.Build() };

        CHECK(core::hashes::raw_file_extractor::ExtractRawFile(data) == "value: #\"acts_test_raw_known\"");
    }

    SECTION("unknown hash") {
        core::raw_file::RawFileWriter writer{};
        writer << "value: " << core::raw_file::RFHash{ unknown };
        std::vector<byte> data{ writer.Build() };

        CHECK(core::hashes::raw_file_extractor::ExtractRawFile(data) == std::format("value: hash_{:x}", unknown));
    }

    SECTION("escaped hash") {
        core::raw_file::RawFileWriter writer{};
        writer << core::raw_file::RFHash{ withBackslashes } << " " << core::raw_file::RFHashEsc{ withBackslashes };
        std::vector<byte> data{ writer.Build() };

        // the escaped hashes use / instead of \.
        CHECK(core::hashes::raw_file_extractor::ExtractRawFile(data) == "acts_test\\raw\\path acts_test/raw/path");
    }

    SECTION("write into a stream") {
        core::raw_file::RawFileWriter writer{};
        writer << "number " << 42 << " hash " << core::raw_file::RFHash{ known };
        std::vector<byte> data{ writer.Build() };

        std::ostringstream os{};
        core::hashes::raw_file_extractor::WriteRawFileInto(data, os);
        CHECK(os.str() == "number 42 hash acts_test_raw_known");
    }
}

TEST_CASE("raw file extractor: json writer", "[lib][hashstore][rawfile]") {
    acts_test::TempDir dir{ "raw_file_json_writer" };
    const std::filesystem::path out{ dir / "out.json" };

    core::hashes::raw_file_extractor::JsonWriter writer{ core::raw_file::json::JFF_INLINE };
    writer.BeginObject();
    writer.WriteFieldNameString("acts_field");
    writer.WriteValueString("acts_value");
    writer.EndObject();

    REQUIRE(writer.WriteToFile(out));

    std::string content{};
    REQUIRE(utils::ReadFile(out, content));
    CHECK(content.find("acts_field") != std::string::npos);
    CHECK(content.find("acts_value") != std::string::npos);
}
