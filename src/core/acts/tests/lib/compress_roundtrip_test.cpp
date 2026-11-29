#include <includes.hpp>

#include <catch2/catch_test_macros.hpp>
#include <utils/compress_utils.hpp>

namespace {
    namespace comp = utils::compress;

    struct AlgorithmCase {
        const char* name;
        comp::CompressionAlgorithm alg;
    };

    // the algorithms available without external libraries (no lzma, no oodle)
    const AlgorithmCase ALGORITHMS[]{
        { "none", comp::COMP_NONE },
        { "lz4", comp::COMP_LZ4 },
        { "lz4_hc", comp::COMP_LZ4 | comp::COMP_HIGH_COMPRESSION },
        { "zlib", comp::COMP_ZLIB },
        { "zlib_hc", comp::COMP_ZLIB | comp::COMP_HIGH_COMPRESSION },
        { "zlib_stored", comp::COMP_ZLIB | comp::COMP_STORED },
        { "deflate", comp::COMP_ZLIB_DEFLATE },
        { "gzip", comp::COMP_ZLIB_GZIP },
        { "zstd", comp::COMP_ZSTD },
        { "zstd_hc", comp::COMP_ZSTD | comp::COMP_HIGH_COMPRESSION },
    };

    // data which can't be compressed
    std::vector<byte> RandomData(size_t len) {
        std::vector<byte> data(len);
        std::mt19937 gen{ 42 };
        std::uniform_int_distribution<int> distrib{ 0, 255 };
        for (byte& b : data) {
            b = (byte)distrib(gen);
        }
        return data;
    }

    // data which is easy to compress
    std::vector<byte> RepeatedData(size_t len) {
        std::vector<byte> data(len);
        for (size_t i = 0; i < len; i++) {
            data[i] = (byte)("abcdefgh"[i % 8]);
        }
        return data;
    }
} // namespace

TEST_CASE("compress: round trip of all the algorithms", "[lib][compress]") {
    const size_t sizes[]{ 1, 100, 4096, 70000 };

    for (const AlgorithmCase& test : ALGORITHMS) {
        for (size_t size : sizes) {
            for (int kind = 0; kind < 2; kind++) {
                INFO("algorithm " << test.name << ", size " << size << ", " << (kind ? "repeated" : "random"));

                std::vector<byte> data{ kind ? RepeatedData(size) : RandomData(size) };

                std::vector<byte> compressed{};
                REQUIRE(comp::CompressBuffer(test.alg, data, compressed));
                CHECK(compressed.size() <= comp::GetCompressSize(test.alg, size));

                std::vector<byte> decompressed(size);
                int result{
                    comp::Decompress2(test.alg, decompressed.data(), size, compressed.data(), compressed.size())
                };
                REQUIRE(result == (int)size);
                CHECK(decompressed == data);
            }
        }
    }
}

TEST_CASE("compress: sizes", "[lib][compress]") {
    const std::vector<byte> data{ RepeatedData(64 * 1024) };

    for (const AlgorithmCase& test : ALGORITHMS) {
        INFO("algorithm " << test.name);
        std::vector<byte> compressed{};
        REQUIRE(comp::CompressBuffer(test.alg, data, compressed));

        const comp::CompressionAlgorithm type{ comp::GetCompressionType(test.alg) };
        if (type == comp::COMP_NONE) {
            CHECK(compressed.size() == data.size());
        } else if (test.alg & comp::COMP_STORED) {
            // not compressed
            CHECK(compressed.size() >= data.size());
        } else {
            // the data is a pattern
            CHECK(compressed.size() < data.size() / 4);
        }
    }
}

TEST_CASE("compress: buffer functions", "[lib][compress]") {
    const std::vector<byte> data{ RandomData(5000) };

    SECTION("compress into a new buffer") {
        size_t compressedSize{};
        std::unique_ptr<byte[]> compressed{
            comp::Compress(comp::COMP_ZSTD, data.data(), data.size(), &compressedSize)
        };
        REQUIRE(compressed != nullptr);
        CHECK(compressedSize > 0);

        std::vector<byte> out(data.size());
        CHECK(
            comp::Decompress2(comp::COMP_ZSTD, out.data(), out.size(), compressed.get(), compressedSize) ==
            (int)data.size()
        );
        CHECK(out == data);
    }

    SECTION("compress with a pointer") {
        std::vector<byte> compressed(comp::GetCompressSize(comp::COMP_ZLIB, data.size()));
        size_t compressedSize{ compressed.size() };
        REQUIRE(comp::Compress(comp::COMP_ZLIB, compressed.data(), &compressedSize, data.data(), data.size()));
        CHECK(compressedSize <= compressed.size());

        std::vector<byte> out(data.size());
        CHECK(comp::Decompress(comp::COMP_ZLIB, out.data(), out.size(), compressed.data(), compressedSize));
        CHECK(out == data);
    }

    SECTION("decompress into a growing vector") {
        // the random data is bigger when compressed, the first size of the vector is big enough
        for (const AlgorithmCase& test : ALGORITHMS) {
            INFO("algorithm " << test.name);
            std::vector<byte> compressed{};
            REQUIRE(comp::CompressBuffer(test.alg, data, compressed));

            std::vector<byte> out{};
            int result{ comp::Decompress(test.alg, out, compressed.data(), compressed.size()) };
            REQUIRE(result == (int)data.size());
            REQUIRE(out.size() >= data.size());
            CHECK(!std::memcmp(out.data(), data.data(), data.size()));
        }
    }
}

TEST_CASE("compress: decompress everything", "[lib][compress]") {
    const std::vector<byte> data{ RepeatedData(20000) };

    const AlgorithmCase supported[]{
        { "none", comp::COMP_NONE },
        { "zlib", comp::COMP_ZLIB },
        { "deflate", comp::COMP_ZLIB_DEFLATE },
        { "gzip", comp::COMP_ZLIB_GZIP },
    };

    for (const AlgorithmCase& test : supported) {
        INFO("algorithm " << test.name);
        std::vector<byte> compressed{};
        REQUIRE(comp::CompressBuffer(test.alg, data, compressed));

        std::vector<byte> out{};
        CHECK(comp::DecompressAll(test.alg, out, compressed.data(), compressed.size()) == (int)data.size());
        CHECK(out == data);
    }

    SECTION("unsupported algorithms") {
        std::vector<byte> out{};
        const byte dummy[]{ 0 };
        CHECK_THROWS_AS(comp::DecompressAll(comp::COMP_ZSTD, out, dummy, sizeof(dummy)), std::runtime_error);
    }
}

// the zlib decompression with a growing vector: inflate returns Z_OK when the output is full, this is considered
// as a success even if the data isn't fully decompressed
TEST_CASE("compress: decompress compressible zlib data into a growing vector", "[lib][compress][!mayfail]") {
    const std::vector<byte> data{ RepeatedData(20000) };

    std::vector<byte> compressed{};
    REQUIRE(comp::CompressBuffer(comp::COMP_ZLIB, data, compressed));

    std::vector<byte> out{};
    CHECK(comp::Decompress(comp::COMP_ZLIB, out, compressed.data(), compressed.size()) == (int)data.size());
}

// the zstd errors are compared with the zstd error codes, but the result of ZSTD_decompress is the negative value of
// the error code: the result is always an unknown error
TEST_CASE("compress: zstd destination too small", "[lib][compress][!mayfail]") {
    const std::vector<byte> data{ RandomData(1000) };
    std::vector<byte> compressed{};
    REQUIRE(comp::CompressBuffer(comp::COMP_ZSTD, data, compressed));

    std::vector<byte> out(data.size());
    CHECK(
        comp::Decompress2(comp::COMP_ZSTD, out.data(), 10, compressed.data(), compressed.size()) ==
        comp::DCOMP_DEST_TOO_SMALL
    );
}

TEST_CASE("compress: errors", "[lib][compress]") {
    const std::vector<byte> data{ RandomData(1000) };
    std::vector<byte> out(data.size());

    SECTION("destination too small for the stored data") {
        CHECK(
            comp::Decompress2(comp::COMP_NONE, out.data(), 10, data.data(), data.size()) == comp::DCOMP_DEST_TOO_SMALL
        );

        size_t small{ 10 };
        CHECK_FALSE(comp::Compress(comp::COMP_NONE, out.data(), &small, data.data(), data.size()));
    }

    SECTION("destination too small") {
        std::vector<byte> compressed{};
        REQUIRE(comp::CompressBuffer(comp::COMP_ZSTD, data, compressed));
        CHECK(comp::Decompress2(comp::COMP_ZSTD, out.data(), 10, compressed.data(), compressed.size()) < 0);

        REQUIRE(comp::CompressBuffer(comp::COMP_LZ4, data, compressed));
        CHECK(comp::Decompress2(comp::COMP_LZ4, out.data(), 10, compressed.data(), compressed.size()) < 0);
    }

    SECTION("invalid data") {
        const std::vector<byte> garbage{ RandomData(200) };
        CHECK(comp::Decompress2(comp::COMP_ZLIB, out.data(), out.size(), garbage.data(), garbage.size()) < 0);
        CHECK(comp::Decompress2(comp::COMP_ZSTD, out.data(), out.size(), garbage.data(), garbage.size()) < 0);
    }

    SECTION("invalid algorithm") {
        size_t size{ out.size() };
        CHECK_THROWS_AS(
            comp::Compress(comp::COMP_INVALID, out.data(), &size, data.data(), data.size()),
            std::runtime_error
        );
        CHECK_THROWS_AS(
            comp::Decompress2(comp::COMP_INVALID, out.data(), out.size(), data.data(), data.size()),
            std::runtime_error
        );
        CHECK_THROWS_AS(comp::GetCompressSize(comp::COMP_INVALID, 10), std::runtime_error);
    }

    SECTION("result names") {
        CHECK(std::string{ comp::DecompressResultName(0) } == "nothing");
        CHECK(std::string{ comp::DecompressResultName(100) } == "nothing");
        CHECK(std::string{ comp::DecompressResultName(comp::DCOMP_BAD_ALGORITHM) } == "bad algorithm");
        CHECK(std::string{ comp::DecompressResultName(comp::DCOMP_DEST_TOO_SMALL) } == "too small");
        CHECK(std::string{ comp::DecompressResultName(comp::DCOMP_UNKNOWN_ERROR) } == "unknown error");
        CHECK(std::string{ comp::DecompressResultName(-42) } == "unhandled error");
    }
}

TEST_CASE("compress: compress bounds", "[lib][compress]") {
    CHECK(comp::GetCompressSize(comp::COMP_NONE, 1234) == 1234);
    CHECK(comp::GetCompressSize(comp::COMP_LZ4, 1000) >= 1000);
    CHECK(comp::GetCompressSize(comp::COMP_ZLIB, 1000) >= 1000);
    CHECK(comp::GetCompressSize(comp::COMP_ZSTD, 1000) >= 1000);
}
