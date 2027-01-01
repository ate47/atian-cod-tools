#include <includes_shared.hpp>
#include <utils/utils.hpp>
#include <utils/data_utils.hpp>
#include <core/bytebuffer.hpp>
#include <core/extension/acef_hash.hpp>
#include <core/hashes/hash_store.hpp>

namespace core::acef::hash {
    AcefBlock CreateACEFBlockHashV1(
        std::map<std::string, std::unordered_set<uint64_t>>& dataMap, core::memory_allocator::MemoryAllocator& alloc
    ) {
        size_t blocksize{ 8 };
        size_t numHashes{};
        for (auto& [k, v] : dataMap) {
            blocksize += (k.size() + 1 + 8) * v.size();
            numHashes += v.size();
        }

        byte* block{ alloc.Alloc<byte>(blocksize) };

        AcefBlock acefblock{};
        acefblock.data = block;
        acefblock.size = blocksize;
        acefblock.name = ACEF_HASH_ID;

        byte* w{ block };

        *(uint64_t*)w = (uint64_t)numHashes;
        w += 8;

        for (auto& [v, hashes] : dataMap) {
            for (uint64_t k : hashes) {
                *(uint64_t*)w = k;
                w += 8;
                size_t len{ v.size() + 1 };
                std::memcpy(w, v.data(), len);
                w += len;
            }
        }

        return acefblock;
    }

#pragma pack(push, 1)
    struct AcefBlockHashHeader {
        uint64_t numEntries;
        uint64_t sizeStrings;
    };
    struct AcefBlockHashNode {
        uint64_t hash;
        uint32_t offset;
    };
    static_assert(sizeof(AcefBlockHashNode) == 0xc);

#pragma pack(pop)
    AcefBlock CreateACEFBlockHashV2(
        std::map<std::string, std::unordered_set<uint64_t>>& dataMap, core::memory_allocator::MemoryAllocator& alloc
    ) {
        size_t sizeStrings{};
        size_t numHashes{};
        for (auto& [k, v] : dataMap) {
            sizeStrings += k.size() + 1;
            numHashes += v.size();
        }

        size_t blocksize{ sizeof(AcefBlockHashHeader) + sizeof(AcefBlockHashNode) * numHashes + sizeStrings };
        byte* block{ alloc.Alloc<byte>(blocksize) };

        AcefBlock acefblock{};
        acefblock.data = block;
        acefblock.size = blocksize;
        acefblock.name = ACEF_HASH2_ID;

        byte* w{ block };

        AcefBlockHashHeader& header{ *(AcefBlockHashHeader*)w };
        header.numEntries = (uint64_t)numHashes;
        header.sizeStrings = (uint64_t)sizeStrings;
        w += sizeof(AcefBlockHashHeader);

        AcefBlockHashNode* n{ (AcefBlockHashNode*)w };
        byte* s{ w + sizeof(AcefBlockHashNode) * numHashes };
        byte* const sb{ w + sizeof(AcefBlockHashNode) * numHashes };

        for (auto& [v, hashes] : dataMap) {
            // the string is stored only one time
            uint32_t offset{ (uint32_t)(s - sb) };
            size_t len{ v.size() + 1 };
            std::memcpy(s, v.data(), len);
            s += len;

            for (uint64_t k : hashes) {
                n->hash = k;
                n->offset = offset;
                n++;
            }
        }

        LOG_DEBUG(
            "compressed ACEFBlockHashV2 with {} hash(es) and {}B data",
            numHashes,
            utils::data::PrettyNumberSize(sizeStrings, true)
        );

        return acefblock;
    }

    bool ReadACEFHashes(
        std::function<void(uint64_t hash, const char* str)> each, std::filesystem::path p,
        std::function<void(size_t numHashes)> reserveHashes
    ) {
        // V1
        size_t hashStoragesCount;
        AcefArray* hashStorages;
        GetExtensionData(ACEF_HASH_ID, &hashStorages, &hashStoragesCount, p);

        if (hashStoragesCount) {
            LOG_DEBUG("Loading {} hash extension(s)", hashStoragesCount);
            utils::Timestamp tsms{ utils::GetTimestamp() };
            for (size_t i = 0; i < hashStoragesCount; i++) {
                AcefArray* arr{ hashStorages + i };
                core::bytebuffer::ByteBuffer storage{ (byte*)arr->data, arr->len };

                uint64_t count{ storage.Read<uint64_t>() };
                if (reserveHashes) {
                    reserveHashes(count);
                }
                for (size_t i = 0; i < count; i++) {
                    uint64_t key{ storage.Read<uint64_t>() };
                    const char* str{ storage.ReadString() };

                    // the extension will contain the string data
                    each(key, str);
                }
            }
            LOG_TRACE(
                "Hash extension(s) loaded in {}",
                utils::data::PrettyTime((utils::GetTimestamp() - tsms) / 1000.0)
            );
        }

        // v2
        GetExtensionData(ACEF_HASH2_ID, &hashStorages, &hashStoragesCount, p);

        if (hashStoragesCount) {
            LOG_DEBUG("Loading {} hash extension(s) v2", hashStoragesCount);
            utils::Timestamp tsms{ utils::GetTimestamp() };
            for (size_t i = 0; i < hashStoragesCount; i++) {
                AcefArray* arr{ hashStorages + i };
                core::bytebuffer::ByteBuffer storage{ (byte*)arr->data, arr->len };

                AcefBlockHashHeader header{ storage.Read<AcefBlockHashHeader>() };
                AcefBlockHashNode* nodes{ storage.ReadPtr<AcefBlockHashNode>(header.numEntries) };
                const char* strings{ storage.ReadPtr<char>(header.sizeStrings) };

                if (reserveHashes) {
                    reserveHashes(header.numEntries);
                }

                for (size_t i = 0; i < header.numEntries; i++) {
                    // the extension will contain the string data
                    each(nodes[i].hash, &strings[nodes[i].offset]);
                }
            }
            LOG_TRACE(
                "Hash extension(s) loaded in {}",
                utils::data::PrettyTime((utils::GetTimestamp() - tsms) / 1000.0)
            );
        }
        return true;
    }

    bool LoadHashes() {
        return ReadACEFHashes(
            [](uint64_t hash, const char* str) -> void { core::hashes::AddPrecomputed(hash, str, false); },
            {},
            [](size_t numHashes) -> void { core::hashes::ReserveHashEntries(numHashes); }
        );
    }
} // namespace core::acef::hash