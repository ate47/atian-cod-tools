#include <includes.hpp>

#include <catch2/catch_test_macros.hpp>
#include <utils/compress_utils.hpp>
#include <utils/data_utils.hpp>

namespace {
    constexpr size_t compBufferSize = 0x10000;

    std::unique_ptr<byte[]> CreateRndBuffer(size_t len) {
        std::unique_ptr<byte[]> buff{ std::make_unique<byte[]>(len) };

        std::mt19937 gen{ 42 };
        std::uniform_int_distribution distrib{ 0, 255 };
        for (size_t i = 0; i < len; i++) {
            buff[i] = (byte)distrib(gen);
        }

        REQUIRE_FALSE(utils::data::IsNulled(buff.get(), len));

        return buff;
    }
} // namespace

TEST_CASE("data utils: compress/decompress round trip", "[utils][compress]") {
    utils::compress::CompressionAlgorithm alg{};
    SECTION("lz4") { alg = utils::compress::COMP_LZ4; }
    SECTION("zlib") { alg = utils::compress::COMP_ZLIB; }
    SECTION("none") { alg = utils::compress::COMP_NONE; }

    size_t dlen{ utils::compress::GetCompressSize(alg, compBufferSize) };
    std::unique_ptr<byte[]> buff{ CreateRndBuffer(compBufferSize) };
    std::unique_ptr<byte[]> compBuff{ std::make_unique<byte[]>(dlen) };
    std::unique_ptr<byte[]> decompBuff{ std::make_unique<byte[]>(compBufferSize) };

    REQUIRE(utils::compress::Compress(alg, compBuff.get(), &dlen, buff.get(), compBufferSize));

    int dret{ utils::compress::Decompress2(alg, decompBuff.get(), compBufferSize, compBuff.get(), dlen) };

    REQUIRE(dret >= 0);
    CHECK(!std::memcmp(buff.get(), decompBuff.get(), compBufferSize));
}

// hidden by default (the test was disabled in the old unit test module), run it with 'acts test "[.unk_decompress]"'
TEST_CASE("data utils: decompress with an unknown size", "[.unk_decompress][utils][compress]") {
    SKIP("DecompressAll not yet implemented");
    utils::compress::CompressionAlgorithm alg{};
    SECTION("none") { alg = utils::compress::COMP_NONE; }
    SECTION("lz4") { alg = utils::compress::COMP_LZ4; }
    SECTION("zlib") { alg = utils::compress::COMP_ZLIB; }

    size_t dlen{ utils::compress::GetCompressSize(alg, compBufferSize) };
    std::unique_ptr<byte[]> buff{ CreateRndBuffer(compBufferSize) };
    std::unique_ptr<byte[]> compBuff{ std::make_unique<byte[]>(dlen) };

    REQUIRE(utils::compress::Compress(alg, compBuff.get(), &dlen, buff.get(), compBufferSize));

    std::vector<byte> decompBuff{};
    int dret{ utils::compress::DecompressAll(alg, decompBuff, compBuff.get(), dlen) };

    REQUIRE(dret >= 0);
    REQUIRE(decompBuff.size() == compBufferSize);
    CHECK(!std::memcmp(buff.get(), decompBuff.data(), compBufferSize));
}

TEST_CASE("data utils: compress with a progress listener", "[utils][compress]") {
    // more than one slice of the progress reporting
    constexpr size_t bufferSize = 0x300000 + 123;
    utils::compress::CompressionAlgorithm alg{};
    SECTION("none") { alg = utils::compress::COMP_NONE; }
    SECTION("zlib") { alg = utils::compress::COMP_ZLIB; }
    SECTION("deflate") { alg = utils::compress::COMP_ZLIB_DEFLATE; }
    SECTION("gzip") { alg = utils::compress::COMP_ZLIB_GZIP; }
#if __has_include(<zstd.h>)
    SECTION("zstd") { alg = utils::compress::COMP_ZSTD; }
#endif

    std::unique_ptr<byte[]> buff{ CreateRndBuffer(bufferSize) };

    std::vector<float> percents{};
    utils::ProgressListener listener{ [&percents](float percent) { percents.push_back(percent); } };

    size_t dlen{ utils::compress::GetCompressSize(alg, bufferSize) };
    std::unique_ptr<byte[]> compBuff{ std::make_unique<byte[]>(dlen) };
    REQUIRE(utils::compress::Compress(alg, compBuff.get(), &dlen, buff.get(), bufferSize, listener));

    REQUIRE(percents.size() >= 2);
    CHECK(percents.front() == 0.f);
    CHECK(percents.back() == 100.f);
    CHECK(std::is_sorted(percents.begin(), percents.end()));

    std::unique_ptr<byte[]> decompBuff{ std::make_unique<byte[]>(bufferSize) };
    int dret{ utils::compress::Decompress2(alg, decompBuff.get(), bufferSize, compBuff.get(), dlen) };
    REQUIRE(dret >= 0);
    CHECK(!std::memcmp(buff.get(), decompBuff.get(), bufferSize));

    // the output should be the same without listener
    size_t dlen2{ utils::compress::GetCompressSize(alg, bufferSize) };
    std::unique_ptr<byte[]> compBuff2{ std::make_unique<byte[]>(dlen2) };
    REQUIRE(utils::compress::Compress(alg, compBuff2.get(), &dlen2, buff.get(), bufferSize));
    REQUIRE(dlen == dlen2);
    CHECK(!std::memcmp(compBuff.get(), compBuff2.get(), dlen));
}
