#include <includes.hpp>

#include <catch2/catch_test_macros.hpp>
#include <core/memory_allocator.hpp>
#include <core/memory_allocator_static.hpp>

namespace {
    struct Tracker {
        static inline int alive{};
        Tracker() { alive++; }
        ~Tracker() { alive--; }
    };
} // namespace

TEST_CASE("memory allocator: allocations and counters", "[lib][memory]") {
    core::memory_allocator::MemoryAllocator alloc{};

    byte* bytes{ alloc.Alloc<byte>(10, 2) };
    REQUIRE(bytes != nullptr);
    std::memset(bytes, 0xAB, 20);
    CHECK(alloc.Count() == 1);
    CHECK(alloc.DebugAllocSize() == 20);

    int* value{ alloc.New<int>(5) };
    CHECK(*value == 5);
    CHECK(alloc.Count() == 2);
    CHECK(alloc.DebugAllocSize() == 20 + sizeof(int));

    // the memory is aligned with the requested alignment
    byte* aligned{ alloc.AllocAligned<byte>(32, 16) };
    CHECK(((uintptr_t)aligned & 0xF) == 0);
    std::memset(aligned, 0, 32);
}

TEST_CASE("memory allocator: clones", "[lib][memory]") {
    core::memory_allocator::MemoryAllocator alloc{};

    const char* source{ "clone me" };
    const char* clone{ alloc.CloneStr(source) };
    CHECK(clone != source);
    CHECK(std::string{ clone } == "clone me");

    const std::string str{ "from a string" };
    const char* cloneStr{ alloc.CloneStr(str) };
    CHECK(cloneStr != str.data());
    CHECK(std::string{ cloneStr } == str);

    const byte raw[]{ 1, 2, 3, 4 };
    const byte* cloneRaw{ alloc.ClonePtr<byte>(raw, sizeof(raw)) };
    CHECK(cloneRaw != raw);
    CHECK(!std::memcmp(raw, cloneRaw, sizeof(raw)));
}

TEST_CASE("memory allocator: free", "[lib][memory]") {
    CHECK(Tracker::alive == 0);

    {
        core::memory_allocator::MemoryAllocator alloc{};

        Tracker* first{ alloc.New<Tracker>() };
        Tracker* second{ alloc.New<Tracker>() };
        CHECK(Tracker::alive == 2);
        CHECK(alloc.Count() == 2);

        // free one allocation
        alloc.Free(first);
        CHECK(Tracker::alive == 1);
        CHECK(alloc.Count() == 1);

        // nothing happens for null or unknown pointers
        alloc.Free(nullptr);
        int unknown{};
        alloc.Free(&unknown);
        CHECK(Tracker::alive == 1);
        CHECK(alloc.Count() == 1);

        // add a pointer, it is owned by the allocator
        alloc.Add(new Tracker());
        CHECK(Tracker::alive == 2);

        alloc.FreeAll();
        CHECK(Tracker::alive == 0);
        CHECK(alloc.Count() == 0);

        // allocations after a FreeAll
        alloc.New<Tracker>();
        CHECK(Tracker::alive == 1);
        (void)second;
    }

    // the destructor frees the remaining allocations
    CHECK(Tracker::alive == 0);
}

TEST_CASE("static memory allocator: allocations", "[lib][memory]") {
    core::memory_allocator::MemoryAllocatorStatic<256> alloc{};

    byte* first{ (byte*)alloc.Alloc(16) };
    byte* second{ (byte*)alloc.Alloc(32) };
    uint32_t* typed{ alloc.Alloc<uint32_t>(4) };

    REQUIRE(first != nullptr);
    REQUIRE(second != nullptr);
    REQUIRE(typed != nullptr);

    // the blocks don't overlap
    CHECK(second >= first + 16);
    CHECK((byte*)typed >= second + 32);

    std::memset(first, 0x11, 16);
    std::memset(second, 0x22, 32);
    for (size_t i = 0; i < 4; i++) {
        typed[i] = 0x33333333;
    }

    CHECK(first[0] == 0x11);
    CHECK(first[15] == 0x11);
    CHECK(second[0] == 0x22);
    CHECK(second[31] == 0x22);
    CHECK(typed[3] == 0x33333333);
}

TEST_CASE("static memory allocator: references", "[lib][memory]") {
    core::memory_allocator::MemoryAllocatorStatic<256> alloc{};

    uint32_t ref{ alloc.AllocRef(8) };
    void* ptr{ alloc.DataByRef(ref) };
    CHECK(alloc.RefByData(ptr) == ref);

    // the references are offsets in the allocator, the first block starts after the header
    uint32_t second{ alloc.AllocRef(8) };
    CHECK(second > ref);
    CHECK(alloc.DataByRef(second) != ptr);
}

TEST_CASE("static memory allocator: not enough memory", "[lib][memory]") {
    core::memory_allocator::MemoryAllocatorStatic<256> alloc{};

    CHECK_THROWS_AS(alloc.Alloc(257), std::runtime_error);

    // the full size can be allocated, once
    CHECK_NOTHROW(alloc.Alloc(256));
    CHECK_THROWS_AS(alloc.Alloc(1), std::runtime_error);
}

TEST_CASE("static memory allocator: free and reuse", "[lib][memory]") {
    core::memory_allocator::MemoryAllocatorStatic<256> alloc{};

    void* first{ alloc.Alloc(32) };
    void* second{ alloc.Alloc(32) };
    CHECK(first != second);

    SECTION("the first free block is reused") {
        alloc.Free(first);
        CHECK(alloc.Alloc(32) == first);
    }

    SECTION("the free blocks are merged with the next free block") {
        alloc.Free(second);
        alloc.Free(first);
        // the 2 blocks and the end of the buffer are now one block
        void* big{ alloc.Alloc(128) };
        CHECK(big == first);
    }

    SECTION("a used block isn't returned") {
        alloc.Free(second);
        void* other{ alloc.Alloc(32) };
        CHECK(other == second);
        CHECK(other != first);
    }
}

// the reference of the first block is 0, it is used as the null reference, so the block after it can't find its
// previous block
TEST_CASE("static memory allocator: merge with the previous block", "[lib][memory][!mayfail]") {
    core::memory_allocator::MemoryAllocatorStatic<256> alloc{};

    void* first{ alloc.Alloc(32) };
    void* second{ alloc.Alloc(32) };

    alloc.Free(first);
    alloc.Free(second);

    void* big{ alloc.Alloc(128) };
    CHECK(big == first);
}
