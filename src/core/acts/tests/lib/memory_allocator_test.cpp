#include <includes.hpp>

#include <catch2/catch_test_macros.hpp>
#include <core/memory_allocator.hpp>

namespace {
    class TestDelete {
      public:
        int* step;
        TestDelete(int* step) : step(step) { *step = 1; }
        ~TestDelete() { *step = 3; }

        void TestFunc() { *step = 2; }
    };

    core::memory_allocator::MemoryAllocator CreateAlloc(const char** out, int* step) {
        core::memory_allocator::MemoryAllocator memalloc{};

        *out = memalloc.CloneStr("test");
        REQUIRE(!std::strcmp("test", *out));
        TestDelete* test{ memalloc.New<TestDelete>(step) };
        REQUIRE(*step == 1);
        test->TestFunc();
        REQUIRE(*step == 2);

        return memalloc;
    }
} // namespace

TEST_CASE("memory allocator: ownership and destruction", "[lib][memory]") {
    const char* test{};
    int step{};
    core::memory_allocator::MemoryAllocator memalloc1{ CreateAlloc(&test, &step) };

    CHECK(!std::strcmp("test", test));
    CHECK(step == 2);

    // the allocations are moved, nothing should be freed
    core::memory_allocator::MemoryAllocator memalloc2{ std::move(memalloc1) };

    CHECK(!std::strcmp("test", test));
    CHECK(step == 2);
    CHECK(memalloc2.Count() == 2);

    // the destructor of the objects is called
    memalloc2.FreeAll();

    CHECK(step == 3);
}
