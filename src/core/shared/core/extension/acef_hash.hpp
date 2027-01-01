#pragma once
#include <core/extension/acef.hpp>
#include <core/memory_allocator.hpp>

namespace core::acef::hash {
    constexpr const char* ACEF_HASH_STR = "acts.hash";
    constexpr uint64_t ACEF_HASH_ID = ::hash::Hash64(ACEF_HASH_STR);
    constexpr const char* ACEF_HASH2_STR = "acts.hash2";
    constexpr uint64_t ACEF_HASH2_ID = ::hash::Hash64(ACEF_HASH2_STR);

    AcefBlock CreateACEFBlockHashV1(
        std::map<std::string, std::unordered_set<uint64_t>>& dataMap, core::memory_allocator::MemoryAllocator& alloc
    );

    AcefBlock CreateACEFBlockHashV2(
        std::map<std::string, std::unordered_set<uint64_t>>& dataMap, core::memory_allocator::MemoryAllocator& alloc
    );

    inline AcefBlock CreateACEFBlockHash(
        std::map<std::string, std::unordered_set<uint64_t>>& dataMap, core::memory_allocator::MemoryAllocator& alloc
    ) {
        return CreateACEFBlockHashV2(dataMap, alloc);
    }

    // load the extension hashes
    bool LoadHashes();
    bool ReadACEFHashes(
        std::function<void(uint64_t hash, const char* str)> each, std::filesystem::path p = {},
        std::function<void(size_t numHashes)> reserveHashes = {}
    );
} // namespace core::acef::hash