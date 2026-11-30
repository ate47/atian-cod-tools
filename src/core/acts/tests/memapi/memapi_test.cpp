#include <includes.hpp>

#include <catch2/catch_test_macros.hpp>
#include <tests/memapi/memapi_test_utils.hpp>
#include <utils/memapi_calls.hpp>

/*
 * Tests of utils/memapi.hpp: each test starts a process (src/exe/test-memapi-exe) with known data and functions and
 * accesses it with the memapi. The process is only built with BUILD_TESTS and is started from the directory of the
 * executable.
 */

namespace {
    using memapi_test::ChildProcess;
    using memapi_test::TEST_EXE_NAME;

    // same layout as the structure in the test process
    struct RemoteStruct {
        uint32_t a;
        uint16_t b;
        uint8_t c[5];
    };

    constexpr const char* MARKER_PATTERN = "4D 45 4D 41 50 49 5F 54 45 53 54 5F 4D 4B 30 31";

    // start the test process and open it, the test is skipped if the executable can't be found
#define SETUP_CHILD(child, proc)                                                                                       \
    if (!ChildProcess::Available()) {                                                                                  \
        SKIP("test-memapi-exe.exe not found (it is built with BUILD_TESTS)");                                          \
    }                                                                                                                  \
    ChildProcess child{};                                                                                              \
    REQUIRE(child.Start());                                                                                            \
    Process proc{ child.DuplicateProcessHandle(), child.GetPid() };                                                    \
    REQUIRE(proc);                                                                                                     \
    proc.SetIgnoreProtection(false);                                                                                   \
    proc.ComputeModules()
} // namespace

TEST_CASE("memapi: find a process", "[lib][memapi]") {
    if (!ChildProcess::Available()) {
        SKIP("test-memapi-exe.exe not found (it is built with BUILD_TESTS)");
    }
    ChildProcess child{};
    REQUIRE(child.Start());

    SECTION("by name") {
        Process byName{ TEST_EXE_NAME };
        REQUIRE(byName);
        CHECK(byName.GetProcessId() != 0);

        // the modules aren't read until the process is opened
        CHECK(byName.modules().empty());
        REQUIRE(byName.Open());
        // already opened
        CHECK(byName.Open());
        CHECK_FALSE(byName.modules().empty());
        CHECK(std::string{ byName.GetMainModule().name } == TEST_EXE_NAME);

        byName.Close();
        CHECK(byName.modules().empty());
        // nothing can be read after the close
        CHECK(byName.ReadMemory<uint32_t>(child.Address("g_values")) == 0);
        // the process can be closed multiple times
        CHECK_NOTHROW(byName.Close());
    }

    SECTION("wide and case insensitive names") {
        Process byWideName{ L"test-memapi-exe.exe" };
        CHECK(byWideName);

        Process byUpperName{ "TEST-MEMAPI-EXE.EXE" };
        CHECK(byUpperName);
    }

    SECTION("by name and module") {
        Process byModule{ TEST_EXE_NAME, "kernel32.dll" };
        REQUIRE(byModule);
        // the offsets are relative to the module
        CHECK(byModule[(uint64_t)0] == (uintptr_t)GetModuleHandleA("kernel32.dll"));
        CHECK(byModule[(uint64_t)0x10] == (uintptr_t)GetModuleHandleA("kernel32.dll") + 0x10);
    }

    SECTION("by handle") {
        Process byHandle{ child.DuplicateProcessHandle(), child.GetPid() };
        REQUIRE(byHandle);
        CHECK(byHandle.GetProcessId() == (int32_t)child.GetPid());
        CHECK(byHandle.GetHandle() != nullptr);
    }

    SECTION("unknown processes") {
        Process missing{ "no-such-process-acts-test.exe" };
        CHECK_FALSE(missing);
        CHECK_FALSE(missing.Open());

        Process empty{ "" };
        CHECK_FALSE(empty);

        Process nullName{ (const char*)nullptr };
        CHECK_FALSE(nullName);
    }
}

TEST_CASE("memapi: modules", "[lib][memapi]") {
    SETUP_CHILD(child, proc);

    ProcessModule& mainModule{ proc.GetMainModule() };
    CHECK(std::string{ mainModule.name } == TEST_EXE_NAME);
    CHECK(std::string{ mainModule.path }.ends_with(TEST_EXE_NAME));
    CHECK(mainModule.start != 0);
    CHECK(mainModule.size > 0);
    CHECK(proc.modules().size() >= 3);

    SECTION("system modules") {
        ProcessModule& kernel32{ proc["kernel32.dll"] };
        CHECK(!(!kernel32));
        CHECK(kernel32.start == (uintptr_t)GetModuleHandleA("kernel32.dll"));

        // case insensitive
        CHECK(&proc["KERNEL32.DLL"] == &kernel32);

        CHECK(!(!proc["ntdll.dll"]));
    }

    SECTION("unknown modules") {
        CHECK(!proc["no_such_module.dll"]);
        CHECK(!proc.GetLocationModule(0x10));
    }

    SECTION("locations") {
        uintptr_t str{ child.Address("g_string") };
        REQUIRE(str != 0);

        CHECK(proc.IsInsideModule(str));
        CHECK(proc.IsInsideModule(mainModule.start));
        CHECK_FALSE(proc.IsInsideModule(mainModule.start + mainModule.size));
        CHECK_FALSE(proc.IsInsideModule(0));

        CHECK(&proc.GetLocationModule(str) == &mainModule);

        CHECK(proc.GetModuleRelativeOffset(str) == (int64_t)(str - mainModule.start));
        CHECK(mainModule.GetRelativeOffset(str) == (int64_t)(str - mainModule.start));
        // before the module
        CHECK(proc.GetModuleRelativeOffset(mainModule.start - 0x10) == -0x10);

        // absolute locations from the offsets
        CHECK(mainModule[(size_t)0x10] == mainModule.start + 0x10);
        CHECK(proc[(uint64_t)0x10] == mainModule.start + 0x10);
    }
}

TEST_CASE("memapi: printing", "[lib][memapi]") {
    SETUP_CHILD(child, proc);

    ProcessModule& mainModule{ proc.GetMainModule() };
    uintptr_t str{ child.Address("g_string") };

    SECTION("processes") {
        std::ostringstream os{};
        os << proc;
        CHECK(os.str() == std::format("[proc: pid={}]", child.GetPid()));

        Process missing{ "no-such-process-acts-test.exe" };
        std::ostringstream osMissing{};
        osMissing << missing;
        CHECK(osMissing.str() == "[BAD_PROCESS]");

        CHECK(std::format("{}", proc) == os.str());
    }

    SECTION("modules") {
        std::ostringstream os{};
        os << mainModule;
        CHECK(os.str().starts_with(std::format("[{}@", TEST_EXE_NAME)));

        std::ostringstream osInvalid{};
        osInvalid << proc["no_such_module.dll"];
        CHECK(osInvalid.str() == "[BAD_MODULE]");
    }

    SECTION("locations") {
        std::ostringstream os{};
        os << proc.GetLocation(str);
        CHECK(os.str() == std::format("{}+{:x}", TEST_EXE_NAME, str - mainModule.start));

        std::ostringstream osNull{};
        osNull << proc.GetLocation(0);
        CHECK(osNull.str() == "NULL");

        std::wostringstream osWide{};
        osWide << proc.GetLocation(str);
        CHECK(osWide.str() == utils::StrToWStr(std::format("{}+{:x}", TEST_EXE_NAME, str - mainModule.start)));
    }

    SECTION("exports") {
        ProcessModuleExport& store{ mainModule["hk_store"] };
        REQUIRE(!(!store));

        // the location is module+offset
        std::ostringstream os{};
        os << store;
        CHECK(os.str().find(std::format("@{}+", TEST_EXE_NAME)) != std::string::npos);

        std::ostringstream osInvalid{};
        osInvalid << mainModule["hk_missing"];
        CHECK(osInvalid.str() == "[BAD_EXPORT]");
    }
}

TEST_CASE("memapi: printing a location outside of the modules", "[lib][memapi]") {
    SETUP_CHILD(child, proc);

    std::ostringstream os{};
    os << proc.GetLocation(0x10);
    CHECK(os.str() == "10");

    std::wostringstream osWide{};
    osWide << proc.GetLocation(0x10);
    CHECK(osWide.str() == L"10");
}

TEST_CASE("memapi: printing the name of the exports", "[lib][memapi]") {
    SETUP_CHILD(child, proc);

    std::ostringstream os{};
    os << proc.GetMainModule()["hk_store"];
    CHECK(os.str().find("hk_store") != std::string::npos);
}

TEST_CASE("memapi: reading memory", "[lib][memapi]") {
    SETUP_CHILD(child, proc);

    uintptr_t str{ child.Address("g_string") };
    uintptr_t values{ child.Address("g_values") };
    uintptr_t structure{ child.Address("g_struct") };
    REQUIRE(str != 0);
    REQUIRE(values != 0);
    REQUIRE(structure != 0);

    SECTION("raw memory") {
        char buffer[32]{};
        // "memapi test string" and the \0
        CHECK(proc.ReadMemory(buffer, str, 19));
        CHECK(std::string{ buffer } == "memapi test string");

        CHECK_NOTHROW(proc.ReadMemoryEx(buffer, str, 19));
    }

    SECTION("typed values") {
        CHECK(proc.ReadMemory<uint64_t>(values) == 0x1122334455667788ull);
        CHECK(proc.ReadMemory<uint64_t>(values + 8) == 2);
        CHECK(proc.ReadMemory<uint32_t>(values) == 0x55667788);
        CHECK(proc.ReadMemory<uint8_t>(values) == 0x88);
    }

    SECTION("arrays") {
        std::pair<std::unique_ptr<uint64_t[]>, bool> array{ proc.ReadMemoryArray<uint64_t>(values, 4) };
        REQUIRE(array.second);
        CHECK(array.first[0] == 0x1122334455667788ull);
        CHECK(array.first[1] == 2);
        CHECK(array.first[2] == 3);
        CHECK(array.first[3] == 4);

        std::unique_ptr<uint64_t[]> arrayEx{ proc.ReadMemoryArrayEx<uint64_t>(values, 4) };
        CHECK(arrayEx[3] == 4);
    }

    SECTION("objects") {
        std::pair<std::unique_ptr<RemoteStruct>, bool> object{ proc.ReadMemoryObject<RemoteStruct>(structure) };
        REQUIRE(object.second);
        CHECK(object.first->a == 0xA1B2C3D4);
        CHECK(object.first->b == 0x1234);
        CHECK(object.first->c[0] == 1);
        CHECK(object.first->c[4] == 5);

        std::unique_ptr<RemoteStruct> objectEx{ proc.ReadMemoryObjectEx<RemoteStruct>(structure) };
        CHECK(objectEx->a == 0xA1B2C3D4);
    }

    SECTION("strings") {
        char buffer[64]{};
        // the size includes the \0
        CHECK(proc.ReadString(buffer, str, sizeof(buffer)) == 19);
        CHECK(std::string{ buffer } == "memapi test string");

        // exact size
        CHECK(proc.ReadString(buffer, str, 19) == 19);
        // buffer too small
        CHECK(proc.ReadString(buffer, str, 18) == -2);
        CHECK(proc.ReadString(buffer, str, 1) == -2);
        // can't read
        CHECK(proc.ReadString(buffer, 0x10, sizeof(buffer)) == -1);

        CHECK(std::string{ proc.ReadStringTmp(str) } == "memapi test string");
        CHECK(std::string{ proc.ReadStringTmp(0x10) } == "<invalid>");
        CHECK(std::string{ proc.ReadStringTmp(0x10, "default") } == "default");
    }

    SECTION("errors") {
        char buffer[8]{};
        CHECK_FALSE(proc.ReadMemory(buffer, 0x10, sizeof(buffer)));
        CHECK_FALSE(proc.ReadMemory(buffer, 0, sizeof(buffer)));
        CHECK(proc.ReadMemory<uint32_t>(0x10) == 0);

        CHECK_THROWS_AS(proc.ReadMemoryEx(buffer, 0x10, sizeof(buffer)), std::runtime_error);
        CHECK_THROWS_AS(proc.ReadMemoryArrayEx<uint64_t>(0x10, 4), std::runtime_error);
        CHECK_THROWS_AS(proc.ReadMemoryObjectEx<RemoteStruct>(0x10), std::runtime_error);

        CHECK_FALSE(proc.ReadMemoryArray<uint64_t>(0x10, 4).second);
        CHECK_FALSE(proc.ReadMemoryObject<RemoteStruct>(0x10).second);
    }

    SECTION("ignore the protection") {
        proc.SetIgnoreProtection(true);
        CHECK(proc.ReadMemory<uint64_t>(values) == 0x1122334455667788ull);
        CHECK(std::string{ proc.ReadStringTmp(str) } == "memapi test string");
        CHECK(proc.ReadMemory<uint32_t>(0x10) == 0);
    }
}

TEST_CASE("memapi: reading wide strings", "[lib][memapi]") {
    SETUP_CHILD(child, proc);

    uintptr_t wstr{ child.Address("g_wstring") };
    REQUIRE(wstr != 0);

    wchar_t buffer[64]{};
    // "memapi wide string" and the \0
    CHECK(proc.ReadWString(buffer, wstr, 64) == 19);
    CHECK(std::wstring{ buffer } == L"memapi wide string");
    CHECK(std::wstring{ proc.ReadStringTmpW(wstr) } == L"memapi wide string");
}

TEST_CASE("memapi: writing memory", "[lib][memapi]") {
    SETUP_CHILD(child, proc);

    uintptr_t buffer{ child.Address("g_buffer") };
    uintptr_t str{ child.Address("g_string") };
    REQUIRE(buffer != 0);
    REQUIRE(str != 0);

    const byte data[]{ 1, 2, 3, 4, 5 };

    SECTION("write and read") {
        CHECK(proc.WriteMemory(buffer, data, sizeof(data)));

        byte read[5]{};
        REQUIRE(proc.ReadMemory(read, buffer, sizeof(read)));
        CHECK(!std::memcmp(read, data, sizeof(data)));

        // overwrite a part
        const byte part[]{ 0xAA, 0xBB };
        CHECK(proc.WriteMemory(buffer + 2, part, sizeof(part)));
        REQUIRE(proc.ReadMemory(read, buffer, sizeof(read)));
        const byte expected[]{ 1, 2, 0xAA, 0xBB, 5 };
        CHECK(!std::memcmp(read, expected, sizeof(expected)));
    }

    SECTION("strings") {
        CHECK(proc.WriteMemory(str, "ABC", 3));
        CHECK(std::string{ proc.ReadStringTmp(str) } == "ABCapi test string");
    }

    SECTION("invalid locations") {
        CHECK_FALSE(proc.WriteMemory(0x10, data, sizeof(data)));
        CHECK_FALSE(proc.WriteMemory(0, data, sizeof(data)));
    }

    SECTION("ignore the protection") {
        proc.SetIgnoreProtection(true);
        CHECK(proc.WriteMemory(buffer, data, sizeof(data)));
        CHECK(proc.ReadMemory<uint8_t>(buffer + 4) == 5);
    }

    SECTION("read only memory") {
        uintptr_t page{ proc.AllocateMemory(0x1000) };
        REQUIRE(page != 0);

        DWORD old{};
        REQUIRE(proc.SetMemoryProtection(page, 0x1000, PAGE_READONLY, old));
        CHECK(old == PAGE_READWRITE);

        // without the protection changes, the write fails
        proc.SetIgnoreProtection(true);
        CHECK_FALSE(proc.WriteMemory(page, data, sizeof(data)));

        // the protection is changed during the write and restored after
        proc.SetIgnoreProtection(false);
        CHECK(proc.WriteMemory(page, data, sizeof(data)));

        MEMORY_BASIC_INFORMATION info{};
        REQUIRE(VirtualQueryEx(proc.GetHandle(), (void*)page, &info, sizeof(info)));
        CHECK(info.Protect == PAGE_READONLY);

        byte read[5]{};
        CHECK(proc.ReadMemory(read, page, sizeof(read)));
        CHECK(!std::memcmp(read, data, sizeof(data)));
    }
}

TEST_CASE("memapi: memory allocations", "[lib][memapi]") {
    SETUP_CHILD(child, proc);

    SECTION("allocate memory") {
        uintptr_t memory{ proc.AllocateMemory(0x1000) };
        REQUIRE(memory != 0);

        // the memory is read/write by default
        MEMORY_BASIC_INFORMATION info{};
        REQUIRE(VirtualQueryEx(proc.GetHandle(), (void*)memory, &info, sizeof(info)));
        CHECK(info.Protect == PAGE_READWRITE);
        CHECK(info.State == MEM_COMMIT);

        const uint64_t value{ 0x0102030405060708ull };
        CHECK(proc.WriteMemory(memory, &value, sizeof(value)));
        CHECK(proc.ReadMemory<uint64_t>(memory) == value);
    }

    SECTION("allocate memory with a protection") {
        uintptr_t memory{ proc.AllocateMemory(0x1000, PAGE_EXECUTE_READWRITE) };
        REQUIRE(memory != 0);

        MEMORY_BASIC_INFORMATION info{};
        REQUIRE(VirtualQueryEx(proc.GetHandle(), (void*)memory, &info, sizeof(info)));
        CHECK(info.Protect == PAGE_EXECUTE_READWRITE);
    }

    SECTION("allocate a string") {
        size_t size{};
        uintptr_t str{ proc.AllocateString("hello memapi", &size) };
        REQUIRE(str != 0);
        // the size includes the \0
        CHECK(size == 13);
        CHECK(std::string{ proc.ReadStringTmp(str) } == "hello memapi");

        // the size is optional
        uintptr_t strNoSize{ proc.AllocateString("other", nullptr) };
        REQUIRE(strNoSize != 0);
        CHECK(std::string{ proc.ReadStringTmp(strNoSize) } == "other");
    }

    SECTION("memory references") {
        {
            ProcessMemory memory{ proc.AllocateMemoryRef(0x2000) };
            REQUIRE(memory);
            CHECK(memory.Size() == 0x2000);
            CHECK((uintptr_t)memory != 0);
            CHECK(proc.WriteMemory((uintptr_t)memory, "abc", 4));

            // the ownership is moved
            uintptr_t location{ (uintptr_t)memory };
            ProcessMemory moved{ std::move(memory) };
            CHECK(moved);
            CHECK_FALSE(memory);
            CHECK((uintptr_t)moved == location);
            CHECK(moved.Size() == 0x2000);
        }

        size_t size{};
        ProcessMemory str{ proc.AllocateStringRef("reference", &size) };
        REQUIRE(str);
        CHECK(size == 10);
        CHECK(std::string{ proc.ReadStringTmp((uintptr_t)str) } == "reference");

        ProcessMemory protectedMemory{ proc.AllocateMemoryRef(0x1000, PAGE_EXECUTE_READWRITE) };
        CHECK(protectedMemory);
    }

    SECTION("without a process") {
        Process missing{ "no-such-process-acts-test.exe" };
        CHECK(missing.AllocateMemory(0x1000) == 0);
        CHECK(missing.AllocateString("test", nullptr) == 0);
        DWORD old{};
        CHECK_FALSE(missing.SetMemoryProtection(0x1000, 0x1000, PAGE_READWRITE, old));

        byte buffer[4]{};
        CHECK_FALSE(missing.ReadMemory(buffer, 0x1000, sizeof(buffer)));
        CHECK_FALSE(missing.WriteMemory(0x1000, buffer, sizeof(buffer)));
        CHECK_FALSE(missing.AllocateMemoryRef(0x1000));
    }
}

TEST_CASE("memapi: free memory", "[lib][memapi]") {
    SETUP_CHILD(child, proc);

    uintptr_t memory{ proc.AllocateMemory(0x1000) };
    REQUIRE(memory != 0);

    byte value{};
    REQUIRE(proc.ReadMemory(&value, memory, 1));

    proc.FreeMemory(memory, 0x1000);

    // the memory can't be read anymore
    CHECK_FALSE(proc.ReadMemory(&value, memory, 1));
}

TEST_CASE("memapi: scans", "[lib][memapi]") {
    SETUP_CHILD(child, proc);

    uintptr_t marker{ child.Address("g_marker") };
    REQUIRE(marker != 0);
    ProcessModule& mainModule{ proc.GetMainModule() };

    SECTION("find a pattern") {
        CHECK(mainModule.Scan(MARKER_PATTERN) == marker);
        // the main module is scanned by the process
        CHECK(proc.Scan(MARKER_PATTERN) == marker);
    }

    SECTION("lower case and wildcards") {
        CHECK(mainModule.Scan("4d 45 4d 41 50 49 5f 54 45 53 54 5f 4d 4b 30 31") == marker);
        CHECK(mainModule.Scan("4D 45 ? 41 50 49 5F ? 45 53 54 5F 4D 4B 30 31") == marker);
        CHECK(mainModule.Scan("4D 45 4D 41 50 49 5F 54 45 53 54 5F 4D 4B ?? ??") == marker);
    }

    SECTION("pattern without result") {
        CHECK(mainModule.Scan("4D 45 4D 41 50 49 5F 54 45 53 54 5F 4D 4B 30 32") == 0);
    }

    SECTION("invalid patterns") {
        // half byte
        CHECK_THROWS_AS(mainModule.Scan("4D 4"), std::runtime_error);
        // only wildcards
        CHECK_THROWS_AS(mainModule.Scan("?? ??"), std::runtime_error);
        // not hexadecimal
        CHECK_THROWS_AS(mainModule.Scan("ZZ"), std::invalid_argument);
    }
}

TEST_CASE("memapi: scans with wildcard bytes", "[lib][memapi]") {
    SETUP_CHILD(child, proc);

    uintptr_t marker{ child.Address("g_marker") };
    REQUIRE(marker != 0);
    ProcessModule& mainModule{ proc.GetMainModule() };

    CHECK(mainModule.Scan("4D 45 ?? 41 50 49 5F ?? 45 53 54 5F 4D 4B 30 31") == marker);
}

TEST_CASE("memapi: scans with a start location", "[lib][memapi]") {
    SETUP_CHILD(child, proc);

    uintptr_t marker{ child.Address("g_marker") };
    REQUIRE(marker != 0);
    ProcessModule& mainModule{ proc.GetMainModule() };

    // start after the marker
    CHECK(mainModule.Scan(MARKER_PATTERN, (DWORD)(marker - mainModule.start + 1)) == 0);
}

TEST_CASE("memapi: exports", "[lib][memapi]") {
    SETUP_CHILD(child, proc);

    ProcessModule& mainModule{ proc.GetMainModule() };

    SECTION("exports of the executable") {
        mainModule.ComputeExports();
        CHECK(mainModule.exports().size() >= 4);

        ProcessModuleExport& store{ mainModule["hk_store"] };
        REQUIRE(!(!store));
        CHECK(store.m_location == child.Address("hk_store"));
        CHECK(std::string{ store.m_name.get() } == "hk_store");
        CHECK(store.m_ordinal != 0);

        // case insensitive
        CHECK(mainModule["HK_STORE_SUM6"].m_location == child.Address("hk_store_sum6"));
        CHECK(mainModule["hk_store_string"].m_location == child.Address("hk_store_string"));
        CHECK(mainModule["hk_thread_store"].m_location == child.Address("hk_thread_store"));
    }

    SECTION("the exports are computed when they are used") {
        ProcessModuleExport& store{ mainModule["hk_store"] };
        CHECK(!(!store));
        CHECK_FALSE(mainModule.exports().empty());
    }

    SECTION("unknown exports") {
        CHECK(!mainModule["hk_missing"]);
        CHECK(mainModule["hk_missing"].m_location == 0);
    }

    SECTION("exports of a system module") {
        ProcessModule& kernel32{ proc["kernel32.dll"] };
        ProcessModuleExport& loadLibrary{ kernel32["LoadLibraryA"] };
        REQUIRE(!(!loadLibrary));
        CHECK(loadLibrary.m_location >= kernel32.start);
        CHECK(loadLibrary.m_location < kernel32.start + kernel32.size);
        CHECK(kernel32.exports().size() > 100);
    }
}

TEST_CASE("memapi: call functions", "[lib][memapi]") {
    SETUP_CHILD(child, proc);

    uintptr_t stored{ child.Address("g_stored") };
    uintptr_t copy{ child.Address("g_copy") };
    REQUIRE(stored != 0);
    ProcessModule& mainModule{ proc.GetMainModule() };

    SECTION("one parameter") {
        CHECK(memapi::Call(proc, mainModule["hk_store"], (uint64_t)0x1122334455667788ull));
        CHECK(proc.ReadMemory<uint64_t>(stored) == 0x1122334455667788ull);

        CHECK(memapi::Call(proc, mainModule["hk_store"], (uint64_t)42));
        CHECK(proc.ReadMemory<uint64_t>(stored) == 42);
    }

    SECTION("a location") {
        CHECK(memapi::Call(proc, child.Address("hk_store"), (uint64_t)1234));
        CHECK(proc.ReadMemory<uint64_t>(stored) == 1234);
    }

    SECTION("parameters on the stack") {
        CHECK(
            memapi::Call(
                proc,
                mainModule["hk_store_sum6"],
                (uint64_t)1,
                (uint64_t)2,
                (uint64_t)4,
                (uint64_t)8,
                (uint64_t)16,
                (uint64_t)32
            )
        );
        CHECK(proc.ReadMemory<uint64_t>(stored) == 63);
    }

    SECTION("string parameter") {
        REQUIRE(copy != 0);
        CHECK(memapi::Call(proc, mainModule["hk_store_string"], "hello from memapi"));
        CHECK(std::string{ proc.ReadStringTmp(copy) } == "hello from memapi");

        CHECK(memapi::Call(proc, mainModule["hk_store_string"], "other"));
        CHECK(std::string{ proc.ReadStringTmp(copy) } == "other");
    }

    SECTION("unknown functions") { CHECK_FALSE(memapi::Call(proc, mainModule["hk_missing"])); }

    SECTION("without a process") {
        Process missing{ "no-such-process-acts-test.exe" };
        CHECK_FALSE(memapi::Call(missing, (uintptr_t)0x1000, (uint64_t)1));
    }
}

TEST_CASE("memapi: threads", "[lib][memapi]") {
    SETUP_CHILD(child, proc);

    uintptr_t stored{ child.Address("g_stored") };
    REQUIRE(stored != 0);

    SECTION("execute a function") {
        HANDLE thread{ proc.Exec(child.Address("hk_thread_store"), 0xABCDEF) };
        REQUIRE(thread != nullptr);
        REQUIRE(thread != INVALID_HANDLE_VALUE);

        CHECK(WaitForSingleObject(thread, 5000) == WAIT_OBJECT_0);
        DWORD exitCode{ 0xFFFF };
        CHECK(GetExitCodeThread(thread, &exitCode));
        CHECK(exitCode == 0);
        CloseHandle(thread);

        CHECK(proc.ReadMemory<uint64_t>(stored) == 0xABCDEF);
    }

    SECTION("without a process") {
        Process missing{ "no-such-process-acts-test.exe" };
        CHECK(missing.Exec(0x1000, 0) == INVALID_HANDLE_VALUE);
    }

    SECTION("end the threads") {
        proc.EndThreads();
        // the process has no more threads
        CHECK(child.WaitExit(5000));

        Process missing{ "no-such-process-acts-test.exe" };
        CHECK_THROWS_AS(missing.EndThreads(), std::runtime_error);
    }
}

TEST_CASE("memapi: load a dll", "[lib][memapi]") {
    SETUP_CHILD(child, proc);

    std::filesystem::path dll{ utils::GetProgDir() / "test-hook-dll.dll" };
    if (!std::filesystem::exists(dll)) {
        SKIP("test-hook-dll.dll not found (it is built with BUILD_TESTS)");
    }

    CHECK(!proc["test-hook-dll.dll"]);

    REQUIRE(proc.LoadDll(dll.string().c_str()));

    // the modules are computed after the injection
    ProcessModule& injected{ proc["test-hook-dll.dll"] };
    REQUIRE(!(!injected));
    CHECK(injected.start != 0);

    // the exports of the library are available
    CHECK(!(!injected["hk_return_value"]));
    CHECK(injected["hk_return_value"].m_location > injected.start);
}

TEST_CASE("memapi: load a missing dll", "[lib][memapi]") {
    SETUP_CHILD(child, proc);

    CHECK_FALSE(proc.LoadDll("C:/no/such/directory/acts-test-missing.dll"));
}
