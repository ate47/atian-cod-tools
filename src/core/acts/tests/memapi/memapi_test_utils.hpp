#pragma once
#if _WIN32
#include <Windows.h>
#include <utils/memapi.hpp>

namespace memapi_test {
    constexpr const char* TEST_EXE_NAME = "test-memapi-exe.exe";

    /*
     * Start the test process (src/exe/test-memapi-exe) and read its addresses, the process is stopped by closing its
     * standard input and then killed if required when the object is destroyed.
     */
    class ChildProcess {
        HANDLE process{};
        HANDLE stdinWrite{};
        HANDLE stdoutRead{};
        DWORD pid{};
        std::unordered_map<std::string, uintptr_t> addresses{};

      public:
        ChildProcess() {}
        ~ChildProcess() { Stop(); }
        ChildProcess(const ChildProcess&) = delete;
        ChildProcess& operator=(const ChildProcess&) = delete;

        static std::filesystem::path GetExePath() { return utils::GetProgDir() / TEST_EXE_NAME; }

        // is the executable of the process available
        static bool Available() { return std::filesystem::exists(GetExePath()); }

        /*
         * Start the process and wait for its addresses
         * @return if the process started and is ready
         */
        bool Start() {
            SECURITY_ATTRIBUTES sa{ sizeof(sa), nullptr, TRUE };
            HANDLE outRead{};
            HANDLE outWrite{};
            HANDLE inRead{};
            HANDLE inWrite{};

            if (!CreatePipe(&outRead, &outWrite, &sa, 0) || !CreatePipe(&inRead, &inWrite, &sa, 0)) {
                return false;
            }
            // the parent sides are not inherited
            SetHandleInformation(outRead, HANDLE_FLAG_INHERIT, 0);
            SetHandleInformation(inWrite, HANDLE_FLAG_INHERIT, 0);

            STARTUPINFOW si{};
            si.cb = sizeof(si);
            si.dwFlags = STARTF_USESTDHANDLES;
            si.hStdInput = inRead;
            si.hStdOutput = outWrite;
            si.hStdError = outWrite;

            std::wstring cmd{ L"\"" + GetExePath().wstring() + L"\"" };
            PROCESS_INFORMATION pi{};
            BOOL created{ CreateProcessW(
                nullptr,
                cmd.data(),
                nullptr,
                nullptr,
                TRUE,
                CREATE_NO_WINDOW,
                nullptr,
                nullptr,
                &si,
                &pi
            ) };

            // the child sides are only used by the child
            CloseHandle(inRead);
            CloseHandle(outWrite);

            if (!created) {
                CloseHandle(outRead);
                CloseHandle(inWrite);
                return false;
            }

            CloseHandle(pi.hThread);
            process = pi.hProcess;
            pid = pi.dwProcessId;
            stdinWrite = inWrite;
            stdoutRead = outRead;

            return ReadAddresses();
        }

        // stop the process
        void Stop() {
            if (stdinWrite) {
                CloseHandle(stdinWrite);
                stdinWrite = nullptr;
            }
            if (process) {
                if (WaitForSingleObject(process, 3000) != WAIT_OBJECT_0) {
                    TerminateProcess(process, 1);
                    WaitForSingleObject(process, 3000);
                }
                CloseHandle(process);
                process = nullptr;
            }
            if (stdoutRead) {
                CloseHandle(stdoutRead);
                stdoutRead = nullptr;
            }
        }

        // wait for the end of the process
        bool WaitExit(DWORD timeoutMs) const {
            return process && WaitForSingleObject(process, timeoutMs) == WAIT_OBJECT_0;
        }

        DWORD GetPid() const { return pid; }

        // a copy of the process handle, the owner has to close it
        HANDLE DuplicateProcessHandle() const {
            HANDLE dup{};
            if (!DuplicateHandle(
                    GetCurrentProcess(),
                    process,
                    GetCurrentProcess(),
                    &dup,
                    0,
                    FALSE,
                    DUPLICATE_SAME_ACCESS
                )) {
                return nullptr;
            }
            return dup;
        }

        // address of an element of the process
        uintptr_t Address(const std::string& name) const {
            std::unordered_map<std::string, uintptr_t>::const_iterator it{ addresses.find(name) };
            return it == addresses.end() ? 0 : it->second;
        }

      private:
        bool ReadAddresses() {
            std::string output{};
            ULONGLONG start{ GetTickCount64() };

            while (GetTickCount64() - start < 10000) {
                DWORD available{};
                if (PeekNamedPipe(stdoutRead, nullptr, 0, nullptr, &available, nullptr) && available) {
                    char buffer[0x200];
                    DWORD read{};
                    if (ReadFile(stdoutRead, buffer, sizeof(buffer), &read, nullptr) && read) {
                        output.append(buffer, read);
                    }
                    if (output.find("READY\n") != std::string::npos || output.find("READY\r\n") != std::string::npos) {
                        break;
                    }
                    continue;
                }
                if (WaitForSingleObject(process, 0) == WAIT_OBJECT_0) {
                    return false; // the process stopped
                }
                Sleep(10);
            }

            if (output.find("READY") == std::string::npos) {
                return false;
            }

            // name=address lines
            std::istringstream is{ output };
            std::string line{};
            while (std::getline(is, line)) {
                if (!line.empty() && line.back() == '\r') {
                    line.pop_back();
                }
                size_t sep{ line.find('=') };
                if (sep == std::string::npos) {
                    continue;
                }
                addresses[line.substr(0, sep)] = (uintptr_t)std::strtoull(line.c_str() + sep + 1, nullptr, 16);
            }
            return true;
        }
    };
} // namespace memapi_test
#endif