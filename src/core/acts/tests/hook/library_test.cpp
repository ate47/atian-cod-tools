#include <includes.hpp>

#include <catch2/catch_test_macros.hpp>
#include <tests/hook/hook_test_utils.hpp>

/*
 * Tests of hook/library.hpp, most of the tests use test-hook-dll.dll (src/dll/test-hook-dll) which has functions and
 * data with a known layout, the DLL is only built with BUILD_TESTS and is loaded from the directory of the executable.
 */

namespace {
    using hook::library::Library;
    using hook::library::ScanEntry;
    using hook::library::ScanResult;
    using hook_test::CodeGuard;
    using hook_test::GetTestLibrary;
    using hook_test::ReadBytes;

    constexpr int VALUE_RETURN = 0x1A2B3C4D;
    constexpr int VALUE_PATCH_REDIRECT = 0x5A5A0011;
    constexpr int VALUE_PATCH_PATTERN = 0x5A5A0012;
    constexpr int VALUE_PATCH_NOP = 0x5A5A0013;
    constexpr int VALUE_PATCH_DETOUR = 0x5A5A0014;
    constexpr int VALUE_PATCH_NULL = 0x5A5A0015;

    int ReplacementFunction() { return 77; }

    // load the test library or skip the test
#define REQUIRE_TEST_LIBRARY(lib)                                                                                      \
    Library lib{ GetTestLibrary() };                                                                                   \
    if (!lib) {                                                                                                        \
        SKIP("test-hook-dll.dll not found (it is built with BUILD_TESTS)");                                            \
    }

    int CallInt(void* function) { return reinterpret_cast<int (*)()>(function)(); }
} // namespace

TEST_CASE("hook library: names and paths", "[lib][hook]") {
    REQUIRE_TEST_LIBRARY(lib);

    CHECK(std::string{ lib.GetName() } == "test-hook-dll.dll");
    CHECK(std::string{ hook::library::GetLibraryName(*lib) } == "test-hook-dll.dll");

    const std::string path{ lib.GetPath() };
    CHECK(path.ends_with("test-hook-dll.dll"));
    CHECK(std::filesystem::exists(path));
    CHECK(std::string{ hook::library::GetLibraryPath(*lib) } == path);

    // null module
    CHECK(std::string{ hook::library::GetLibraryName(nullptr) }.empty());
    CHECK(std::string{ hook::library::GetLibraryPath(nullptr) }.empty());

    CHECK(lib.GetUID() != 0);
    CHECK(Library{ (void*)nullptr }.GetUID() == 0);

    SECTION("printing") {
        std::ostringstream os{};
        os << lib;
        CHECK(os.str().starts_with("test-hook-dll.dll[0x"));

        std::ostringstream osNull{};
        osNull << Library{ (void*)nullptr };
        CHECK(osNull.str() == "<INVALID_LIB>");
    }
}

TEST_CASE("hook library: module of an address", "[lib][hook]") {
    REQUIRE_TEST_LIBRARY(lib);

    // an address in the library
    CHECK(hook::library::GetLibraryInfo(lib["hk_return_value"]) == *lib);
    CHECK(hook::library::GetLibraryInfo(lib["hk_markers"]) == *lib);

    // an address in the executable
    CHECK(hook::library::GetLibraryInfo(hook::process::BasePtr() + 0x10) == hook::process::BaseHandle());

    // an address in this library (the DLL containing the tests)
    void* self{ hook::library::GetLibraryInfo((void*)&ReplacementFunction) };
    CHECK(self != nullptr);
    CHECK(self != *lib);

    // not in a module
    int local{};
    CHECK(hook::library::GetLibraryInfo(&local) == nullptr);
}

TEST_CASE("hook library: exports", "[lib][hook]") {
    REQUIRE_TEST_LIBRARY(lib);

    void* function{ lib["hk_return_value"] };
    REQUIRE(function != nullptr);
    CHECK(CallInt(function) == VALUE_RETURN);

    CHECK(lib["hk_missing_export"] == nullptr);

    // the typed version
    int (*typed)() = lib.GetProc<int (*)()>("hk_return_value");
    REQUIRE(typed != nullptr);
    CHECK(typed() == VALUE_RETURN);

    // functions of the library
    int (*addOne)(int) = lib.GetProc<int (*)(int)>("hk_add_one");
    REQUIRE(addOne != nullptr);
    CHECK(addOne(41) == 42);

    // function using an import
    unsigned int (*getPid)() = lib.GetProc<unsigned int (*)()>("hk_get_pid");
    REQUIRE(getPid != nullptr);
    CHECK(getPid() == GetCurrentProcessId());

    // data
    const unsigned int* magic{ lib.GetProc<const unsigned int*>("hk_magic") };
    REQUIRE(magic != nullptr);
    CHECK(*magic == 0x48544B31);
}

TEST_CASE("hook library: offsets", "[lib][hook]") {
    REQUIRE_TEST_LIBRARY(lib);

    byte* base{ (byte*)*lib };

    CHECK(lib[0x10] == base + 0x10);
    CHECK(lib.Get<byte>(0x10) == base + 0x10);

    // the PE header
    CHECK(*lib.Get<uint16_t>(0) == 0x5A4D);

    // locations relative to the module
    void* function{ lib["hk_return_value"] };
    size_t rva{ lib.Rloc<size_t>(function) };
    CHECK(rva == (size_t)((byte*)function - base));
    CHECK(lib[rva] == function);
    CHECK(lib.Rloc((uintptr_t)function) == rva);

    // locations relative to the image base of the PE
    uintptr_t imageBase{ lib.ModuleInformation().ImageBase() };
    CHECK(imageBase != 0);
    CHECK(lib.Rebase<void>(imageBase + 0x1000) == base + 0x1000);
    CHECK(lib.Rebase<byte>((byte*)(imageBase + 0x2000)) == base + 0x2000);
    CHECK(lib.RlocBased(imageBase + 0x40) == 0x40);
}

TEST_CASE("hook library: pattern scans", "[lib][hook]") {
    REQUIRE_TEST_LIBRARY(lib);

    byte* function{ (byte*)lib["hk_return_value"] };

    SECTION("unique pattern") {
        // mov eax, 0x1A2B3C4D; ret
        std::vector<ScanResult> results{ lib.Scan("B8 4D 3C 2B 1A C3") };
        REQUIRE(results.size() == 1);
        CHECK(results[0].location == function);

        ScanResult single{ lib.ScanSingle("B8 4D 3C 2B 1A C3") };
        CHECK(single.location == function);
        CHECK(lib.ScanAny("B8 4D 3C 2B 1A C3").location == function);
    }

    SECTION("lower case and spaces") {
        CHECK(lib.ScanSingle("b8 4d 3c 2b 1a c3").location == function);
        CHECK(lib.ScanSingle("b84d3c2b1ac3").location == function);
        CHECK(lib.ScanSingle("  B8   4D 3C\t2B 1A C3  ").location == function);
    }

    SECTION("wildcards") {
        CHECK(lib.ScanSingle("B8 4D ?? 2B ?? C3").location == function);
        // a single ? is a wildcard for a full byte
        CHECK(lib.ScanSingle("B8 4D ?? 2B ? C3").location == function);
        CHECK(lib.ScanSingle("B8 ? 3C ? 1A C3").location == function);
    }

    SECTION("leading and trailing wildcards") {
        // the result is the start of the pattern
        CHECK(lib.ScanSingle("?? ?? B8 4D 3C 2B 1A C3").location == function - 2);
        CHECK(lib.ScanSingle("B8 4D 3C 2B 1A C3 ?? ??").location == function);
    }

    SECTION("multiple results") {
        // the patch functions return 0x5A5A00NN
        std::vector<ScanResult> results{ lib.Scan("B8 ?? 00 5A 5A C3") };
        CHECK(results.size() == 5);

        // the results are in the memory order and are the patch functions
        std::vector<byte*> expected{
            (byte*)lib["hk_patch_redirect"], (byte*)lib["hk_patch_pattern"], (byte*)lib["hk_patch_nop"],
            (byte*)lib["hk_patch_detour"],   (byte*)lib["hk_patch_null"],
        };
        for (const ScanResult& result : results) {
            CHECK(std::find(expected.begin(), expected.end(), result.location) != expected.end());
        }

        // a single result is requested
        CHECK(lib.Scan("B8 ?? 00 5A 5A C3", true).size() == 1);
        CHECK(lib.ScanAny("B8 ?? 00 5A 5A C3").location != nullptr);

        // a single result is required
        CHECK_THROWS_AS(lib.ScanSingle("B8 ?? 00 5A 5A C3"), std::runtime_error);
    }

    SECTION("patterns without results") {
        CHECK(lib.Scan("B8 4D 3C 2B 1A C4").empty());
        CHECK_THROWS_AS(lib.ScanSingle("B8 4D 3C 2B 1A C4"), std::runtime_error);
        CHECK_THROWS_AS(lib.ScanAny("B8 4D 3C 2B 1A C4"), std::runtime_error);
    }

    SECTION("invalid patterns") {
        // half byte
        CHECK_THROWS_AS(lib.Scan("B8 4"), std::runtime_error);
        // only wildcards
        CHECK_THROWS_AS(lib.Scan("?? ??"), std::runtime_error);
        CHECK_THROWS_AS(lib.Scan(""), std::runtime_error);
        // not hexadecimal
        CHECK_THROWS_AS(lib.Scan("ZZ"), std::invalid_argument);
        // wildcard on half byte
        CHECK_THROWS_AS(lib.Scan("B?? 12"), std::runtime_error);
        CHECK_THROWS_AS(lib.Scan("3? 4D"), std::runtime_error);
    }

    SECTION("scan names are used in the messages only") {
        CHECK(lib.ScanSingle("B8 4D 3C 2B 1A C3", "return value").location == function);
        try {
            lib.ScanSingle("B8 4D 3C 2B 1A C4", "missing function");
            FAIL("the scan should fail");
        } catch (const std::runtime_error& err) {
            CHECK(std::string{ err.what() }.find("missing function") != std::string::npos);
        }
    }

    SECTION("find any of the patterns") {
        // the first pattern with a result is used
        CHECK(lib.FindAnyScan("test", "00 11 22 33 44 55 66 77 88 99", "B8 4D 3C 2B 1A C3").location == function);
        CHECK_THROWS_AS(lib.FindAnyScan("test", "00 11 22 33 44 55 66 77 88 99"), std::runtime_error);
    }
}

TEST_CASE("hook library: string and number scans", "[lib][hook]") {
    REQUIRE_TEST_LIBRARY(lib);

    byte* markers{ (byte*)lib["hk_markers"] };

    SECTION("strings") {
        CHECK(lib.ScanStringSingle("HKTEST_UNIQUE_STRING_0001").location == markers);
        CHECK(lib.ScanStringAny("HKTEST_UNIQUE_STRING_0001").location == markers);
        CHECK(lib.ScanString("HKTEST_UNIQUE_STRING_0001").size() == 1);

        // the \0 is part of the string
        CHECK(lib.ScanString("HKTEST_UNIQUE_STRING_000").empty());
        CHECK(lib.ScanString("HKTEST_UNIQUE_STRING_0002").empty());
        CHECK_THROWS_AS(lib.ScanStringSingle("HKTEST_UNIQUE_STRING_0002"), std::runtime_error);
        CHECK_THROWS_AS(lib.ScanStringAny("HKTEST_UNIQUE_STRING_0002"), std::runtime_error);
    }

    SECTION("numbers") {
        CHECK(lib.ScanNumberSingle<uint64_t>(0x1122334455667788ull).location == markers + 0x20);
        CHECK(lib.ScanNumberAny<uint64_t>(0x1122334455667788ull).location == markers + 0x20);
        CHECK(lib.ScanNumber<uint64_t>(0x1122334455667788ull).size() == 1);
        // 32 bits value
        CHECK(lib.ScanNumberSingle<uint32_t>(0x55667788).location == markers + 0x20);
        CHECK(lib.ScanNumberSingle<uint32_t>(0x48544B31).location != nullptr);

        CHECK(lib.ScanNumber<uint64_t>(0x0123456789ABCDEFull).empty());
        CHECK_THROWS_AS(lib.ScanNumberSingle<uint64_t>(0x0123456789ABCDEFull), std::runtime_error);
    }

    SECTION("repeated values") {
        std::vector<ScanResult> results{ lib.Scan("AA BB CC DD") };
        REQUIRE(results.size() == 4);
        for (size_t i = 0; i < results.size(); i++) {
            CHECK(results[i].location == markers + 0x30 + i * 8);
        }
        CHECK(lib.Scan("AA BB CC DD", true).size() == 1);
        CHECK_THROWS_AS(lib.ScanSingle("AA BB CC DD"), std::runtime_error);

        // with the zeros
        CHECK(lib.Scan("AA BB CC DD 00 00 00 00 AA").size() == 3);
    }
}

TEST_CASE("hook library: matching a pattern at a location", "[lib][hook]") {
    REQUIRE_TEST_LIBRARY(lib);

    void* function{ lib["hk_return_value"] };

    CHECK(hook::library::ScanMatch(function, "B8 4D 3C 2B 1A C3"));
    CHECK(hook::library::ScanMatch(function, "b8 4d"));
    CHECK(hook::library::ScanMatch(function, "B8 ?? ?? 2B ?? C3"));

    CHECK_FALSE(hook::library::ScanMatch(function, "B8 4D 3C 2B 1A C4"));
    CHECK_FALSE(hook::library::ScanMatch(function, "B9"));
    CHECK_FALSE(hook::library::ScanMatch((byte*)function + 1, "B8 4D"));

    CHECK_THROWS_AS(hook::library::ScanMatch(function, "B8 4"), std::runtime_error);
    // the wildcards are for full bytes
    CHECK_THROWS_AS(hook::library::ScanMatch(function, "B? 4D"), std::runtime_error);
}

TEST_CASE("hook library: create scan patterns", "[lib][hook]") {
    const byte data[]{ 0x01, 0x02, 0xFF };
    CHECK(std::string{ hook::library::CreateScanPattern(data, sizeof(data)) } == "01 02 ff ");

    // typed version
    CHECK(std::string{ hook::library::CreateScanPattern((uint32_t)0x11223344) } == "44 33 22 11 ");

    // strings with the  
    CHECK(std::string{ hook::library::CreateScanPatternString("ab") } == "61 62 00 ");

    // the patterns can be used to scan
    REQUIRE_TEST_LIBRARY(lib);
    const uint64_t value{ 0x1122334455667788ull };
    CHECK(lib.ScanSingle(hook::library::CreateScanPattern(value)).location == (byte*)lib["hk_markers"] + 0x20);
    CHECK(
        lib.ScanSingle(hook::library::CreateScanPatternString("HKTEST_UNIQUE_STRING_0001")).location ==
        lib["hk_markers"]
    );
}

// the buffer is reused between the calls and isn't cleared when the pattern is empty
TEST_CASE("hook library: create empty scan patterns", "[lib][hook][!mayfail]") {
    const byte data[]{ 0x01, 0x02, 0xFF };
    hook::library::CreateScanPattern(data, sizeof(data));

    CHECK(std::string{ hook::library::CreateScanPattern(data, 0) }.empty());
}

TEST_CASE("hook library: scan results", "[lib][hook]") {
    // a call: E8 rel32 and some data
    byte code[]{ 0xE8, 0x10, 0x00, 0x00, 0x00, 0x90, 0xE8, 0xF0, 0xFF, 0xFF, 0xFF, 0xC3 };

    ScanResult result{ code };
    CHECK(result.location == code);
    CHECK(result.entry == nullptr);

    SECTION("values") {
        CHECK(result.Get<uint8_t>() == 0xE8);
        CHECK(result.Get<uint8_t>(5) == 0x90);
        CHECK(result.Get<uint32_t>(1) == 0x10);
        CHECK(result.Get<int32_t>(7) == -16);
        CHECK(result.GetPtr<byte*>(3) == code + 3);
        CHECK(result.GetPtr() == (void*)code);
    }

    SECTION("relative locations") {
        // the offset is from the end of the 32 bits value
        CHECK(result.GetRelative<int32_t>(1) == code + 5 + 0x10);
        CHECK(result.GetRelative<int32_t>(7) == code + 11 - 16);
        // after
        CHECK(result.GetRelative<int32_t>(1, 3) == code + 5 + 0x10 + 3);
        CHECK(result.GetRelative<int32_t>(1, -2) == code + 5 + 0x10 - 2);
        // custom start
        CHECK(result.GetRelativeFrom<int32_t>(1, 6) == code + 6 + 0x10);
        // typed output
        CHECK(result.GetRelative<int32_t, void*>(1) == (void*)(code + 5 + 0x10));
    }

    SECTION("null location") {
        ScanResult empty{};
        CHECK(empty.location == nullptr);
        CHECK(empty.GetRelative<int32_t>(1) == nullptr);
        CHECK(empty.GetPtr() == nullptr);
    }

    SECTION("the entry follows the location") {
        ScanEntry entry{ "test" };
        ScanResult withEntry{ code, &entry };
        CHECK(entry.location == code);

        withEntry.Get<uint8_t>(5);
        CHECK(entry.location == code + 5);

        withEntry.GetPtr(2);
        CHECK(entry.location == code + 2);

        withEntry.GetRelative<int32_t>(1);
        CHECK(entry.location == code + 5 + 0x10);

        ScanResult nullWithEntry{ nullptr, &entry };
        CHECK(nullWithEntry.GetRelative<int32_t>(1) == nullptr);
        CHECK(entry.location == nullptr);
    }
}

TEST_CASE("hook library: relative locations", "[lib][hook]") {
    byte code[]{ 0xE8, 0x20, 0x00, 0x00, 0x00, 0xE8, 0xE0, 0xFF, 0xFF, 0xFF };

    CHECK(hook::library::GetRelative<int32_t>(code, 1) == code + 5 + 0x20);
    CHECK(hook::library::GetRelative<int32_t>(code + 5, 1) == code + 10 - 0x20);
    CHECK(hook::library::GetRelativeFrom<int32_t>(code, 1, 7) == code + 7 + 0x20);
    CHECK(hook::library::GetRelative<int32_t, void*>(code, 1) == (void*)(code + 5 + 0x20));
}

TEST_CASE("hook library: code locations", "[lib][hook]") {
    REQUIRE_TEST_LIBRARY(lib);

    SECTION("null") {
        std::ostringstream os{};
        os << hook::library::CodePointer{ nullptr };
        CHECK(os.str() == "null");
    }

    SECTION("in a library") {
        hook::library::CodePointer pointer{ lib["hk_return_value"] };
        CHECK(*pointer == lib["hk_return_value"]);

        std::ostringstream os{};
        os << pointer;
        // the location is a file (if the symbols are available) or the library with an offset
        CHECK(os.str().find("test-hook-dll") != std::string::npos);
    }
}

TEST_CASE("hook library: IAT", "[lib][hook]") {
    REQUIRE_TEST_LIBRARY(lib);

    // the library uses kernel32
    std::vector<const char*> modules{ lib.GetIATModules() };
    bool kernel32{ false };
    for (const char* module : modules) {
        if (utils::EqualIgnoreCase(module, "kernel32.dll")) {
            kernel32 = true;
        }
    }
    CHECK(kernel32);
}

TEST_CASE("hook library: redirects", "[lib][hook]") {
    REQUIRE_TEST_LIBRARY(lib);

    SECTION("by offset") {
        void* function{ lib["hk_patch_redirect"] };
        CodeGuard guard{ function, 16 };

        CHECK(CallInt(function) == VALUE_PATCH_REDIRECT);

        lib.Redirect(lib.Rloc<size_t>(function), (void*)&ReplacementFunction);

        CHECK(((byte*)function)[0] == 0xE9);
        CHECK(CallInt(function) == 77);
    }

    SECTION("by pattern") {
        void* function{ lib["hk_patch_pattern"] };
        CodeGuard guard{ function, 16 };

        CHECK(CallInt(function) == VALUE_PATCH_PATTERN);

        lib.Redirect("B8 12 00 5A 5A C3", (void*)&ReplacementFunction);

        CHECK(CallInt(function) == 77);
    }

    SECTION("a function pointer can be used") {
        void* function{ lib["hk_patch_redirect"] };
        CodeGuard guard{ function, 16 };

        lib.Redirect(lib.Rloc<size_t>(function), &ReplacementFunction);

        CHECK(CallInt(function) == 77);
    }

    SECTION("the pattern should be unique") {
        CHECK_THROWS_AS(lib.Redirect("B8 ?? 00 5A 5A C3", (void*)&ReplacementFunction), std::runtime_error);
        CHECK_THROWS_AS(lib.Redirect("B8 99 99 99 99 C3", (void*)&ReplacementFunction), std::runtime_error);
    }
}

TEST_CASE("hook library: null functions", "[lib][hook]") {
    REQUIRE_TEST_LIBRARY(lib);

    void* function{ lib["hk_patch_null"] };
    CodeGuard guard{ function, 16 };

    CHECK(CallInt(function) == VALUE_PATCH_NULL);

    lib.NullFunc<>("B8 15 00 5A 5A C3");

    // ret at the start of the function
    CHECK(((byte*)function)[0] == 0xC3);
    CHECK_NOTHROW(reinterpret_cast<void (*)()>(function)());
}

TEST_CASE("hook library: patching the code of a library", "[lib][hook]") {
    REQUIRE_TEST_LIBRARY(lib);

    void* function{ lib["hk_patch_nop"] };
    CodeGuard guard{ function, 16 };

    CHECK(CallInt(function) == VALUE_PATCH_NOP);

    SECTION("nop the return value") {
        // mov eax, imm32 -> nop x5, the register isn't set anymore
        hook::memory::Nop(function, 5);
        const std::vector<byte> expected{ 0x90, 0x90, 0x90, 0x90, 0x90, 0xC3 };
        CHECK(ReadBytes(function, 6) == expected);
    }

    SECTION("return a value") {
        hook::memory::ReturnVal(function, true);
        CHECK(reinterpret_cast<bool (*)()>(function)());
        hook::memory::ReturnVal(function, false);
        CHECK_FALSE(reinterpret_cast<bool (*)()>(function)());
    }

    SECTION("restore") {
        hook::memory::Int3(function, 6);
        CHECK(((byte*)function)[0] == 0xCC);
    }
}

TEST_CASE("hook library: detours", "[lib][hook]") {
    REQUIRE_TEST_LIBRARY(lib);

    void* function{ lib["hk_patch_detour"] };

    CHECK(CallInt(function) == VALUE_PATCH_DETOUR);

    SECTION("by offset") {
        hook::library::Detour detour{ lib.CreateDetour(lib.Rloc<size_t>(function), (void*)&ReplacementFunction) };
        REQUIRE(detour);

        CHECK(detour.GetOrigin() == function);
        // the function is replaced
        CHECK(CallInt(function) == 77);
        // the original function can be called
        CHECK(detour.Call<int>() == VALUE_PATCH_DETOUR);

        detour.Clear();
        CHECK_FALSE(detour);
        CHECK(CallInt(function) == VALUE_PATCH_DETOUR);
    }

    SECTION("by pattern") {
        hook::library::Detour detour{ lib.CreateDetour("B8 14 00 5A 5A C3", (void*)&ReplacementFunction) };
        REQUIRE(detour);

        CHECK(CallInt(function) == 77);
        CHECK(detour.Call<int>() == VALUE_PATCH_DETOUR);

        detour.Clear();
        CHECK(CallInt(function) == VALUE_PATCH_DETOUR);
    }
}

TEST_CASE("hook library: libraries loaded by name", "[lib][hook]") {
    SECTION("system library") {
        Library kernel32{ "kernel32.dll", true };
        REQUIRE(kernel32);
        CHECK(utils::EqualIgnoreCase(kernel32.GetName(), "kernel32.dll"));
        CHECK(kernel32["GetCurrentProcessId"] == (void*)GetProcAddress((HMODULE)*kernel32, "GetCurrentProcessId"));
    }

    SECTION("set a module") {
        Library lib{ (void*)nullptr };
        CHECK_FALSE(lib);

        // already loaded modules are used
        lib.SetModule("kernel32.dll");
        CHECK(lib);
        CHECK(*lib == (void*)GetModuleHandleA("kernel32.dll"));

        lib.ClearModule();
        CHECK_FALSE(lib);
        CHECK_FALSE(lib.Free());
    }

    SECTION("the default library is the executable") {
        Library exe{};
        CHECK(*exe == hook::process::BaseHandle());
        CHECK(*exe == (void*)GetModuleHandleA(nullptr));
    }

    SECTION("comparisons") {
        Library a{ (void*)GetModuleHandleA("kernel32.dll") };
        Library b{ (void*)GetModuleHandleA("kernel32.dll") };
        Library c{ (void*)GetModuleHandleA(nullptr) };
        CHECK(a == b);
        CHECK_FALSE(a == c);
    }
}
