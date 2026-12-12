#pragma once
#include <fstream>
#include <iostream>
#include <sstream>
#include <array>
#include <map>
#include <unordered_map>
#include <set>
#include <unordered_set>
#include <stack>
#include <mutex>
#include <filesystem>
#include <cassert>
#include <functional>
#include <random>
#include <cstdint>
#include <cstdarg>
#include <ctime>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <chrono>
#include <format>
#include <cstring>
#include <cstdlib>
#include <string>
#include <vector>

#include <core/logs.hpp>

typedef uint8_t byte;

template<typename T, size_t N>
constexpr char (*ActsArraySizeCounter(T (&)[N]))[N];

#define ACTS_ARRAYSIZE(A) (sizeof(*ActsArraySizeCounter(A)))

#define ROTL8(v, n) (uint8_t)(((uint8_t)(v) << ((n) & 7)) | ((uint8_t)(v) >> (8 - ((n) & 7))))
#define ROTR8(v, n) (uint8_t)(((uint8_t)(v) >> ((n) & 7)) | ((uint8_t)(v) << (8 - ((n) & 7))))

#define ROTL16(v, n) (uint16_t)(((uint16_t)(v) << ((n) & 15)) | ((uint16_t)(v) >> (16 - ((n) & 15))))
#define ROTR16(v, n) (uint16_t)(((uint16_t)(v) >> ((n) & 15)) | ((uint16_t)(v) << (16 - ((n) & 15))))

#define B_LOWORD(v) (uint16_t)((v) & 0xFFFFu)
#define B_HIWORD(v) (uint16_t)(((v) >> 16) & 0xFFFFu)

#define B_LOBYTE(v) (uint8_t)((v) & 0xFFu)
#define B_HIBYTE(v) (uint8_t)(((v) >> 8) & 0xFFu)

#if __has_include(<xorstr.hpp>)
#include <xorstr.hpp>

#ifdef ACTS_SECURE_STRINGS
#define actssec(str) xorstr_(str)
#else
#define actssec(str) str
#endif
#else
#define actssec(str) str
#endif

#ifndef DECLSPEC_NORETURN
#if defined(_MSC_VER)
#define DECLSPEC_NORETURN __declspec(noreturn)
#elif defined(__GNUC__) || defined(__clang__)
#define DECLSPEC_NORETURN __attribute__((noreturn))
#else
#define DECLSPEC_NORETURN
#endif
#endif

#ifndef _MSC_VER
#include <strings.h>
#include <unistd.h>
// MSVC extensions used by the decompiled code and the string helpers
#define __int8 char
#define __int16 short
#define __int32 int
#define __int64 long long
#define __declspec(x) ACTS_DECLSPEC_##x
#define ACTS_DECLSPEC_align(n) __attribute__((aligned(n)))
#define ACTS_DECLSPEC_noreturn __attribute__((noreturn))
#define ACTS_DECLSPEC_dllexport __attribute__((visibility("default")))
#define ACTS_DECLSPEC_dllimport
#define __fastcall
#define __stdcall
#define __cdecl
#define __thiscall
#define __forceinline inline __attribute__((always_inline))
#define _ReturnAddress() __builtin_return_address(0)
#define _stricmp strcasecmp
#define _strcmpi strcasecmp
#define strcmpi strcasecmp
#define _strnicmp strncasecmp

#pragma GCC diagnostic ignored "-Wliteral-suffix"
#pragma GCC diagnostic ignored "-Wuser-defined-literals"
constexpr long long operator"" i64(unsigned long long v) { return (long long)v; }
constexpr unsigned long long operator"" ui64(unsigned long long v) { return v; }

template<size_t N, typename... Args>
inline int sprintf_s(char (&buffer)[N], const char* fmt, Args... args) {
    return snprintf(buffer, N, fmt, args...);
}

template<size_t N>
inline int vsprintf_s(char (&buffer)[N], const char* fmt, va_list ap) {
    return vsnprintf(buffer, N, fmt, ap);
}

inline void Sleep(unsigned long ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

inline int localtime_s(std::tm* tm, const std::time_t* ts) { return localtime_r(ts, tm) ? 0 : -1; }
#endif

#include <platform/platform.hpp>

#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif

#ifdef ERROR
#undef ERROR
#endif