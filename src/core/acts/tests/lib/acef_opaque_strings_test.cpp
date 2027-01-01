#include <includes.hpp>

#include <catch2/catch_test_macros.hpp>
#include <core/memory_allocator.hpp>
#include <core/extension/acef_opaque_strings.hpp>

namespace {
    using core::acef::opaque_strings::OpaqueString;

    // read the string of an index the same way the loader does
    const char* ReadString(const core::acef::AcefBlock& block, uint32_t idx) {
        const byte* data{ (const byte*)block.data };
        uint32_t count{};
        std::memcpy(&count, data, sizeof(count));
        if (idx >= count) {
            return nullptr;
        }
        uint32_t loc{};
        std::memcpy(&loc, data + sizeof(count) + sizeof(uint32_t) * idx, sizeof(loc));
        if (!loc) {
            return nullptr;
        }
        return (const char*)(data + sizeof(count) + sizeof(uint32_t) * count + loc);
    }
} // namespace

TEST_CASE("acef opaque strings: block points to the start of the data", "[lib][acef]") {
    core::memory_allocator::MemoryAllocator alloc{};
    std::vector<OpaqueString> strings{ { 0, "zero" }, { 1, "one" }, { 2, "two" } };

    core::acef::AcefBlock block{ core::acef::opaque_strings::CreateACEFBlockOpaqueStrings(
        strings.data(),
        strings.size(),
        "opaque",
        0x1234,
        alloc
    ) };

    REQUIRE(block.data != nullptr);
    // count (3) + locs (3 * 4) + filler byte + "zero\0" + "one\0" + "two\0"
    CHECK(block.size == sizeof(uint32_t) * 4 + 1 + 5 + 4 + 4);
    // the first value is the count, it was wrong when the pointer was moved at the end of the block
    CHECK(*(const uint32_t*)block.data == 3);
    CHECK(std::string{ ReadString(block, 0) } == "zero");
    CHECK(std::string{ ReadString(block, 1) } == "one");
    CHECK(std::string{ ReadString(block, 2) } == "two");
}

TEST_CASE("acef opaque strings: block name", "[lib][acef]") {
    core::memory_allocator::MemoryAllocator alloc{};
    OpaqueString s{ 0, "a" };

    core::acef::AcefBlock opaque{
        core::acef::opaque_strings::CreateACEFBlockOpaqueStrings(&s, 1, "opaque", 0xabc, alloc)
    };
    core::acef::AcefBlock method{
        core::acef::opaque_strings::CreateACEFBlockOpaqueStrings(&s, 1, "method", 0xabc, alloc)
    };
    core::acef::AcefBlock other{
        core::acef::opaque_strings::CreateACEFBlockOpaqueStrings(&s, 1, "opaque", 0xabd, alloc)
    };

    CHECK(opaque.name == hash::Hash64("acts.gscbinopaque.abc"));
    CHECK(method.name == hash::Hash64("acts.gscbinmethod.abc"));
    CHECK(opaque.name != other.name);
}

TEST_CASE("acef opaque strings: sparse and unordered indexes", "[lib][acef]") {
    core::memory_allocator::MemoryAllocator alloc{};
    std::vector<OpaqueString> strings{ { 5, "five" }, { 1, "one" }, { 3, "three" } };

    core::acef::AcefBlock block{
        core::acef::opaque_strings::CreateACEFBlockOpaqueStrings(strings.data(), strings.size(), "function", 1, alloc)
    };

    REQUIRE(block.data != nullptr);
    CHECK(*(const uint32_t*)block.data == 6);
    CHECK(std::string{ ReadString(block, 1) } == "one");
    CHECK(std::string{ ReadString(block, 3) } == "three");
    CHECK(std::string{ ReadString(block, 5) } == "five");
    // not described: loc 0
    CHECK(ReadString(block, 0) == nullptr);
    CHECK(ReadString(block, 2) == nullptr);
    CHECK(ReadString(block, 4) == nullptr);
    // too high
    CHECK(ReadString(block, 6) == nullptr);
}

TEST_CASE("acef opaque strings: no strings", "[lib][acef]") {
    core::memory_allocator::MemoryAllocator alloc{};

    core::acef::AcefBlock block{
        core::acef::opaque_strings::CreateACEFBlockOpaqueStrings(nullptr, 0, "opaque", 1, alloc)
    };

    REQUIRE(block.data != nullptr);
    CHECK(*(const uint32_t*)block.data == 0);
    // count + filler byte
    CHECK(block.size == sizeof(uint32_t) + 1);
}
