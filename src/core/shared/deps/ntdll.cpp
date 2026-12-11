#include <includes_shared.hpp>
#ifdef _WIN32
#include <deps/ntdll.hpp>

namespace deps::ntdll {
    NtDll& NtDll::GetInstance() {
        static NtDll nt;
        return nt;
    }
} // namespace deps::ntdll
#endif
