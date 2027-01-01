#pragma once
#include <core/extension/acef.hpp>
#include <core/memory_allocator.hpp>

namespace core::acef::opaque_strings {
    constexpr const char* ACEF_HASH_FMT = "acts.gscbin%s.%llx";

    struct OpaqueString {
        uint32_t idx;
        std::string str;
    };

    AcefBlock CreateACEFBlockOpaqueStrings(
        OpaqueString* strings, size_t count, const char* type, uint64_t vmid,
        core::memory_allocator::MemoryAllocator& alloc
    );

    const char* GetOpaqueStringForVm(uint64_t vm, uint32_t str, bool useDefault);
    const char* GetMethodForVm(uint64_t vm, uint32_t str, bool useDefault);
    const char* GetFunctionForVm(uint64_t vm, uint32_t str, bool useDefault);
} // namespace core::acef::opaque_strings