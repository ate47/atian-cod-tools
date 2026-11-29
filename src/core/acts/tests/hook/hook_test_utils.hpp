#pragma once
#include <Windows.h>
#include <hook/library.hpp>
#include <hook/memory.hpp>
#include <hook/process.hpp>

namespace hook_test {
    // memory page (read/write/execute by default), released at the end of the scope
    class TestPage {
        void* ptr;
        size_t size;

      public:
        TestPage(
            size_t size = 0x1000, DWORD allocType = MEM_COMMIT | MEM_RESERVE, DWORD protect = PAGE_EXECUTE_READWRITE
        )
            : ptr(VirtualAlloc(nullptr, size, allocType, protect)), size(size) {}
        ~TestPage() {
            if (ptr) {
                VirtualFree(ptr, 0, MEM_RELEASE);
            }
        }

        TestPage(const TestPage&) = delete;
        TestPage& operator=(const TestPage&) = delete;

        explicit operator bool() const { return ptr != nullptr; }

        byte* Data() const { return (byte*)ptr; }
        byte* At(size_t offset) const { return (byte*)ptr + offset; }
        size_t Size() const { return size; }

        // fill the page with a byte
        void Fill(byte value) { std::memset(ptr, value, size); }

        // write some bytes into the page
        void Write(size_t offset, std::initializer_list<byte> bytes) {
            std::memcpy(At(offset), bytes.begin(), bytes.size());
        }

        template<typename T>
        T Func(size_t offset = 0) const {
            return reinterpret_cast<T>(At(offset));
        }
    };

    // read a byte vector from the memory
    inline std::vector<byte> ReadBytes(const void* location, size_t size) {
        std::vector<byte> data(size);
        std::memcpy(data.data(), location, size);
        return data;
    }

    // restore some code at the end of the scope
    class CodeGuard {
        void* location;
        std::vector<byte> original;

      public:
        CodeGuard(void* location, size_t size) : location(location), original(ReadBytes(location, size)) {}
        ~CodeGuard() { hook::process::WriteMemSafe(location, original.data(), original.size()); }

        CodeGuard(const CodeGuard&) = delete;
        CodeGuard& operator=(const CodeGuard&) = delete;
    };

    // the test DLL, an empty library is returned if the DLL can't be loaded
    inline hook::library::Library GetTestLibrary() {
        static hook::library::Library lib{ []() -> hook::library::Library {
            std::filesystem::path path{ utils::GetProgDir() / "test-hook-dll.dll" };
            if (!std::filesystem::exists(path)) {
                return hook::library::Library{ (void*)nullptr };
            }
            return hook::library::Library{ path };
        }() };
        return lib;
    }
} // namespace hook_test
