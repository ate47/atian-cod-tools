#pragma once
#include <utils/compress_utils.hpp>
#include <core/memory_allocator.hpp>
#include <core/extension/acef.hpp>
#include <tools/gsc/gsc_opcodes.hpp>

namespace compatibility::acts_acef {
    void CreateACEFOpCodeBlock(
        int plts, const tool::gsc::opcode::VmInfo* info, core::memory_allocator::MemoryAllocator& alloc,
        core::acef::AcefBlock* blocks, size_t* count
    );
} // namespace compatibility::acts_acef