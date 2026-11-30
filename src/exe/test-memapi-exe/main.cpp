#include <Windows.h>
#include <cstdint>
#include <cstdio>

/*
 * Process used by the memapi tests (src/core/acts/tests/memapi): it has data and functions with known values, the tests
 * start it, read its addresses on the standard output and use the memapi to read/write/scan/call it.
 *
 * Protocol:
 * - the process writes a line "name=hexadecimal address" for each element, then the line "READY"
 * - the process stops when its standard input is closed
 */

#define HK_EXPORT extern "C" __declspec(dllexport) __declspec(noinline)

namespace {
    // data with known values
    char g_string[] = "memapi test string";
    wchar_t g_wstring[] = L"memapi wide string";
    uint64_t g_values[4] = { 0x1122334455667788ull, 2, 3, 4 };

    struct TestStruct {
        uint32_t a;
        uint16_t b;
        uint8_t c[5];
    };
    TestStruct g_struct = { 0xA1B2C3D4, 0x1234, { 1, 2, 3, 4, 5 } };

    // unique value to scan: "MEMAPI_TEST_MK01"
    uint8_t g_marker[16] = { 'M', 'E', 'M', 'A', 'P', 'I', '_', 'T', 'E', 'S', 'T', '_', 'M', 'K', '0', '1' };

    // buffer for the write tests
    uint8_t g_buffer[256] = {};

    // values set by the functions
    volatile uint64_t g_stored = 0;
    char g_copy[64] = {};

    void PrintAddress(const char* name, const void* address) {
        std::printf("%s=%llx\n", name, (unsigned long long)(uintptr_t)address);
    }
} // namespace

// store a value
HK_EXPORT void hk_store(uint64_t value) { g_stored = value; }

// store the sum of 6 values: the 2 last values are on the stack
HK_EXPORT void hk_store_sum6(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f) {
    g_stored = a + b + c + d + e + f;
}

// copy a string
HK_EXPORT void hk_store_string(const char* str) {
    size_t i = 0;
    while (i < sizeof(g_copy) - 1 && str[i]) {
        g_copy[i] = str[i];
        i++;
    }
    g_copy[i] = 0;
}

// thread function: store the argument
HK_EXPORT DWORD WINAPI hk_thread_store(void* arg) {
    g_stored = (uint64_t)(uintptr_t)arg;
    return 0;
}

int main() {
    PrintAddress("g_string", g_string);
    PrintAddress("g_wstring", g_wstring);
    PrintAddress("g_values", g_values);
    PrintAddress("g_struct", &g_struct);
    PrintAddress("g_marker", g_marker);
    PrintAddress("g_buffer", g_buffer);
    PrintAddress("g_stored", (const void*)&g_stored);
    PrintAddress("g_copy", g_copy);
    PrintAddress("hk_store", (const void*)&hk_store);
    PrintAddress("hk_store_sum6", (const void*)&hk_store_sum6);
    PrintAddress("hk_store_string", (const void*)&hk_store_string);
    PrintAddress("hk_thread_store", (const void*)&hk_thread_store);
    std::printf("READY\n");
    std::fflush(stdout);

    // wait until the parent closes the standard input
    char buffer[16];
    DWORD read{};
    while (ReadFile(GetStdHandle(STD_INPUT_HANDLE), buffer, sizeof(buffer), &read, nullptr) && read) {
    }
    return 0;
}
