#include <Windows.h>

/*
 * DLL used by the hook tests (src/core/acts/tests/hook), it has a known layout: the functions are written with their
 * bytes and the data have unique values, so the tests can scan them, redirect them, etc.
 */

#define HK_EXPORT extern "C" __declspec(dllexport)

#pragma section(".hkcode", read, execute)
#define HK_CODE __declspec(allocate(".hkcode"))

// function: mov eax, value; ret; followed by int3 padding (16 bytes)
#define HK_RETURN_FUNC(name, b0, b1, b2, b3)                                                                           \
    HK_EXPORT HK_CODE extern const unsigned char name[16] = { 0xB8, b0,   b1,   b2,   b3,   0xC3, 0xCC, 0xCC,          \
                                                              0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC }

// returns 0x1A2B3C4D
HK_RETURN_FUNC(hk_return_value, 0x4D, 0x3C, 0x2B, 0x1A);

// functions returning 0x5A5A00NN, they can be patched by the tests
HK_RETURN_FUNC(hk_patch_redirect, 0x11, 0x00, 0x5A, 0x5A);
HK_RETURN_FUNC(hk_patch_pattern, 0x12, 0x00, 0x5A, 0x5A);
HK_RETURN_FUNC(hk_patch_nop, 0x13, 0x00, 0x5A, 0x5A);
HK_RETURN_FUNC(hk_patch_detour, 0x14, 0x00, 0x5A, 0x5A);
HK_RETURN_FUNC(hk_patch_null, 0x15, 0x00, 0x5A, 0x5A);

// int hk_add_one(int a) { return a + 1; }: lea eax, [rcx + 1]; ret
HK_EXPORT HK_CODE extern const unsigned char hk_add_one[16] = { 0x8D, 0x41, 0x01, 0xC3, 0xCC, 0xCC, 0xCC, 0xCC,
                                                                0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC };

/*
 * Data with a fixed layout:
 * - 0x00: the string "HKTEST_UNIQUE_STRING_0001" and its \0
 * - 0x20: the uint64_t 0x1122334455667788
 * - 0x30: 4 times the bytes AA BB CC DD followed by 4 zeros, 8 bytes each
 */
HK_EXPORT extern const unsigned char hk_markers[0x50] = {
    'H',  'K',  'T',  'E',  'S',  'T',  '_',  'U',  'N',  'I',  'Q',  'U',  'E',  '_',  'S',  'T',
    'R',  'I',  'N',  'G',  '_',  '0',  '0',  '0',  '1',  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x88, 0x77, 0x66, 0x55, 0x44, 0x33, 0x22, 0x11, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0xAA, 0xBB, 0xCC, 0xDD, 0x00, 0x00, 0x00, 0x00, 0xAA, 0xBB, 0xCC, 0xDD, 0x00, 0x00, 0x00, 0x00,
    0xAA, 0xBB, 0xCC, 0xDD, 0x00, 0x00, 0x00, 0x00, 0xAA, 0xBB, 0xCC, 0xDD, 0x00, 0x00, 0x00, 0x00,
};

// unique 32 bits value
HK_EXPORT extern const unsigned int hk_magic = 0x48544B31;

// function using an import (kernel32) to test the IAT
HK_EXPORT unsigned int hk_get_pid() { return GetCurrentProcessId(); }

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, void* reserved) { return TRUE; }
