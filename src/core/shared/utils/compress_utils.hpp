#pragma once
#include <utils/utils.hpp>
#include <utils/progress.hpp>

namespace utils::compress {
    typedef size_t _CompressionAlgorithm;
    enum CompressionAlgorithm : _CompressionAlgorithm {
        /*** compression type ***/
        COMP_INVALID = 0,
        COMP_NONE,
        COMP_ZLIB,
        COMP_LZMA,
        COMP_LZ4,
        COMP_OODLE,
        COMP_ZSTD,
        COMP_ZLIB_GZIP,
        COMP_ZLIB_DEFLATE,

        COMP_COUNT,
        COMP_TYPE_MASK = 0xFF,

        /*** flags ***/

        COMP_HIGH_COMPRESSION = 1 << 8, // use high compression
        COMP_STORED = 1ull << 13,       // stored compression
        COMP_FLAGS_MASK = COMP_HIGH_COMPRESSION | COMP_STORED,

        /*** compressor data ***/

        // oodle compression type, by default use kraken, see GetOodleCompressionType
        COMP_OODLE_TYPE_KRAKEN = 0ull << 9,
        COMP_OODLE_TYPE_LZH = 1ull << 9,
        COMP_OODLE_TYPE_LZH_LW = 2ull << 9,
        COMP_OODLE_TYPE_LZNIB = 3ull << 9,
        COMP_OODLE_TYPE_NONE = 4ull << 9,
        COMP_OODLE_TYPE_LZB16 = 5ull << 9,
        COMP_OODLE_TYPE_LZBW = 6ull << 9,
        COMP_OODLE_TYPE_LZA = 7ull << 9,
        COMP_OODLE_TYPE_LZNA = 8ull << 9,
        COMP_OODLE_TYPE_MERMAID = 9ull << 9,
        COMP_OODLE_TYPE_BITKNIT = 10ull << 9,
        COMP_OODLE_TYPE_SELKIE = 11ull << 9,
        COMP_OODLE_TYPE_HYDRA = 12ull << 9,
        COMP_OODLE_TYPE_LEVIATHAN = 13ull << 9,
        COMP_OODLE_TYPE_MASK = 15ull << 9,
        // zlib window relative bits size, see GetZlibWindowedCompression and GetZlibWindow
        COMP_ZLIB_WINDOW_BITS_SHIFT = 9,
        COMP_ZLIB_WINDOW_BITS_MASK = 15ull << COMP_ZLIB_WINDOW_BITS_SHIFT,
    };

    constexpr size_t MAX_LZ4_SIZE = 0x7E000000;

    enum DecompressResult : int {
        DCOMP_NOTHING = 0,
        DCOMP_BAD_ALGORITHM = -1,
        DCOMP_DEST_TOO_SMALL = -2,
        DCOMP_UNKNOWN_ERROR = -3,
    };

    int GetLastErr();
    const char* DecompressResultName(int res);

    constexpr utils::compress::CompressionAlgorithm
    operator|(utils::compress::CompressionAlgorithm a, utils::compress::CompressionAlgorithm b) {
        return (utils::compress::CompressionAlgorithm)((_CompressionAlgorithm)a | (_CompressionAlgorithm)b);
    }

    constexpr utils::compress::CompressionAlgorithm
    operator&(utils::compress::CompressionAlgorithm a, utils::compress::CompressionAlgorithm b) {
        return (utils::compress::CompressionAlgorithm)((_CompressionAlgorithm)a & (_CompressionAlgorithm)b);
    }
    std::ostream& operator<<(std::ostream& out, CompressionAlgorithm alg);

    constexpr CompressionAlgorithm GetOodleCompressionType(CompressionAlgorithm c) { return c & COMP_OODLE_TYPE_MASK; }

    constexpr CompressionAlgorithm GetCompressionType(CompressionAlgorithm c) { return c & COMP_TYPE_MASK; }

    constexpr int GetZlibWindow(CompressionAlgorithm c) {
        int d{ (int)((c & COMP_ZLIB_WINDOW_BITS_MASK) >> COMP_ZLIB_WINDOW_BITS_SHIFT) };
        switch (GetCompressionType(c)) {
        case COMP_ZLIB_GZIP:
            return 31 - d;
        case COMP_ZLIB_DEFLATE:
            return -15 + d;
        case COMP_ZLIB:
            return 15 - d;
        default:
            return 0;
        }
    }

    constexpr CompressionAlgorithm GetZlibWindowedCompression(int window) {
        if (window >= 8 && window <= 15) {
            return (CompressionAlgorithm)((15ull - window) << COMP_ZLIB_WINDOW_BITS_SHIFT | COMP_ZLIB);
        }
        if (window >= -15 && window <= -8) {
            return (CompressionAlgorithm)((window + 15ull) << COMP_ZLIB_WINDOW_BITS_SHIFT | COMP_ZLIB_DEFLATE);
        }
        if (window >= 24 && window <= 31) {
            return (CompressionAlgorithm)((31ull - window) << COMP_ZLIB_WINDOW_BITS_SHIFT | COMP_ZLIB_GZIP);
        }
        return COMP_INVALID;
    }

    const char* GetCompressionName(CompressionAlgorithm c, const char* defaultValue = "invalid");
    int Decompress2(CompressionAlgorithm alg, void* dest, size_t destSize, const void* src, size_t srcSize);

    inline bool Decompress(CompressionAlgorithm alg, void* dest, size_t destSize, const void* src, size_t srcSize) {
        return Decompress2(alg, dest, destSize, src, srcSize) >= 0;
    }

    std::vector<byte> Decompress(CompressionAlgorithm alg, const void* src, size_t srcSize, float increaseFactor = 1.5);
    int Decompress(
        CompressionAlgorithm alg, std::vector<byte>& vec, const void* src, size_t srcSize, float increaseFactor = 1.5
    );

    // the progress listener is only called by the streaming algorithms (none, zlib, deflate, gzip and zstd)
    bool Compress(
        CompressionAlgorithm alg, void* dest, size_t* destSize, const void* src, size_t srcSize,
        const utils::ProgressListener& progress = nullptr
    );
    size_t GetCompressSize(CompressionAlgorithm alg, size_t srcSize);
    std::unique_ptr<byte[]> Compress(
        CompressionAlgorithm alg, const void* src, size_t srcSize, size_t* compressSize,
        const utils::ProgressListener& progress = nullptr
    );

    bool CompressBuffer(CompressionAlgorithm alg, const void* src, size_t srcSize, std::vector<byte>& out);
    inline bool CompressBuffer(CompressionAlgorithm alg, const std::vector<byte>& data, std::vector<byte>& out) {
        return CompressBuffer(alg, data.data(), data.size(), out);
    }

    int DecompressAll(CompressionAlgorithm alg, std::vector<byte>& vec, const void* src, size_t srcSize);

    CompressionAlgorithm GetConfigName(const char* cfg);
} // namespace utils::compress
template<>
struct std::formatter<utils::compress::CompressionAlgorithm, char>
    : utils::BasicFormatter<utils::compress::CompressionAlgorithm> {};