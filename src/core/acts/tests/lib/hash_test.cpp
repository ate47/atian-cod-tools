#include <includes.hpp>

#include <catch2/catch_test_macros.hpp>
#include <utils/hash.hpp>

TEST_CASE("hash: FNV1a known vectors", "[lib][hash]") {
    // https://www.isthe.com/chongo/tech/comp/fnv/
    CHECK(hash::Hash64A("") == 0xcbf29ce484222325ull);
    CHECK(hash::Hash64A("a") == 0xaf63dc4c8601ec8cull);
    CHECK(hash::Hash64A("foobar") == 0x85944171f73967e8ull);

    // Hash64 is limited to 63 bits
    CHECK(hash::Hash64("a") == (0xaf63dc4c8601ec8cull & hash::MASK63));
    CHECK(hash::Hash64("foobar") == (0x85944171f73967e8ull & hash::MASK63));

    // aliases
    CHECK(hash::HashX64("foobar") == hash::Hash64A("foobar"));
    CHECK(hash::HashX63("foobar") == hash::Hash64("foobar"));

    // 32 bits version
    CHECK(hash::HashX32("a") == 0xe40c292cull);
    CHECK(hash::HashX32("foobar") == 0xbf9cf968ull);
}

TEST_CASE("hash: case and path separators are ignored", "[lib][hash]") {
    CHECK(hash::Hash64A("HELLO") == hash::Hash64A("hello"));
    CHECK(hash::Hash64("Hello/World") == hash::Hash64("hello/world"));
    CHECK(hash::Hash64("scripts\\shared\\util") == hash::Hash64("scripts/shared/util"));

    CHECK(hash::HashT7("TestName") == hash::HashT7("testname"));
    CHECK(hash::HashT89Scr("TestName") == hash::HashT89Scr("testname"));
    CHECK(hash::HashIWAsset("TestName") == hash::HashIWAsset("testname"));
    CHECK(hash::HashJupScr("TestName") == hash::HashJupScr("testname"));
    CHECK(hash::HashDJB2("AB") == hash::HashDJB2("ab"));
    CHECK(hash::HashPrime("AB") == hash::HashPrime("ab"));
}

TEST_CASE("hash: string overloads", "[lib][hash]") {
    const std::string str{ "some_value" };
    CHECK(hash::Hash64(str) == hash::Hash64("some_value"));
    CHECK(hash::Hash64A(L"some_value") == hash::Hash64A("some_value"));
    CHECK(hash::HashT89Scr(L"Some_Value") == hash::HashT89Scr("Some_Value"));
}

TEST_CASE("hash: literals", "[lib][hash]") {
    using namespace hash::literals;
    CHECK("abc"_x == hash::HashX64("abc"));
    CHECK("abc"_x32 == hash::HashX32("abc"));
}

TEST_CASE("hash: hash patterns", "[lib][hash]") {
    struct PatternTest {
        const char* str;
        uint64_t value;
    };
    const PatternTest tests[]{
        { "var_1f", 0x1f },
        { "event_ABC", 0xabc },
        { "function_10", 0x10 },
        { "namespace_ff", 0xff },
        { "script_1", 0x1 },
        { "hash_deadbeef", 0xdeadbeef },
        { "file_20", 0x20 },
        { "hash_ffffffffffffffff", 0xffffffffffffffffull },
        // the empty string is a pattern for 0
        { "", 0 },
    };

    for (const PatternTest& test : tests) {
        INFO("pattern '" << test.str << "'");
        uint64_t out{ 0xdead };
        CHECK(hash::TryHashPattern(test.str, out));
        CHECK(out == test.value);
        CHECK(hash::HashPattern(test.str) == test.value);
        CHECK(hash::Hash64Pattern(test.str) == test.value);
    }

    SECTION("not patterns") {
        const char* notPatterns[]{ "var", "variable_1", "VAR_1", "test", "hash", "_hash_1", "namespace" };
        for (const char* str : notPatterns) {
            INFO("string '" << str << "'");
            uint64_t out{};
            CHECK_FALSE(hash::TryHashPattern(str, out));
            CHECK(hash::HashPattern(str) == 0);
            // not a pattern, the string is hashed
            CHECK(hash::Hash64Pattern(str) == hash::Hash64(str));
        }
    }

    SECTION("wide strings") {
        uint64_t out{};
        CHECK(hash::TryHashPattern(L"hash_ff", out));
        CHECK(out == 0xff);
        CHECK_FALSE(hash::TryHashPattern(L"test", out));
        CHECK(hash::HashPattern(L"var_10") == 0x10);
    }
}

TEST_CASE("hash: 32 bits algorithms are composed of a pre and a post step", "[lib][hash]") {
    CHECK(hash::HashT7("test") == hash::HashT7Post(hash::HashT7Pre("test")));
    CHECK(hash::HashT89Scr("test") == hash::HashT89ScrPost(hash::HashT89ScrPre("test")));
    CHECK(hash::HashT10ScrSP("test") == hash::HashT10ScrSPPost(hash::HashT10ScrSPPre("test")));
}

TEST_CASE("hash: simple algorithms", "[lib][hash]") {
    // 33 * 5381 + 'a'
    CHECK(hash::HashPrime("a") == 177670);
    // 33 * 177670 + 'b'
    CHECK(hash::HashPrime("ab") == 5863208);

    CHECK(hash::HashDJB2("") == 0);
    CHECK(hash::HashDJB2("a") == 97);
    // (33 * 97) ^ 'b'
    CHECK(hash::HashDJB2("ab") == 3299);

    CHECK(hash::HashKVP("") == 0);
    CHECK(hash::HashKVP("a") == 11548);
}

TEST_CASE("hash: game algorithms are different and stable", "[lib][hash]") {
    const char* name{ "my_test_name" };

    // all the algorithms should give different values for the same string (Hash64 isn't tested, it is the same value as
    // Hash64A without the 64th bit)
    std::vector<uint64_t> values{
        hash::Hash64A(name),      hash::HashX32(name),       hash::HashT7(name),     hash::HashT89Scr(name),
        hash::HashIWAsset(name),  hash::HashJupScr(name),    hash::HashIWDVar(name), hash::HashT10Scr(name),
        hash::HashT10ScrSP(name), hash::HashT10OmnVar(name),
    };

    for (size_t i = 0; i < values.size(); i++) {
        CHECK(values[i] != 0);
        for (size_t j = i + 1; j < values.size(); j++) {
            INFO("algorithms " << i << " and " << j);
            CHECK(values[i] != values[j]);
        }
    }

    // stable
    CHECK(hash::HashT10Scr(name) == hash::HashT10Scr(name));
    // a start value changes the result
    CHECK(hash::HashJupScr(name, 1) != hash::HashJupScr(name));
    CHECK(hash::HashIWDVar(name, 1) != hash::HashIWDVar(name));
}

TEST_CASE("hash: secure hashes of an empty string are 0", "[lib][hash]") {
    CHECK(hash::HashIWDVar("") == 0);
    CHECK(hash::HashT10Scr("") == 0);
    CHECK(hash::HashT10OmnVar("") == 0);
    CHECK(hash::HashSecure("pattern", 1, nullptr, hash::IV_TYPE2) == 0);
}
