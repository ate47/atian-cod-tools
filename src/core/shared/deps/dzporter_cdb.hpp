#pragma once
#include <utils/compress_utils.hpp>

namespace deps::dzporter::cdb {
    constexpr uint32_t CDB_MAGIC = 0x42444E50;
    constexpr utils::compress::CompressionAlgorithm CDB_DEFAULT_COMPRESSION =
        utils::compress::COMP_LZ4 | utils::compress::COMP_HIGH_COMPRESSION;

    struct NameDatabaseHeader {
        uint32_t magic;
        uint32_t entries;
        uint32_t compressedSize;
        uint32_t decompressedSize;
    };

    bool ReadCDBFiles(
        std::filesystem::path p, std::function<void(uint64_t hash, const char* str)> each,
        std::function<void*(size_t len)> allocMemory = {}, std::mutex* loadMutex = nullptr,
        std::function<void(size_t numHashes)> reserveHashes = {}
    );
    bool ReadCDBFile(
        std::filesystem::path p, std::function<void(uint64_t hash, const char* str)> each,
        std::function<void*(size_t len)> allocMemory = {}, std::mutex* loadMutex = nullptr,
        std::function<void(size_t numHashes)> reserveHashes = {}
    );
    void CompressCDBFile(
        std::unordered_map<uint64_t, const char*>& dataMap, const std::filesystem::path& out,
        utils::compress::CompressionAlgorithm algorithm = CDB_DEFAULT_COMPRESSION
    );
    void CompressCDBFile(
        std::map<std::string, std::unordered_set<uint64_t>>& dataMap, const std::filesystem::path& out,
        utils::compress::CompressionAlgorithm algorithm = CDB_DEFAULT_COMPRESSION
    );
    bool LoadHashFile(std::filesystem::path p);
} // namespace deps::dzporter::cdb