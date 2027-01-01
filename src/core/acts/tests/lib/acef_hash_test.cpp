#include <includes.hpp>

#include <catch2/catch_test_macros.hpp>
#include <core/memory_allocator.hpp>
#include <core/extension/acef_hash.hpp>
#include <tests/test_utils.hpp>

namespace {
    using HashMap = std::map<std::string, std::unordered_set<uint64_t>>;

#pragma pack(push, 1)
    struct TestHeader {
        uint64_t numEntries;
        uint64_t sizeStrings;
    };
    struct TestNode {
        uint64_t hash;
        uint32_t offset;
    };
#pragma pack(pop)

    HashMap CreateData() {
        HashMap data{};
        data["alpha"] = { 0x1111, 0x2222 };
        data["beta"] = { 0x3333 };
        data["a longer string with spaces"] = { 0x4444, 0x5555, 0x6666 };
        return data;
    }

    // (hash, string) pairs
    std::set<std::pair<uint64_t, std::string>> Flatten(const HashMap& data) {
        std::set<std::pair<uint64_t, std::string>> out{};
        for (const auto& [str, hashes] : data) {
            for (uint64_t h : hashes) {
                out.emplace(h, str);
            }
        }
        return out;
    }

    std::set<std::pair<uint64_t, std::string>> ParseV1(const core::acef::AcefBlock& block) {
        std::set<std::pair<uint64_t, std::string>> out{};
        const byte* r{ (const byte*)block.data };
        const byte* end{ r + block.size };
        uint64_t count{ *(const uint64_t*)r };
        r += sizeof(uint64_t);
        for (uint64_t i = 0; i < count; i++) {
            REQUIRE(r + sizeof(uint64_t) < end);
            uint64_t hash{ *(const uint64_t*)r };
            r += sizeof(uint64_t);
            std::string str{ (const char*)r };
            r += str.size() + 1;
            out.emplace(hash, str);
        }
        REQUIRE(r == end);
        return out;
    }

    std::set<std::pair<uint64_t, std::string>> ParseV2(const core::acef::AcefBlock& block) {
        std::set<std::pair<uint64_t, std::string>> out{};
        const byte* r{ (const byte*)block.data };
        TestHeader header{};
        std::memcpy(&header, r, sizeof(header));
        r += sizeof(header);
        const byte* nodes{ r };
        const char* strings{ (const char*)(nodes + sizeof(TestNode) * header.numEntries) };
        REQUIRE(block.size == sizeof(header) + sizeof(TestNode) * header.numEntries + header.sizeStrings);
        for (uint64_t i = 0; i < header.numEntries; i++) {
            TestNode node{};
            std::memcpy(&node, nodes + i * sizeof(TestNode), sizeof(node));
            REQUIRE(node.offset < header.sizeStrings);
            out.emplace(node.hash, std::string{ strings + node.offset });
        }
        return out;
    }
} // namespace

TEST_CASE("acef hash: ids", "[lib][acef]") {
    CHECK(core::acef::hash::ACEF_HASH_ID == hash::Hash64("acts.hash"));
    CHECK(core::acef::hash::ACEF_HASH2_ID == hash::Hash64("acts.hash2"));
    CHECK(core::acef::hash::ACEF_HASH_ID != core::acef::hash::ACEF_HASH2_ID);
}

TEST_CASE("acef hash: v1 block layout", "[lib][acef]") {
    core::memory_allocator::MemoryAllocator alloc{};
    HashMap data{ CreateData() };

    core::acef::AcefBlock block{ core::acef::hash::CreateACEFBlockHashV1(data, alloc) };

    CHECK(block.name == core::acef::hash::ACEF_HASH_ID);
    REQUIRE(block.data != nullptr);
    CHECK(*(uint64_t*)block.data == 6);
    CHECK(ParseV1(block) == Flatten(data));
}

TEST_CASE("acef hash: v2 block layout", "[lib][acef]") {
    core::memory_allocator::MemoryAllocator alloc{};
    HashMap data{ CreateData() };

    core::acef::AcefBlock block{ core::acef::hash::CreateACEFBlockHashV2(data, alloc) };

    CHECK(block.name == core::acef::hash::ACEF_HASH2_ID);
    REQUIRE(block.data != nullptr);

    TestHeader header{};
    std::memcpy(&header, block.data, sizeof(header));
    CHECK(header.numEntries == 6);
    // each string is stored once
    CHECK(
        header.sizeStrings == std::string{ "alpha" }.size() + 1 + std::string{ "beta" }.size() + 1 +
                                  std::string{ "a longer string with spaces" }.size() + 1
    );

    CHECK(ParseV2(block) == Flatten(data));
}

TEST_CASE("acef hash: v2 is smaller than v1 with shared strings", "[lib][acef]") {
    core::memory_allocator::MemoryAllocator alloc{};
    HashMap data{};
    std::string longStr(200, 'x');
    for (uint64_t i = 1; i <= 50; i++) {
        data[longStr].insert(i);
    }

    core::acef::AcefBlock v1{ core::acef::hash::CreateACEFBlockHashV1(data, alloc) };
    core::acef::AcefBlock v2{ core::acef::hash::CreateACEFBlockHashV2(data, alloc) };

    CHECK(v2.size < v1.size);
    CHECK(ParseV1(v1) == ParseV2(v2));
}

TEST_CASE("acef hash: default creator uses v2", "[lib][acef]") {
    core::memory_allocator::MemoryAllocator alloc{};
    HashMap data{ CreateData() };

    core::acef::AcefBlock block{ core::acef::hash::CreateACEFBlockHash(data, alloc) };

    CHECK(block.name == core::acef::hash::ACEF_HASH2_ID);
}

TEST_CASE("acef hash: empty data", "[lib][acef]") {
    core::memory_allocator::MemoryAllocator alloc{};
    HashMap data{};

    core::acef::AcefBlock v1{ core::acef::hash::CreateACEFBlockHashV1(data, alloc) };
    core::acef::AcefBlock v2{ core::acef::hash::CreateACEFBlockHashV2(data, alloc) };

    CHECK(v1.size == sizeof(uint64_t));
    CHECK(*(uint64_t*)v1.data == 0);
    CHECK(v2.size == sizeof(TestHeader));
    CHECK(ParseV2(v2).empty());
}

TEST_CASE("acef hash: empty string and 64 bits hashes", "[lib][acef]") {
    core::memory_allocator::MemoryAllocator alloc{};
    HashMap data{};
    data[""] = { 0, UINT64_MAX };
    data["x"] = { 0x8000000000000001ull };

    core::acef::AcefBlock v1{ core::acef::hash::CreateACEFBlockHashV1(data, alloc) };
    core::acef::AcefBlock v2{ core::acef::hash::CreateACEFBlockHashV2(data, alloc) };

    CHECK(ParseV1(v1) == Flatten(data));
    CHECK(ParseV2(v2) == Flatten(data));
}

TEST_CASE("acef hash: write acef file", "[lib][acef]") {
    acts_test::TempDir dir{ "acef_hash" };
    core::memory_allocator::MemoryAllocator alloc{};
    HashMap data{ CreateData() };

    std::vector<core::acef::AcefBlock> blocks{};
    blocks.push_back(core::acef::hash::CreateACEFBlockHash(data, alloc));

    std::filesystem::path out{ dir / "test.acef" };
    core::acef::CompressACEFBlock(blocks, core::acef::DEFAULT_COMPRESS, out);

    REQUIRE(std::filesystem::exists(out));

    std::ifstream is{ out, std::ios::binary };
    core::acef::AcefHeader header{};
    is.read((char*)&header, sizeof(header));
    REQUIRE(is);

    CHECK(header.magic == core::acef::ACEF_MAGIC);
    CHECK(header.version == core::acef::ACEF_VERSION_LATEST);
    CHECK(header.numObjects == 1);
    CHECK(header.decompressedSize == blocks[0].size);
}
