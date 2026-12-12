#ifndef _WIN32
// Linux implementation of platform.hpp.
// Hooks (detours) and import address tables have no equivalent here: the related functions are no-ops or throw.
#include <includes_shared.hpp>
#include <platform/platform.hpp>
#include <hook/error.hpp>
#include <utils/utils.hpp>

#include <climits>
#include <dlfcn.h>
#include <elf.h>
#include <execinfo.h>
#include <link.h>
#include <signal.h>
#include <spawn.h>
#include <sys/mman.h>
#include <sys/uio.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

namespace platform {
    namespace {
        size_t PageSize() {
            static size_t pageSize{ (size_t)sysconf(_SC_PAGESIZE) };
            return pageSize;
        }

        struct ModuleRange {
            uintptr_t base{};
            size_t size{};
            uintptr_t entry{};
            std::string path{};
            bool found{};
        };

        struct ModuleSearch {
            const void* address; // search by address
            const char* name;    // search by name
            bool main;           // search the main module
            ModuleRange* out;
        };

        // fill out with the information of the module
        void FillModule(dl_phdr_info* info, ModuleRange& out) {
            uintptr_t lo{ UINTPTR_MAX };
            uintptr_t hi{};
            for (size_t i{}; i < info->dlpi_phnum; i++) {
                const ElfW(Phdr) & ph{ info->dlpi_phdr[i] };
                if (ph.p_type != PT_LOAD) {
                    continue;
                }
                lo = std::min<uintptr_t>(lo, ph.p_vaddr);
                hi = std::max<uintptr_t>(hi, ph.p_vaddr + ph.p_memsz);
            }
            out.base = info->dlpi_addr;
            out.size = lo == UINTPTR_MAX ? 0 : (hi - lo);
            out.path = info->dlpi_name ? info->dlpi_name : "";
            out.found = true;
        }

        int SearchModuleCallback(dl_phdr_info* info, size_t, void* data) {
            ModuleSearch& search{ *(ModuleSearch*)data };
            if (search.main) {
                // the first one is always the main program
                FillModule(info, *search.out);
                return 1;
            }
            if (search.address) {
                uintptr_t addr{ (uintptr_t)search.address };
                for (size_t i{}; i < info->dlpi_phnum; i++) {
                    const ElfW(Phdr) & ph{ info->dlpi_phdr[i] };
                    if (ph.p_type != PT_LOAD) {
                        continue;
                    }
                    uintptr_t start{ info->dlpi_addr + ph.p_vaddr };
                    if (addr >= start && addr < start + ph.p_memsz) {
                        FillModule(info, *search.out);
                        return 1;
                    }
                }
                return 0;
            }
            if (search.name) {
                std::string_view path{ info->dlpi_name ? info->dlpi_name : "" };
                if (path.empty()) {
                    return 0;
                }
                size_t slash{ path.find_last_of('/') };
                std::string_view file{ slash == std::string::npos ? path : path.substr(slash + 1) };
                if (file == search.name || path == search.name) {
                    FillModule(info, *search.out);
                    return 1;
                }
            }
            return 0;
        }

        ModuleRange FindModule(const void* address, const char* name, bool main) {
            ModuleRange range{};
            ModuleSearch search{ address, name, main, &range };
            dl_iterate_phdr(SearchModuleCallback, &search);
            if (range.found && main) {
                char exe[PATH_MAX]{};
                ssize_t len{ readlink("/proc/self/exe", exe, sizeof(exe) - 1) };
                if (len > 0) {
                    range.path.assign(exe, len);
                }
            }
            return range;
        }

        // module from a handle (base address as returned by the other functions)
        ModuleRange ModuleFromHandle(void* hmod) {
            if (!hmod) {
                return FindModule(nullptr, nullptr, true);
            }
            ModuleRange range{ FindModule(hmod, nullptr, false) };
            if (range.found) {
                return range;
            }
            // maybe a dlopen handle
            Dl_info info{};
            void* sym{ dlsym(hmod, "main") };
            if (sym && dladdr(sym, &info)) {
                return FindModule(info.dli_fbase, nullptr, false);
            }
            return range;
        }

        // is the pointer a main module handle?
        class LinuxModuleInformation : public ModuleInformation {
          public:
            ModuleRange range{};

            size_t SizeOfImage() override { return range.size; }
            size_t ImageBase() override { return range.base; }
            uint32_t GetUID() override {
                // size and path, the timestamp isn't available
                std::string key{ std::format("{}:{:x}", range.path, range.size) };
                // FNV-1a
                uint32_t hash{ 0x811C9DC5 };
                for (char c : key) {
                    hash = (hash ^ (uint8_t)c) * 0x01000193;
                }
                return hash;
            }
        };

        class NearContainer {
            void* container;
            size_t used{};
            size_t capacity{};

          public:
            NearContainer(void* container, size_t capacity) : container(container), capacity(capacity) {}

            bool CanAllocate(size_t len) const { return used + len <= capacity; }

            void* Allocate(size_t size) {
                if (!CanAllocate(size)) {
                    throw std::runtime_error("Can't allocate into this container");
                }
                void* ptr{ (byte*)container + used };
                used += size;
                return ptr;
            }

            bool IsInside(const void* location) const {
                return location >= container && location <= (byte*)container + capacity;
            }

            bool CanAllocateClose(void* location, size_t len) const {
                if (!CanAllocate(len)) {
                    return false;
                }
                int64_t d1{ (int64_t)((byte*)container + used) - (int64_t)location };
                int64_t d2{ (int64_t)((byte*)container + used + len) - (int64_t)location };
                return d1 >= INT32_MIN && d1 <= INT32_MAX && d2 >= INT32_MIN && d2 <= INT32_MAX;
            }

            size_t Capacity() const { return capacity; }
        };

        std::vector<NearContainer>& NearPool() {
            static std::vector<NearContainer> nearPool{};
            return nearPool;
        }

        std::mutex& NearMutex() {
            static std::mutex mutex{};
            return mutex;
        }

        // change the protection of the pages of a range
        bool Protect(void* location, size_t size, int prot) {
            size_t page{ PageSize() };
            uintptr_t start{ (uintptr_t)location & ~(page - 1) };
            uintptr_t end{ ((uintptr_t)location + size + page - 1) & ~(page - 1) };
            return mprotect((void*)start, end - start, prot) == 0;
        }

        // get the protection of an address from the maps, -1 if not found
        int GetProtection(const void* location) {
            std::ifstream maps{ "/proc/self/maps" };
            std::string line{};
            uintptr_t addr{ (uintptr_t)location };
            while (std::getline(maps, line)) {
                uintptr_t lo{};
                uintptr_t hi{};
                char perms[8]{};
                if (sscanf(line.c_str(), "%lx-%lx %7s", &lo, &hi, perms) != 3) {
                    continue;
                }
                if (addr >= lo && addr < hi) {
                    return (perms[0] == 'r' ? PROT_READ : 0) | (perms[1] == 'w' ? PROT_WRITE : 0) |
                           (perms[2] == 'x' ? PROT_EXEC : 0);
                }
            }
            return -1;
        }

        void SignalHandler(int sig) {
            LOG_ERROR("Received signal {} ({})", sig, strsignal(sig));
            DumpStackTraceFrom(core::logs::LVL_ERROR, nullptr);
            signal(sig, SIG_DFL);
            raise(sig);
        }
    } // namespace

    //////////////////////// Library functions

    int32_t LoadSharedFlagsToPlatform(int32_t flags) {
        int32_t out{ (flags & LSF_DONT_RESOLVE_REFERENCES) ? RTLD_LAZY : RTLD_NOW };
        return out;
    }

    void* GetModuleOfAddress(const void* address) {
        ModuleRange range{ FindModule(address, nullptr, false) };
        return range.found ? (void*)range.base : nullptr;
    }

    void* GetModulePointer(const char* mod) {
        if (!mod) {
            return BaseHandle();
        }
        return GetLibBase(mod);
    }

    void* BaseHandle() {
        static void* base{ (void*)FindModule(nullptr, nullptr, true).base };
        return base;
    }

    byte* BasePtr() { return (byte*)BaseHandle(); }

    void** GetImportAddrTableEntry(const char*, const char*) {
        // no IAT on ELF
        return nullptr;
    }

    void* GetFunctionAddress(void* mod, const char* name) {
        Dl_info info{};
        void* handle{ RTLD_DEFAULT };
        if (mod && dladdr(mod, &info) && info.dli_fname) {
            handle = dlopen(info.dli_fname, RTLD_LAZY | RTLD_NOLOAD);
        }
        void* sym{ dlsym(handle, name) };
        if (handle != RTLD_DEFAULT && handle) {
            dlclose(handle);
        }
        return sym;
    }

    void* GetLibBase(const char* lib) {
        ModuleRange range{ FindModule(nullptr, lib, false) };
        return range.found ? (void*)range.base : nullptr;
    }

    void* LoadShared(const char* lib, int32_t flags) {
        void* handle{ dlopen(lib, LoadSharedFlagsToPlatform(flags) | RTLD_GLOBAL) };
        if (!handle) {
            return nullptr;
        }
        // return the base to be consistent with GetLibBase
        void* base{ GetLibBase(lib) };
        return base ? base : handle;
    }

    void* LoadSystemShared(const char* lib, int32_t flags) { return LoadShared(lib, flags); }

    bool FreeShared(void* lib) {
        Dl_info info{};
        if (!lib || !dladdr(lib, &info) || !info.dli_fname) {
            return false;
        }
        void* handle{ dlopen(info.dli_fname, RTLD_LAZY | RTLD_NOLOAD) };
        if (!handle) {
            return false;
        }
        // one for the NOLOAD handle, one for the load
        dlclose(handle);
        return dlclose(handle) == 0;
    }

    void* GetAddressOfEntryPoint(void* lib) {
        ModuleRange range{ ModuleFromHandle(lib) };
        if (!range.found || !range.base) {
            return nullptr;
        }
        const ElfW(Ehdr) * ehdr{ (const ElfW(Ehdr)*)range.base };
        if (memcmp(ehdr->e_ident, ELFMAG, SELFMAG)) {
            return nullptr;
        }
        // the program is a PIE, the entry is relative to the base. A non PIE has a null base.
        return (void*)(range.base + ehdr->e_entry);
    }

    std::vector<void*> GetTLSAddresses(void*) { return {}; }

    const char* GetSharedName(void* hmod) {
        if (!hmod) {
            return "";
        }
        ModuleRange range{ ModuleFromHandle(hmod) };
        size_t last{ range.path.find_last_of('/') };
        if (last == std::string::npos) {
            return utils::va("%s", range.path.c_str());
        }
        return utils::va("%s", range.path.c_str() + last + 1);
    }

    const char* GetSharedPath(void* hmod) {
        if (!hmod) {
            return "";
        }
        return utils::va("%s", ModuleFromHandle(hmod).path.c_str());
    }

    const char* GetDebugPath(void*) { return nullptr; }

    std::vector<const char*> GetIATModules(const hook::library::Library&) { return {}; }

    void PatchIAT(hook::library::Library&) {}

    ModuleInformation& ModuleInformationTmp(void* mod) {
        thread_local LinuxModuleInformation tmp{};
        tmp.range = ModuleFromHandle(mod);
        return tmp;
    }

    //////////////////////// Memory functions

    void WriteMemSafe(void* dest, const void* src, size_t len) {
        int prot{ GetProtection(dest) };
        if (prot < 0) {
            throw std::runtime_error(utils::va("Can't write memory at %p: not mapped", dest));
        }
        if (!Protect(dest, len, PROT_READ | PROT_WRITE | PROT_EXEC)) {
            throw std::runtime_error(utils::va("Can't change the protection of %p", dest));
        }
        memcpy(dest, src, len);
        Protect(dest, len, prot);
        __builtin___clear_cache((char*)dest, (char*)dest + len);
    }

    bool ReadMemorySafe(void* location, void* buffer, size_t size) {
        iovec local{ buffer, size };
        iovec remote{ location, size };
        ssize_t read{ process_vm_readv(getpid(), &local, 1, &remote, 1, 0) };
        return read == (ssize_t)size;
    }

    void* GetRelativeMemorySafe(void* location) {
        // the relative offset is signed, it is relative to the end of the offset
        int32_t rloc{};
        if (!ReadMemorySafe(location, &rloc, sizeof(rloc))) {
            return nullptr;
        }
        return (byte*)location + sizeof(rloc) + rloc;
    }

    void* AllocateNearPage(void* location) {
        uint64_t pageSize{ PageSize() };
        uint64_t startPage{ (uint64_t)location & ~(pageSize - 1) };
        constexpr uint64_t MAX_DISTANCE{ 0x7FFFFF00 };

        for (uint64_t pageOffset{ 1 };; pageOffset++) {
            uint64_t byteOffset{ pageOffset * pageSize };
            if (byteOffset > MAX_DISTANCE) {
                throw std::runtime_error(utils::va("Can't allocate near page %p", location));
            }
            uint64_t candidates[2]{ startPage + byteOffset, startPage > byteOffset ? startPage - byteOffset : 0 };
            for (uint64_t candidate : candidates) {
                if (!candidate) {
                    continue;
                }
                void* out{ mmap(
                    (void*)candidate,
                    pageSize,
                    PROT_READ | PROT_WRITE | PROT_EXEC,
                    MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE,
                    -1,
                    0
                ) };
                if (out != MAP_FAILED) {
                    if ((uint64_t)out == candidate) {
                        return out;
                    }
                    // the kernel doesn't know the flag and used the address as a hint
                    munmap(out, pageSize);
                }
            }
        }
    }

    void* AllocateNear(void* location, size_t size) {
        std::lock_guard lg{ NearMutex() };
        std::vector<NearContainer>& nearPool{ NearPool() };
        for (NearContainer& container : nearPool) {
            if (container.CanAllocateClose(location, size)) {
                return container.Allocate(size);
            }
        }
        size_t pageSize{ PageSize() };
        if (pageSize < size) {
            throw std::runtime_error(
                utils::va("Can't allocate near %p of size 0x%llx: too big (0x%llx max)", location, size, pageSize)
            );
        }
        void* page{ AllocateNearPage(location) };
        nearPool.emplace_back(page, pageSize);
        return nearPool.back().Allocate(size);
    }

    bool IsInsideNearContainer(const void* location) {
        std::lock_guard lg{ NearMutex() };
        for (const NearContainer& container : NearPool()) {
            if (container.IsInside(location)) {
                return true;
            }
        }
        return false;
    }

    void DumpMemory(void* location, size_t size) {
        byte* b{ (byte*)location };
        for (size_t i{}; i < size;) {
            std::stringstream ss{};
            for (size_t j{}; j < 8 && i < size; j++, i++) {
                ss << std::setw(2) << std::setfill('0') << std::hex << (int)b[i] << " ";
            }
            LOG_DEBUG("{}", ss.str());
        }
    }

    void CreateDetour(void**, void*) { throw std::runtime_error("Detours aren't supported on this platform"); }

    void ClearDetour(void*, void*) { throw std::runtime_error("Detours aren't supported on this platform"); }

    std::vector<MemoryRegion> EnumerateMemoryRegions(void* mod) {
        ModuleRange range{ ModuleFromHandle(mod) };
        std::vector<MemoryRegion> regions{};
        if (!range.found) {
            return regions;
        }
        std::ifstream maps{ "/proc/self/maps" };
        std::string line{};
        while (std::getline(maps, line)) {
            uintptr_t lo{};
            uintptr_t hi{};
            char perms[8]{};
            if (sscanf(line.c_str(), "%lx-%lx %7s", &lo, &hi, perms) != 3) {
                continue;
            }
            if (lo < range.base || lo >= range.base + range.size) {
                continue;
            }
            regions.push_back(MemoryRegion{ (uint8_t*)lo, hi - lo, perms[0] == 'r' });
        }
        return regions;
    }

    //////////////////////// Error functions

    void DumpStackTraceFrom(core::logs::loglevel level, const void*) {
        void* frames[64]{};
        int count{ backtrace(frames, ACTS_ARRAYSIZE(frames)) };
        char** symbols{ backtrace_symbols(frames, count) };
        for (int i{}; i < count; i++) {
            core::logs::log(level, "", 0, std::format("{} {}", i, symbols ? symbols[i] : "?"));
        }
        free(symbols);
    }

    void InstallErrorHooks(bool) {
        hook::error::GetErrorConfig().mainThread = (uint32_t)gettid();
        for (int sig : { SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT }) {
            signal(sig, SignalHandler);
        }
    }

    void InitSymLink() {}

    void RefreshSymLink() {}

    bool ResolveFileLine(void*, const char**, size_t*) { return false; }

    uint32_t GetLastPlatformError() { return (uint32_t)errno; }

    bool IsPlatformDebuggerPresent() {
        std::ifstream status{ "/proc/self/status" };
        std::string line{};
        while (std::getline(status, line)) {
            if (line.starts_with("TracerPid:")) {
                return std::atoi(line.c_str() + 10) != 0;
            }
        }
        return false;
    }

    //////////////////////// Process functions

    uint32_t GetCurrentPid() { return (uint32_t)getpid(); }

    bool CreatePlatformProcess(char* cmd, bool) {
        // the child inherits stdin/stdout/stderr, so it is always attached to the console of the parent
        char* argv[]{ (char*)"/bin/sh", (char*)"-c", cmd, nullptr };
        pid_t pid{};
        if (posix_spawn(&pid, "/bin/sh", nullptr, nullptr, argv, environ) != 0) {
            return false;
        }
        // reap the child when it ends to avoid leaving a zombie process
        std::thread([pid]() { waitpid(pid, nullptr, 0); }).detach();
        return true;
    }

    //////////////////////// Special

    bool PlatformConsoleAllowColor() {
        const char* term{ getenv("TERM") };
        return isatty(STDOUT_FILENO) && term && strcmp(term, "dumb");
    }

    bool InfoMessageBox(const char* title, const char* text, bool, bool error) {
        (error ? std::cerr : std::cout) << title << ": " << text << std::endl;
        return true;
    }

    bool GetComputerInfoName(char* name, size_t nameSize) { return gethostname(name, nameSize) == 0; }

    std::string WStrToStr(const std::wstring& wstr) {
        // wchar_t is UTF-32 on this platform
        std::string out{};
        out.reserve(wstr.size());
        for (wchar_t wc : wstr) {
            uint32_t c{ (uint32_t)wc };
            if (c < 0x80) {
                out.push_back((char)c);
            } else if (c < 0x800) {
                out.push_back((char)(0xC0 | (c >> 6)));
                out.push_back((char)(0x80 | (c & 0x3F)));
            } else if (c < 0x10000) {
                out.push_back((char)(0xE0 | (c >> 12)));
                out.push_back((char)(0x80 | ((c >> 6) & 0x3F)));
                out.push_back((char)(0x80 | (c & 0x3F)));
            } else {
                out.push_back((char)(0xF0 | (c >> 18)));
                out.push_back((char)(0x80 | ((c >> 12) & 0x3F)));
                out.push_back((char)(0x80 | ((c >> 6) & 0x3F)));
                out.push_back((char)(0x80 | (c & 0x3F)));
            }
        }
        return out;
    }

    std::wstring StrToWStr(const std::string& str) {
        std::wstring out{};
        out.reserve(str.size());
        for (size_t i{}; i < str.size();) {
            uint8_t b{ (uint8_t)str[i] };
            uint32_t c{};
            size_t extra{};
            if (b < 0x80) {
                c = b;
            } else if ((b & 0xE0) == 0xC0) {
                c = b & 0x1F;
                extra = 1;
            } else if ((b & 0xF0) == 0xE0) {
                c = b & 0x0F;
                extra = 2;
            } else if ((b & 0xF8) == 0xF0) {
                c = b & 0x07;
                extra = 3;
            } else {
                // invalid, keep the byte
                c = b;
            }
            i++;
            for (size_t j{}; j < extra && i < str.size(); j++, i++) {
                c = (c << 6) | ((uint8_t)str[i] & 0x3F);
            }
            out.push_back((wchar_t)c);
        }
        return out;
    }

    std::filesystem::path GetProgDir() {
        std::error_code ec{};
        std::filesystem::path exe{ std::filesystem::read_symlink("/proc/self/exe", ec) };
        return ec ? std::filesystem::current_path() : exe.parent_path();
    }
} // namespace platform
#endif
