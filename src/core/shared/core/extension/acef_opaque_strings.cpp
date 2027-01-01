#include <includes_shared.hpp>
#include <utils/utils.hpp>
#include <core/bytebuffer.hpp>
#include <core/extension/acef_opaque_strings.hpp>

namespace core::acef::opaque_strings {
    AcefBlock CreateACEFBlockOpaqueStrings(
        OpaqueString* strings, size_t count, const char* type, uint64_t vmid,
        core::memory_allocator::MemoryAllocator& alloc
    ) {

        std::vector<byte> strmemory{};
        std::vector<uint32_t> locs{};

        strmemory.push_back(0xFF); // a string can't have the loc 0

        for (size_t i = 0; i < count; i++) {
            uint32_t idx{ strings[i].idx };

            if (locs.size() <= idx) {
                locs.resize((size_t)idx + 1);
            }

            // set loc
            locs[idx] = (uint32_t)utils::WriteString(strmemory, strings[i].str.data());
        }

        size_t locsSize = sizeof(locs[0]) * locs.size();
        size_t strmemorySize = strmemory.size();

        size_t blockDataSize = sizeof(uint32_t) + locsSize + strmemorySize;
        byte* blockData = alloc.Alloc<byte>(blockDataSize);

        AcefBlock block{};
        block.name = hash::Hash64(utils::va(ACEF_HASH_FMT, type, vmid));
        block.data = blockData;
        block.size = blockDataSize;

        *(uint32_t*)blockData = (uint32_t)locs.size(); // count
        blockData += sizeof(uint32_t);
        std::memcpy(blockData, locs.data(), locsSize); // locs
        blockData += locsSize;
        std::memcpy(blockData, strmemory.data(), strmemorySize); // string memory

        return block;
    }

    struct StoreCache {
        // cache that to avoid having to load them multiple times for the same VM
        uint64_t last{};
        AcefArray* arr{};
        size_t count{};
    };

    static const char* GetDataFromCache(StoreCache& cache, uint64_t vm, const char* name, uint32_t str) {
        if (cache.last != vm) {
            const char* f{ utils::va(ACEF_HASH_FMT, name, vm) };
            GetExtensionData(f, &cache.arr, &cache.count);
            cache.last = vm;
            if (!cache.count) {
                LOG_WARNING("Can't find any data for file {}", f);
            }
        }
        for (size_t i = 0; i < cache.count; i++) {
            core::bytebuffer::ByteBuffer reader{ (byte*)cache.arr[i].data, cache.arr[i].len };
            uint32_t count{ reader.Read<uint32_t>() };
            if (str >= count)
                continue; // string too high
            uint32_t loc{ reader.ReadPtr<uint32_t>(count)[str] };
            if (!loc)
                continue; // not defined in this ext

            reader.Skip(loc);
            return reader.ReadString();
        }
        return nullptr;
    }

    const char* GetOpaqueStringForVm(uint64_t vm, uint32_t str, bool useDefault) {
        static thread_local StoreCache lastVmData;
        const char* s{ GetDataFromCache(lastVmData, vm, "opaque", str) };
        return !s && useDefault ? utils::va("ref_%04x", str) : s;
    }

    const char* GetMethodForVm(uint64_t vm, uint32_t str, bool useDefault) {
        static thread_local StoreCache lastVmData;
        const char* s{ GetDataFromCache(lastVmData, vm, "method", str) };
        return !s && useDefault ? utils::va("method_%04x", str) : s;
    }

    const char* GetFunctionForVm(uint64_t vm, uint32_t str, bool useDefault) {
        static thread_local StoreCache lastVmData;
        const char* s{ GetDataFromCache(lastVmData, vm, "function", str) };
        return !s && useDefault ? utils::va("function_%04x", str) : s;
    }
} // namespace core::acef::opaque_strings