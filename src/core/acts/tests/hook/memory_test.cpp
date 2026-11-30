#include <includes.hpp>

#include <catch2/catch_test_macros.hpp>
#include <tests/hook/hook_test_utils.hpp>

namespace {
    using hook_test::ReadBytes;
    using hook_test::TestPage;

    // code of a function returning a value: mov eax, value; ret
    void WriteReturnFunction(TestPage& page, size_t offset, int value) {
        byte* code{ page.At(offset) };
        code[0] = 0xB8;
        std::memcpy(code + 1, &value, sizeof(value));
        code[5] = 0xC3;
    }

    // two pages which can't be reached with a 32 bits jump, the high one is allocated at the top of the address space
    bool AllocateFarPages(TestPage& lowPage, void*& farPage) {
        farPage = VirtualAlloc(nullptr, 0x1000, MEM_COMMIT | MEM_RESERVE | MEM_TOP_DOWN, PAGE_EXECUTE_READWRITE);
        return lowPage && farPage && !hook::memory::Int32Distance(lowPage.Data(), farPage);
    }
} // namespace

TEST_CASE("hook memory: 32 bits distances", "[lib][hook]") {
    constexpr uintptr_t base{ 0x10000 };

    CHECK(hook::memory::Int32Distance((void*)base, (void*)base));
    CHECK(hook::memory::Int32Distance((void*)base, (void*)(base + 0x1000)));
    CHECK(hook::memory::Int32Distance((void*)(base + (1ull << 31) - 1), (void*)base));
    // the maximum distance is 2^31 - 1
    CHECK_FALSE(hook::memory::Int32Distance((void*)base, (void*)(base + (1ull << 31))));
    CHECK_FALSE(hook::memory::Int32Distance((void*)(base + (1ull << 32)), (void*)base));
    CHECK_FALSE(hook::memory::Int32Distance((void*)0x1000, (void*)0x7FF000000000));
}

TEST_CASE("hook memory: nop", "[lib][hook]") {
    TestPage page{};
    REQUIRE(page);
    page.Fill(0xCC);

    SECTION("one byte by default") {
        hook::memory::Nop(page.At(4));
        CHECK(page.Data()[3] == 0xCC);
        CHECK(page.Data()[4] == 0x90);
        CHECK(page.Data()[5] == 0xCC);
    }

    SECTION("size") {
        hook::memory::Nop(page.At(4), 3);
        CHECK(page.Data()[3] == 0xCC);
        CHECK(page.Data()[4] == 0x90);
        CHECK(page.Data()[5] == 0x90);
        CHECK(page.Data()[6] == 0x90);
        CHECK(page.Data()[7] == 0xCC);
    }

    SECTION("bigger than the internal buffer") {
        hook::memory::Nop(page.At(0x10), 0x70);
        CHECK(page.Data()[0xF] == 0xCC);
        for (size_t i = 0; i < 0x70; i++) {
            CHECK(page.Data()[0x10 + i] == 0x90);
        }
        CHECK(page.Data()[0x80] == 0xCC);
    }

    SECTION("nothing") {
        hook::memory::Nop(page.At(4), 0);
        CHECK(page.Data()[4] == 0xCC);
    }
}

TEST_CASE("hook memory: int3", "[lib][hook]") {
    TestPage page{};
    REQUIRE(page);
    page.Fill(0x00);

    hook::memory::Int3(page.At(2));
    CHECK(page.Data()[1] == 0x00);
    CHECK(page.Data()[2] == 0xCC);
    CHECK(page.Data()[3] == 0x00);

    hook::memory::Int3(page.At(0x20), 0x50);
    CHECK(page.Data()[0x1F] == 0x00);
    for (size_t i = 0; i < 0x50; i++) {
        CHECK(page.Data()[0x20 + i] == 0xCC);
    }
    CHECK(page.Data()[0x70] == 0x00);
}

TEST_CASE("hook memory: return values and nulled functions", "[lib][hook]") {
    TestPage page{};
    REQUIRE(page);
    page.Fill(0xCC);

    SECTION("return true") {
        hook::memory::ReturnVal(page.Data(), true);
        const std::vector<byte> expected{ 0xB0, 0x01, 0xC3 };
        CHECK(ReadBytes(page.Data(), 3) == expected);
        CHECK(page.Func<bool (*)()>()());
    }

    SECTION("return false") {
        hook::memory::ReturnVal(page.Data(), false);
        const std::vector<byte> expected{ 0x30, 0xC0, 0xC3 };
        CHECK(ReadBytes(page.Data(), 3) == expected);
        CHECK_FALSE(page.Func<bool (*)()>()());
    }

    SECTION("nulled function") {
        hook::memory::Nulled(page.Data());
        CHECK(page.Data()[0] == 0xC3);
        CHECK(page.Data()[1] == 0xCC);
        // the function returns immediately
        CHECK_NOTHROW(page.Func<void (*)()>()());
    }
}

TEST_CASE("hook memory: jump to a near function", "[lib][hook]") {
    TestPage page{};
    REQUIRE(page);
    page.Fill(0xCC);

    WriteReturnFunction(page, 0, 1);
    WriteReturnFunction(page, 0x100, 2);

    int (*first)() = page.Func<int (*)()>(0);
    CHECK(first() == 1);

    hook::memory::RedirectJmp(page.At(0), page.At(0x100));

    // jmp rel32
    CHECK(page.Data()[0] == 0xE9);
    int32_t rel{};
    std::memcpy(&rel, page.At(1), sizeof(rel));
    CHECK(rel == 0x100 - 5);

    CHECK(first() == 2);
}

TEST_CASE("hook memory: jump to a far function", "[lib][hook]") {
    TestPage lowPage{};
    void* farPage{};
    if (!AllocateFarPages(lowPage, farPage)) {
        if (farPage) {
            VirtualFree(farPage, 0, MEM_RELEASE);
        }
        SKIP("can't allocate 2 pages with a distance over 2GB");
    }
    lowPage.Fill(0xCC);
    std::memset(farPage, 0xCC, 0x1000);

    // the far page contains a function returning 2
    byte farCode[]{ 0xB8, 0x02, 0x00, 0x00, 0x00, 0xC3 };
    std::memcpy(farPage, farCode, sizeof(farCode));

    WriteReturnFunction(lowPage, 0, 1);
    int (*func)() = lowPage.Func<int (*)()>();
    CHECK(func() == 1);

    SECTION("a near trampoline is created") {
        hook::memory::RedirectJmp(lowPage.Data(), farPage);

        // jmp rel32 to a trampoline near the function
        CHECK(lowPage.Data()[0] == 0xE9);
        int32_t rel{};
        std::memcpy(&rel, lowPage.At(1), sizeof(rel));
        byte* trampoline{ lowPage.At(5) + rel };
        CHECK(hook::memory::IsInsideNearContainer(trampoline));

        // mov r10, addr; jmp r10
        CHECK(trampoline[0] == 0x49);
        CHECK(trampoline[1] == 0xBA);
        void* target{};
        std::memcpy(&target, trampoline + 2, sizeof(target));
        CHECK(target == farPage);

        CHECK(func() == 2);
    }

    SECTION("direct 64 bits jump") {
        hook::memory::RedirectJmp(lowPage.Data(), farPage, true);

        CHECK(lowPage.Data()[0] == 0x49);
        CHECK(lowPage.Data()[1] == 0xBA);
        void* target{};
        std::memcpy(&target, lowPage.At(2), sizeof(target));
        CHECK(target == farPage);
        // jmp r10
        CHECK(lowPage.Data()[10] == 0x41);
        CHECK(lowPage.Data()[11] == 0xFF);
        CHECK(lowPage.Data()[12] == 0xE2);

        CHECK(func() == 2);
    }

    VirtualFree(farPage, 0, MEM_RELEASE);
}

TEST_CASE("hook memory: near allocations", "[lib][hook]") {
    TestPage page{};
    REQUIRE(page);

    SECTION("near page") {
        void* nearPage{ hook::memory::AllocateNearPage(page.Data()) };
        REQUIRE(nearPage != nullptr);
        CHECK(hook::memory::Int32Distance(page.Data(), nearPage));
        // page aligned
        CHECK(((uintptr_t)nearPage & 0xFFF) == 0);
        // writable
        *(byte*)nearPage = 0x42;
        CHECK(*(byte*)nearPage == 0x42);
        VirtualFree(nearPage, 0, MEM_RELEASE);
    }

    SECTION("near block") {
        byte* first{ (byte*)hook::memory::AllocateNear(page.Data(), 16) };
        byte* second{ (byte*)hook::memory::AllocateNear(page.Data(), 16) };
        REQUIRE(first != nullptr);
        REQUIRE(second != nullptr);

        CHECK(hook::memory::Int32Distance(page.Data(), first));
        CHECK(hook::memory::Int32Distance(page.Data(), second));
        CHECK(hook::memory::IsInsideNearContainer(first));
        CHECK(hook::memory::IsInsideNearContainer(second));

        // the blocks don't overlap
        CHECK(first != second);
        size_t distance{ first < second ? (size_t)(second - first) : (size_t)(first - second) };
        CHECK(distance >= 16);

        // the memory is executable
        const byte code[]{ 0xB8, 0x05, 0x00, 0x00, 0x00, 0xC3 };
        std::memcpy(first, code, sizeof(code));
        CHECK(reinterpret_cast<int (*)()>(first)() == 5);
    }

    SECTION("too big") { CHECK_THROWS_AS(hook::memory::AllocateNear(page.Data(), 0x10000), std::exception); }

    SECTION("not near containers") {
        int local{};
        CHECK_FALSE(hook::memory::IsInsideNearContainer(&local));
        CHECK_FALSE(hook::memory::IsInsideNearContainer(nullptr));
        CHECK_FALSE(hook::memory::IsInsideNearContainer(page.Data()));
    }
}

TEST_CASE("hook memory: safe reads", "[lib][hook]") {
    TestPage page{};
    REQUIRE(page);
    page.Write(0, { 1, 2, 3, 4, 5, 6, 7, 8 });

    byte buffer[8]{};

    CHECK(hook::memory::ReadMemorySafe(page.Data(), buffer, sizeof(buffer)));
    CHECK(!std::memcmp(buffer, page.Data(), sizeof(buffer)));

    // unmapped memory
    CHECK_FALSE(hook::memory::ReadMemorySafe(nullptr, buffer, sizeof(buffer)));
    CHECK_FALSE(hook::memory::ReadMemorySafe((void*)0x10, buffer, sizeof(buffer)));
}

TEST_CASE("hook memory: safe relative reads", "[lib][hook]") {
    TestPage page{};
    REQUIRE(page);
    page.Fill(0);

    // the relative offset is from the end of the 32 bits value
    const int32_t rel{ 0x10 };
    std::memcpy(page.At(0), &rel, sizeof(rel));
    page.Write(0x14, { 0xDE, 0xAD, 0xBE, 0xEF });

    CHECK(hook::memory::GetRelativeMemorySafe(page.Data()) == page.At(0x14));

    byte buffer[4]{};
    CHECK(hook::memory::ReadRelativeMemorySafe(page.Data(), buffer, sizeof(buffer)));
    CHECK(buffer[0] == 0xDE);
    CHECK(buffer[3] == 0xEF);

    // can't read the offset
    CHECK(hook::memory::GetRelativeMemorySafe(nullptr) == nullptr);
    CHECK_FALSE(hook::memory::ReadRelativeMemorySafe(nullptr, buffer, sizeof(buffer)));
}

TEST_CASE("hook memory: safe relative reads with a negative offset", "[lib][hook]") {
    TestPage page{};
    REQUIRE(page);
    page.Fill(0);

    const int32_t rel{ -8 };
    std::memcpy(page.At(0x20), &rel, sizeof(rel));

    CHECK(hook::memory::GetRelativeMemorySafe(page.At(0x20)) == page.At(0x20 + 4 - 8));
}

TEST_CASE("hook process: safe writes", "[lib][hook]") {
    SECTION("read only memory") {
        TestPage page{ 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_READONLY };
        REQUIRE(page);

        const byte data[]{ 1, 2, 3, 4 };
        hook::process::WriteMemSafe(page.Data(), data, sizeof(data));
        CHECK(ReadBytes(page.Data(), 4) == std::vector<byte>(data, data + 4));

        // the protection is restored
        MEMORY_BASIC_INFORMATION info{};
        REQUIRE(VirtualQuery(page.Data(), &info, sizeof(info)));
        CHECK(info.Protect == PAGE_READONLY);

        // typed version
        hook::process::WriteMemSafe(page.At(8), (uint32_t)0x11223344);
        uint32_t value{};
        std::memcpy(&value, page.At(8), sizeof(value));
        CHECK(value == 0x11223344);
    }

    SECTION("invalid memory") {
        // a warning is logged
        const byte data[]{ 1 };
        CHECK_NOTHROW(hook::process::WriteMemSafe((void*)0x10, data, sizeof(data)));
    }
}

TEST_CASE("hook process: base", "[lib][hook]") {
    CHECK(hook::process::BaseHandle() == (void*)GetModuleHandleA(nullptr));
    CHECK(hook::process::BasePtr() == (byte*)GetModuleHandleA(nullptr));
    CHECK(hook::process::Relativise(0x10) == hook::process::BasePtr() + 0x10);
    CHECK(hook::process::Relativise<uint32_t>(0x20) == (uint32_t*)(hook::process::BasePtr() + 0x20));

    // the executable has a PE header
    CHECK(hook::process::BasePtr()[0] == 'M');
    CHECK(hook::process::BasePtr()[1] == 'Z');
}

TEST_CASE("hook process: libraries", "[lib][hook]") {
    void* kernel32{ hook::process::LoadSysLib("kernel32.dll") };
    REQUIRE(kernel32 != nullptr);
    CHECK(kernel32 == (void*)GetModuleHandleA("kernel32.dll"));

    void* byName{ hook::process::LoadLib("kernel32.dll") };
    CHECK(byName == kernel32);
}

#ifdef ASMJIT_STATIC
TEST_CASE("hook memory: assembler", "[lib][hook]") {
    SECTION("simple function") {
        void* code{ hook::memory::Assembler([](hook::process::AssemblerExp& a) {
            a.mov(asmjit::x86::eax, 42);
            a.ret();
        }) };
        REQUIRE(code != nullptr);
        CHECK(reinterpret_cast<int (*)()>(code)() == 42);
    }

    SECTION("function with a loop and arguments") {
        // int mul2(int count) { int r = 0; while (count--) r += 2; return r; }
        void* code{ hook::memory::Assembler([](hook::process::AssemblerExp& a) {
            asmjit::Label loop{ a.newLabel() };
            asmjit::Label end{ a.newLabel() };
            a.xor_(asmjit::x86::eax, asmjit::x86::eax);
            a.bind(loop);
            a.test(asmjit::x86::ecx, asmjit::x86::ecx);
            a.jz(end);
            a.add(asmjit::x86::eax, 2);
            a.dec(asmjit::x86::ecx);
            a.jmp(loop);
            a.bind(end);
            a.ret();
        }) };
        REQUIRE(code != nullptr);
        int (*func)(int) = reinterpret_cast<int (*)(int)>(code);
        CHECK(func(0) == 0);
        CHECK(func(5) == 10);
        CHECK(func(100) == 200);
    }

    SECTION("an empty function can't be assembled") {
        CHECK_THROWS_AS(hook::memory::Assembler([](hook::process::AssemblerExp& a) {}), std::runtime_error);
    }
}
#endif
