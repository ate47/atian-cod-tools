#include <includes.hpp>

#include <catch2/catch_test_macros.hpp>
#include <utils/crc.hpp>
#include <deps/base64.hpp>

/*
 * CRC
 */

namespace {
    // the default table is the CRC-32C (Castagnoli) one
    uint32_t Crc32c(const std::string& str) {
        utils::crc::CRC32<> crc{};
        crc.Update(str.data(), str.size());
        return crc;
    }
} // namespace

TEST_CASE("crc: CRC-32C known vectors", "[lib][crc]") {
    // an empty buffer
    CHECK(Crc32c("") == 0);
    // https://reveng.sourceforge.io/crc-catalogue/17plus.htm#crc.cat.crc-32c
    CHECK(Crc32c("123456789") == 0xE3069283);
    CHECK(Crc32c("a") == 0xC1D04330);
}

TEST_CASE("crc: updates can be split", "[lib][crc]") {
    const std::string data{ "The quick brown fox jumps over the lazy dog" };

    utils::crc::CRC32<> split{};
    split.Update(data.data(), 10);
    split.Update(data.data() + 10, data.size() - 10);

    CHECK(static_cast<uint32_t>(split) == Crc32c(data));

    utils::crc::CRC32<> bytes{};
    for (char c : data) {
        bytes.Update(&c, 1);
    }
    CHECK(static_cast<uint32_t>(bytes) == Crc32c(data));
}

TEST_CASE("crc: typed updates", "[lib][crc]") {
    // the value is hashed with its bytes
    utils::crc::CRC32<> typed{};
    typed.Update<uint32_t>(0x04030201u);

    const std::string bytes{ "\x01\x02\x03\x04", 4 };
    CHECK(static_cast<uint32_t>(typed) == Crc32c(bytes));

    // the C strings are hashed with their \0
    utils::crc::CRC32<> str{};
    str.Update("abc");
    CHECK(static_cast<uint32_t>(str) == Crc32c(std::string{ "abc", 4 }));
}

TEST_CASE("crc: the current value can be read before the end", "[lib][crc]") {
    utils::crc::CRC32<> crc{};
    crc.Update("123", 3);
    uint32_t partial{ crc };
    crc.Update("456789", 6);

    CHECK(partial == Crc32c("123"));
    CHECK(static_cast<uint32_t>(crc) == 0xE3069283);
}

/*
 * Base64
 */

TEST_CASE("base64: RFC 4648 vectors", "[lib][base64]") {
    struct Base64Test {
        const char* plain;
        const char* encoded;
    };
    const Base64Test tests[]{
        { "", "" },
        { "f", "Zg==" },
        { "fo", "Zm8=" },
        { "foo", "Zm9v" },
        { "foob", "Zm9vYg==" },
        { "fooba", "Zm9vYmE=" },
        { "foobar", "Zm9vYmFy" },
    };

    for (const Base64Test& test : tests) {
        INFO("plain: " << test.plain);
        CHECK(base64_encode(std::string{ test.plain }) == test.encoded);
        CHECK(base64_decode(std::string{ test.encoded }) == test.plain);
    }
}

TEST_CASE("base64: binary data", "[lib][base64]") {
    std::string data{};
    for (int i = 0; i < 256; i++) {
        data.push_back((char)i);
    }

    const std::string encoded{ base64_encode(data) };
    CHECK(encoded.size() == 344);
    CHECK(base64_decode(encoded) == data);

    // from a pointer
    const unsigned char raw[]{ 0x00, 0xFF, 0x10 };
    const std::string rawEncoded{ base64_encode(raw, sizeof(raw)) };
    CHECK(rawEncoded == "AP8Q");
    CHECK(base64_decode(rawEncoded) == std::string{ "\x00\xFF\x10", 3 });
}

TEST_CASE("base64: url alphabet", "[lib][base64]") {
    // these bytes are encoded with the characters 62 and 63
    const unsigned char raw[]{ 0xFB, 0xFF, 0xBF };

    CHECK(base64_encode(raw, sizeof(raw), false) == "+/+/");
    CHECK(base64_encode(raw, sizeof(raw), true) == "-_-_");
}
