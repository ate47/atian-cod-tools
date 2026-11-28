#include <includes.hpp>

#include <catch2/catch_test_macros.hpp>
#include <utils/compress_utils.hpp>

namespace {
    namespace comp = utils::compress;
}

TEST_CASE("compress utils: algorithm names", "[lib][compress]") {
    CHECK(comp::GetConfigName("zlib") == comp::COMP_ZLIB);
    CHECK(comp::GetConfigName("zlib_hc") == (comp::COMP_ZLIB | comp::COMP_HIGH_COMPRESSION));
    CHECK(comp::GetConfigName("zlib_stored") == (comp::COMP_ZLIB | comp::COMP_STORED));
    CHECK(comp::GetConfigName("deflate") == comp::COMP_ZLIB_DEFLATE);

    comp::CompressionAlgorithm none{};
    CHECK(comp::GetCompressionName(none, nullptr) == nullptr);

    SECTION("all algorithms have a name") {
        for (size_t i = 1; i < comp::COMP_COUNT; i++) {
            comp::CompressionAlgorithm alg{ (comp::CompressionAlgorithm)i };
            INFO("algorithm #" << i);
            CHECK(comp::GetCompressionName(alg, nullptr) != nullptr);
        }
    }

    SECTION("name <-> algorithm") {
        struct TestCompressName {
            const char* name;
            comp::CompressionAlgorithm val;
        };
        const TestCompressName compressNames[]{
            { "zlib", comp::COMP_ZLIB },
            { "zlib_hc", comp::COMP_ZLIB | comp::COMP_HIGH_COMPRESSION },
            { "lz4_stored", comp::COMP_LZ4 | comp::COMP_STORED },
            { "oodle_leviathan_hc", comp::COMP_OODLE | comp::COMP_OODLE_TYPE_LEVIATHAN | comp::COMP_HIGH_COMPRESSION },
            { "none", comp::COMP_NONE },
        };

        for (const TestCompressName& test : compressNames) {
            INFO("name: " << test.name);
            CHECK(comp::GetConfigName(test.name) == test.val);
            CHECK(std::string_view{ comp::GetCompressionName(test.val) } == std::string_view{ test.name });
        }
    }
}

TEST_CASE("compress utils: zlib windows", "[lib][compress]") {
    // base windows
    CHECK(comp::GetZlibWindow(comp::COMP_ZLIB) == 15);
    CHECK(comp::GetZlibWindow(comp::COMP_ZLIB_DEFLATE) == -15);
    CHECK(comp::GetZlibWindow(comp::COMP_ZLIB_GZIP) == 31);

    // special windows
    CHECK(comp::GetZlibWindowedCompression(15) == comp::COMP_ZLIB);
    CHECK(comp::GetZlibWindowedCompression(-15) == comp::COMP_ZLIB_DEFLATE);
    CHECK(comp::GetZlibWindowedCompression(31) == comp::COMP_ZLIB_GZIP);

    // custom window bits
    for (int i = -31; i < 32; i++) {
        INFO("window bits " << i);
        comp::CompressionAlgorithm alg{ comp::GetZlibWindowedCompression(i) };
        int window{ comp::GetZlibWindow(alg) };

        if (i >= 8 && i <= 15) {
            CHECK(comp::GetCompressionType(alg) == comp::COMP_ZLIB);
        } else if (i >= -15 && i <= -8) {
            CHECK(comp::GetCompressionType(alg) == comp::COMP_ZLIB_DEFLATE);
        } else if (i >= 24 && i <= 31) {
            CHECK(comp::GetCompressionType(alg) == comp::COMP_ZLIB_GZIP);
        } else {
            // invalid window
            CHECK(window == 0);
            continue;
        }

        CHECK(window == i);
    }
}
