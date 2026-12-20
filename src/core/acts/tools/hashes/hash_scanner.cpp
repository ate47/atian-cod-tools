#include <includes.hpp>
#include <core/memory_allocator.hpp>
#include <core/config.hpp>
#include <cli/cli_options.hpp>
#ifdef _WIN32
#include <tools/tools_nui.hpp>
#endif
#include <tools/hashes/hash_scanner.hpp>
#include <tools/hashes/hash.hpp>
#include "text_expand.hpp"
#include <regex>
#include <future>
#include <BS_thread_pool.hpp>
#include <actslib/profiler.hpp>
#include <actscli.hpp>
#include <xxhash.h>
#include <deps/scobalula_wni.hpp>
#include <deps/dzporter_cdb.hpp>

namespace tool::hash::scanner {

    void
    ScanHashes(const std::vector<std::filesystem::path>& files, std::unordered_set<uint64_t>& hashes, uint64_t mask) {
        static std::regex pattern{
            "(hash|file|var|function|namespace|event|script|class|_id|x64)[:_]([0-9a-fA-F]{1,16})"
        };

        BS::thread_pool pool{};
        std::mutex mtx{};

        actslib::profiler::Profiler profiler{ "scan hashes" };

        profiler.PushSection("Scan");
        for (const std::filesystem::path& p : files) {
            pool.detach_task([p, &mtx, &hashes, mask] {
                std::unordered_set<uint64_t> read{};
                std::string fns{ p.string() };
                auto nrbegin = std::sregex_iterator(fns.begin(), fns.end(), pattern);
                auto nrend = std::sregex_iterator();
                for (std::sregex_iterator it = nrbegin; it != nrend; ++it) {
                    std::smatch match = *it;
                    read.insert(std::stoull(match[2].str(), nullptr, 16));
                }

                std::string buffer{};
                if (!utils::ReadFile(p, buffer)) {
                    LOG_ERROR("Can't read file {}.", p.string());
                    return;
                }
                auto rbegin = std::sregex_iterator(buffer.begin(), buffer.end(), pattern);
                auto rend = std::sregex_iterator();
                for (std::sregex_iterator it = rbegin; it != rend; ++it) {
                    std::smatch match = *it;

                    read.insert(std::stoull(match[2].str(), nullptr, 16) & mask);
                }

                {
                    std::lock_guard lg{ mtx };
                    hashes.insert(read.begin(), read.end());
                }
            });
        }
        profiler.PopSection();
        profiler.PushSection("Wait");
        pool.wait();
        profiler.PopSection();
        if (core::logs::getlevel() == core::logs::LVL_TRACE) {
            profiler.WriteToStr(std::cout);
        }
    }
    uint64_t ReadVmHashes(const char* n) {
        struct VmHashName {
            const char* name;
            uint64_t hashes;
        };

        static const VmHashName names[]{
            { "bo4scr", HASH_BLACKOPS4SCR },
            { "bo3", HASH_BLACKOPS3 },
            { "bo4", HASH_BLACKOPS4 },
            { "bo6", HASH_BLACKOPS6 },
            { "bo6sp", HASH_BLACKOPS6_SP },
            { "bo6scr", HASH_SCR_T10 },
            { "bo7scr", HASH_SCR_T10 },
            { "bo7", HASH_BLACKOPS7 },
            { "bo6spscr", HASH_SCR_T10_SP },
            { "iwscr", HASH_SCR_JUP },
            { "iwres", HASH_RES },
            { "iwdvar", HASH_DVAR },
            { "iwomnvar", HASH_OMNVAR },
            { "bo6all", HASH_BLACKOPS6_SP | HASH_BLACKOPS6 },
            { "iw", HASH_IW },
            { "FNVA", HASH_FNVA },
            { "x64", HASH_FNVA },
            { "FNVA32", HASH_FNVA32 },
            { "x32", HASH_FNVA32 },
            { "prime", HASH_PRIME },
            { "djb2", HASH_DJB2 },
            { "kvp", HASH_KVP },
            { "all", HASH_ALL },
            { "all32", HASH_ALL32 },
            { "none", {} },
        };

        std::string c{ n };

        size_t idx{};
        uint64_t k{};

        while (idx < c.size()) {
            while (c[idx] == ',') {
                idx++;
                if (idx == c.size())
                    goto endLoop; // end
            }

            size_t next{ c.find(',', idx) };

            if (next == std::string::npos) {
                next = c.size() + 1;
            } else {
                c[next] = 0;
            }

            const char* cfg{ &c[idx] };

            for (const VmHashName& entry : names) {
                if (!_strcmpi(cfg, entry.name)) {
                    k |= entry.hashes;
                }
            }

            idx = next + 1;
        }
    endLoop:

        if (k) {
            return k;
        }

        LOG_WARNING("Invalid name {}, use all hashes", n);
        return HASH_ALL;
    }

    inline bool UseFunc(uint64_t funcs, VmHashes hash) { return (funcs & hash) != 0; }

    bool ValidateTestHashes(uint64_t funcs, const char* str, uint64_t hash, uint64_t mask) {
        hash &= mask;

        return UseFunc(funcs, HASH_FNVA) && (::hash::Hash64A(str) & mask) == hash ||
               UseFunc(funcs, HASH_FNVA32) && (::hash::HashX32(str) & mask) == hash ||
               UseFunc(funcs, HASH_PRIME) && (::hash::HashPrime(str) & mask) == hash ||
               UseFunc(funcs, HASH_DJB2) && (::hash::HashDJB2(str) & mask) == hash ||
               UseFunc(funcs, HASH_SCR_T10) && (::hash::HashT10Scr(str) & mask) == hash ||
               UseFunc(funcs, HASH_SCR_T10_SP) && (::hash::HashT10ScrSP(str) & mask) == hash ||
               UseFunc(funcs, HASH_OMNVAR) && (::hash::HashT10OmnVar(str) & mask) == hash ||
               UseFunc(funcs, HASH_SCR_T89) && (::hash::HashT89Scr(str) & mask) == hash ||
               UseFunc(funcs, HASH_T7) && (::hash::HashT7(str) & mask) == hash ||
               UseFunc(funcs, HASH_SCR_JUP) && (::hash::HashJupScr(str) & mask) == hash ||
               UseFunc(funcs, HASH_RES) && (::hash::HashIWAsset(str) & mask) == hash ||
               UseFunc(funcs, HASH_DVAR) && (::hash::HashIWDVar(str) & mask) == hash;
    }

    std::vector<const char*> ReadDict(std::filesystem::path file, std::string& store, bool cleanString) {
        store = utils::ReadFile<std::string>(file);
        size_t offset{};
        std::vector<const char*> dict{};
        while (offset < store.length()) {
            char* str{ &store[offset] };
            if (*str == '\r' || *str == '\n') {
                offset++;
                continue; // empty line
            }

            size_t next{ store.find_first_of("\n\r", offset) };
            if (next != std::string::npos) {
                store[next] = 0;
            } else {
                next = store.length();
            }

            if (cleanString) {
                utils::MapString(str, [](char c) -> char {
                    if (c == '\\') {
                        return '/';
                    }
                    return tolower(c);
                });
            }

            dict.push_back(str);

            offset = next + 1;
        }

        return dict;
    }

    std::vector<std::filesystem::path> GetHashFiles(const std::filesystem::path& path) {
        std::vector<std::filesystem::path> files{};

        LOG_TRACE("Load file(s)...");
        utils::GetFileRecurse(path, files, [](const std::filesystem::path& p) {
            std::string name = p.string();
            return name.ends_with(".gsc") || name.ends_with(".csc") || name.ends_with(".csv") ||
                   name.ends_with(".tsv") || name.ends_with(".dec.lua") || name.ends_with(".txt") ||
                   name.ends_with(".ddl") || name.ends_with(".ddldef") || name.ends_with(".json");
        });

        return files;
    }
    namespace {

        int strscan(int argc, const char* argv[]) {
            cli::options::CliOptions opts{};
            bool help{};
            bool append{};
            bool allFiles{};
            const char* regex{ "([0-9a-zA-Z_]+)" };
            opts.addOption(&help, "show help", "--help", "", "-h")
                .addOption(&append, "append to file", "--append", "", "-a")
                .addOption(&allFiles, "all files", "--all", "", "-A")
                .addOption(&regex, "regex", "--regex", " [regex]", "-r");

            if (!opts.ComputeOptions(2, argc, argv) || help || opts.NotEnoughParam(2)) {
                opts.PrintOptions();
                return help ? tool::OK : tool::BAD_USAGE;
            }

            std::vector<std::filesystem::path> files;
            if (allFiles) {
                utils::GetFileRecurse(opts[0], files);
            } else {
                files = GetHashFiles(opts[0]);
            }
            LOG_TRACE("{} file(s) loaded...", files.size());

            std::regex pattern{ regex };

            utils::OutFileCE os{ opts[1], true, append ? std::ios::out | std::ios::app : std::ios::out };

            std::unordered_set<uint64_t> hashes{};

            for (const std::filesystem::path& path : files) {
                std::string str{ utils::ReadFile<std::string>(path) };
                auto nrbegin = std::sregex_iterator(str.begin(), str.end(), pattern);
                auto nrend = std::sregex_iterator();
                for (std::sregex_iterator it = nrbegin; it != nrend; ++it) {
                    std::smatch match = *it;
                    std::string sh{ match[1] };
                    uint64_t ho;
                    if (::hash::TryHashPattern(sh.data(), ho))
                        continue;
                    uint64_t h{ ::hash::Hash64(sh) };

                    if (hashes.contains(h)) {
                        continue;
                    } else {
                        hashes.insert(h);
                    }

                    os << utils::LowerCase(sh.data()) << "\n";
                }
            }

            LOG_INFO("dump into {}", opts[1]);

            return tool::OK;
        }

        int strmerge(int argc, const char* argv[]) {
            if (tool::NotEnoughParam(argc, 2)) {
                return tool::BAD_USAGE;
            }
            const char* out{ argv[argc - 1] };
            utils::OutFileCE os{ argv[argc - 1], true };
            std::unordered_set<uint64_t> hashes{};

            for (size_t i = 2; i < argc - 1; i++) {
                std::string store{ utils::ReadFile<std::string>(argv[i]) };
                LOG_INFO("reading {} with {} char(s)...", argv[i], store.length());
                size_t offset{};
                while (offset < store.length()) {
                    char* str{ &store[offset] };
                    if (*str == '\r' || *str == '\n') {
                        offset++;
                        continue; // empty line
                    }

                    size_t next{ store.find_first_of("\n\r", offset) };
                    if (next != std::string::npos) {
                        store[next] = 0;
                    } else {
                        next = store.length();
                    }

                    uint64_t h{ ::hash::Hash64(str) };
                    if (!hashes.contains(h)) {
                        hashes.insert(h);
                        os << utils::LowerCase(str) << "\n";
                    }

                    offset = next + 1;
                }
            }

            LOG_INFO("dump {} string(s) into {}", hashes.size(), argv[argc - 1]);

            return tool::OK;
        }

        int hashscan(int argc, const char* argv[]) {
            if (argc < 4) {
                return tool::BAD_USAGE;
            }
            std::vector<std::filesystem::path> files{ GetHashFiles(argv[2]) };
            LOG_TRACE("{} file(s) loaded...", files.size());

            std::unordered_set<uint64_t> hashes{};
            ScanHashes(files, hashes);

            LOG_INFO("Find {} hash(es)", hashes.size());

            std::ofstream output{ argv[3] };

            if (!output) {
                LOG_ERROR("Can't open {}", argv[3]);
                return tool::BASIC_ERROR;
            }

            for (uint64_t h : hashes) {
                output << "hash_" << std::hex << h << "\n";
            }

            output.close();

            LOG_INFO("Dump into {}", argv[3]);

            return tool::OK;
        }

        int scanlookup(int argc, const char* argv[]) {
            if (argc < 4) {
                return tool::BAD_USAGE;
            }
            std::vector<std::filesystem::path> files{ GetHashFiles(argv[2]) };
            LOG_TRACE("{} file(s) loaded...", files.size());

            std::unordered_set<uint64_t> hashes{};
            ScanHashes(files, hashes);

            LOG_INFO("Find {} hash(es)", hashes.size());

            std::ofstream output{ argv[3] };

            if (!output) {
                LOG_ERROR("Can't open {}", argv[3]);
                return tool::BASIC_ERROR;
            }

            hashutils::ReadDefaultFile();

            for (uint64_t h : hashes) {
                const char* ptr{ hashutils::ExtractPtr(h) };
                if (ptr) {
                    output << std::hex << h << "," << ptr << "\n";
                }
            }

            output.close();

            LOG_INFO("Dump into {}", argv[3]);

            return tool::OK;
        }

        class HashData : public AbstractHashData {
          public:
            std::unordered_set<uint64_t> hashes{};
            std::mutex mtx{};
            const char* prefix{};
            const char* suffix{};
            const char* dict{ hash::text_expand::cdict };
            size_t dictSize{ sizeof(hash::text_expand::cdict) - 1 };

            using AbstractHashData::AbstractHashData;

            inline void TestHash(uint64_t v, const char* str) {
                auto it = hashes.find(v & hashutils::MASK60);
                if (it != hashes.end()) {
                    std::lock_guard lg{ mtx };
                    output << std::hex << v << "," << (prefix ? prefix : "") << str << (suffix ? suffix : "")
                           << std::endl;
                    LOG_INFO("{:x},{}{}{}", v, (prefix ? prefix : ""), str, (suffix ? suffix : ""));
                    found++;
                }
            }

            inline void TestHashes(const char* str) {
                if (UseFunc(HASH_FNVA))
                    TestHash(::hash::Hash64A(str), str);
                if (UseFunc(HASH_FNVA32))
                    TestHash(::hash::HashX32(str), str);
                if (UseFunc(HASH_PRIME))
                    TestHash(::hash::HashPrime(str), str);
                if (UseFunc(HASH_DJB2))
                    TestHash(::hash::HashDJB2(str), str);
                if (UseFunc(HASH_SCR_T10))
                    TestHash(::hash::HashT10Scr(str), str);
                if (UseFunc(HASH_SCR_T10_SP))
                    TestHash(::hash::HashT10ScrSP(str), str);
                if (UseFunc(HASH_OMNVAR))
                    TestHash(::hash::HashT10OmnVar(str), str);
                if (UseFunc(HASH_SCR_T89))
                    TestHash(::hash::HashT89Scr(str), str);
                if (UseFunc(HASH_T7))
                    TestHash(::hash::HashT7(str), str);
                if (UseFunc(HASH_SCR_JUP))
                    TestHash(::hash::HashJupScr(str), str);
                if (UseFunc(HASH_RES))
                    TestHash(::hash::HashIWAsset(str), str);
                if (UseFunc(HASH_DVAR))
                    TestHash(::hash::HashIWDVar(str), str);
            }

            inline void TestHashes(const char* str, const char* prefix, const char* suffix) {
                if (UseFunc(HASH_FNVA))
                    TestHash(::hash::Hash64A(suffix, ::hash::Hash64A(str, ::hash::Hash64A(prefix))), str);
                if (UseFunc(HASH_FNVA32))
                    TestHash(::hash::HashX32(suffix, ::hash::HashX32(str, ::hash::HashX32(prefix))), str);
                if (UseFunc(HASH_PRIME))
                    TestHash(::hash::HashPrime(suffix, ::hash::HashPrime(str, ::hash::HashPrime(prefix))), str);
                if (UseFunc(HASH_DJB2))
                    TestHash(::hash::HashDJB2(suffix, ::hash::HashDJB2(str, ::hash::HashDJB2(prefix))), str);
                if (UseFunc(HASH_SCR_T10))
                    TestHash(::hash::HashT10Scr(suffix, ::hash::HashT10Scr(str, ::hash::HashT10Scr(prefix))), str);
                if (UseFunc(HASH_SCR_T10_SP))
                    TestHash(
                        ::hash::HashT10ScrSPPost(
                            ::hash::HashT10ScrSPPre(
                                suffix,
                                ::hash::HashT10ScrSPPre(str, ::hash::HashT10ScrSPPre(prefix))
                            )
                        ),
                        str
                    );
                if (UseFunc(HASH_OMNVAR))
                    TestHash(
                        ::hash::HashT10OmnVar(suffix, ::hash::HashT10OmnVar(str, ::hash::HashT10OmnVar(prefix))),
                        str
                    );
                if (UseFunc(HASH_SCR_T89))
                    TestHash(
                        ::hash::HashT89ScrPost(
                            ::hash::HashT89ScrPre(suffix, ::hash::HashT89ScrPre(str, ::hash::HashT89ScrPre(prefix)))
                        ),
                        str
                    );
                if (UseFunc(HASH_T7))
                    TestHash(
                        ::hash::HashT7Post(
                            ::hash::HashT7Pre(suffix, ::hash::HashT7Pre(str, ::hash::HashT7Pre(prefix)))
                        ),
                        str
                    );
                if (UseFunc(HASH_SCR_JUP))
                    TestHash(::hash::HashJupScr(suffix, ::hash::HashJupScr(str, ::hash::HashJupScr(prefix))), str);
                if (UseFunc(HASH_RES))
                    TestHash(::hash::HashIWAsset(suffix, ::hash::HashIWAsset(str, ::hash::HashIWAsset(prefix))), str);
                if (UseFunc(HASH_DVAR))
                    TestHash(::hash::HashIWDVar(suffix, ::hash::HashIWDVar(str, ::hash::HashIWDVar(prefix))), str);
            }
            inline void TestHashesPref(const char* str, const char* prefix) {
                if (UseFunc(HASH_FNVA))
                    TestHash(::hash::Hash64A(str, ::hash::Hash64A(prefix)), str);
                if (UseFunc(HASH_FNVA32))
                    TestHash(::hash::HashX32(str, ::hash::HashX32(prefix)), str);
                if (UseFunc(HASH_PRIME))
                    TestHash(::hash::HashPrime(str, ::hash::HashPrime(prefix)), str);
                if (UseFunc(HASH_DJB2))
                    TestHash(::hash::HashDJB2(str, ::hash::HashDJB2(prefix)), str);
                if (UseFunc(HASH_SCR_T10))
                    TestHash(::hash::HashT10Scr(str, ::hash::HashT10Scr(prefix)), str);
                if (UseFunc(HASH_SCR_T10_SP))
                    TestHash(
                        ::hash::HashT10ScrSPPost(::hash::HashT10ScrSPPre(str, ::hash::HashT10ScrSPPre(prefix))),
                        str
                    );
                if (UseFunc(HASH_OMNVAR))
                    TestHash(::hash::HashT10OmnVar(str, ::hash::HashT10OmnVar(prefix)), str);
                if (UseFunc(HASH_SCR_T89))
                    TestHash(::hash::HashT89ScrPost(::hash::HashT89ScrPre(str, ::hash::HashT89ScrPre(prefix))), str);
                if (UseFunc(HASH_T7))
                    TestHash(::hash::HashT7Post(::hash::HashT7Pre(str, ::hash::HashT7Pre(prefix))), str);
                if (UseFunc(HASH_SCR_JUP))
                    TestHash(::hash::HashJupScr(str, ::hash::HashJupScr(prefix)), str);
                if (UseFunc(HASH_RES))
                    TestHash(::hash::HashIWAsset(str, ::hash::HashIWAsset(prefix)), str);
                if (UseFunc(HASH_DVAR))
                    TestHash(::hash::HashIWDVar(str, ::hash::HashIWDVar(prefix)), str);
            }
            inline void TestHashesSuff(const char* str, const char* suffix) {
                if (UseFunc(HASH_FNVA))
                    TestHash(::hash::Hash64A(suffix, ::hash::Hash64A(str)), str);
                if (UseFunc(HASH_FNVA32))
                    TestHash(::hash::HashX32(suffix, ::hash::HashX32(str)), str);
                if (UseFunc(HASH_PRIME))
                    TestHash(::hash::HashPrime(suffix, ::hash::HashPrime(str)), str);
                if (UseFunc(HASH_DJB2))
                    TestHash(::hash::HashDJB2(suffix, ::hash::HashDJB2(str)), str);
                if (UseFunc(HASH_SCR_T10))
                    TestHash(::hash::HashT10Scr(suffix, ::hash::HashT10Scr(str)), str);
                if (UseFunc(HASH_SCR_T10_SP))
                    TestHash(
                        ::hash::HashT10ScrSPPost(::hash::HashT10ScrSPPre(suffix, ::hash::HashT10ScrSPPre(str))),
                        str
                    );
                if (UseFunc(HASH_OMNVAR))
                    TestHash(::hash::HashT10OmnVar(suffix, ::hash::HashT10OmnVar(str)), str);
                if (UseFunc(HASH_SCR_T89))
                    TestHash(::hash::HashT89ScrPost(::hash::HashT89ScrPre(suffix, ::hash::HashT89ScrPre(str))), str);
                if (UseFunc(HASH_T7))
                    TestHash(::hash::HashT7Post(::hash::HashT7Pre(suffix, ::hash::HashT7Pre(str))), str);
                if (UseFunc(HASH_SCR_JUP))
                    TestHash(::hash::HashJupScr(suffix, ::hash::HashJupScr(str)), str);
                if (UseFunc(HASH_RES))
                    TestHash(::hash::HashIWAsset(suffix, ::hash::HashIWAsset(str)), str);
                if (UseFunc(HASH_DVAR))
                    TestHash(::hash::HashIWDVar(suffix, ::hash::HashIWDVar(str)), str);
            }
        };

        int hashbrute(int argc, const char* argv[]) {
            if (argc < 5) {
                return tool::BAD_USAGE;
            }

            HashData data{ argv[3], argv[4] };
            if (argc >= 6 && argv[5][0]) {
                data.prefix = argv[5];
                LOG_DEBUG("prefix: {}", data.prefix);
            }
            if (argc >= 7 && argv[6][0]) {
                data.suffix = argv[6];
                LOG_DEBUG("suffix: {}", data.suffix);
            }
            if (argc >= 8 && argv[7][0]) {
                data.dict = argv[7];
                data.dictSize = std::strlen(data.dict);
                LOG_DEBUG("dict: {}", data.dict);
            }

            LOG_TRACE("Load file(s)...");
            std::vector<std::filesystem::path> files{ GetHashFiles(argv[2]) };
            LOG_TRACE("{} file(s) loaded...", files.size());

            std::unordered_set<uint64_t> hashesTmp{};
            ScanHashes(files, hashesTmp);

            for (uint64_t h : hashesTmp) {
                data.hashes.insert(h & hashutils::MASK60);
            }

            LOG_INFO("Find {} hash(es)", data.hashes.size());
            if (!data.prefix && !data.suffix) {
                tool::hash::text_expand::GetDynamicAsync<HashData>(
                    ~0,
                    [](const char* str, HashData* data) { data->TestHashes(str); },
                    &data,
                    data.dict,
                    data.dictSize
                );
            } else if (data.prefix) {
                if (data.suffix) {
                    // prefix + suffix
                    tool::hash::text_expand::GetDynamicAsync<HashData>(
                        ~0,
                        [](const char* str, HashData* data) { data->TestHashes(str, data->prefix, data->suffix); },
                        &data,
                        data.dict,
                        data.dictSize
                    );
                } else {
                    // prefix only
                    tool::hash::text_expand::GetDynamicAsync<HashData>(
                        ~0,
                        [](const char* str, HashData* data) { data->TestHashesPref(str, data->prefix); },
                        &data,
                        data.dict,
                        data.dictSize
                    );
                }
            } else {
                // suffix only
                tool::hash::text_expand::GetDynamicAsync<HashData>(
                    ~0,
                    [](const char* str, HashData* data) { data->TestHashesSuff(str, data->suffix); },
                    &data,
                    data.dict,
                    data.dictSize
                );
            }

            return tool::OK;
        }

        class HashDataDict : public AbstractHashData {
          public:
            std::unordered_set<uint64_t> hashes{};
            std::unordered_set<uint64_t> done{};
            std::mutex mtx{};
            const char* prefix{};
            const char* suffix{};
            const char* mid{ "_" };

            using AbstractHashData::AbstractHashData;

            template<typename Func, bool prefix, bool suffix, bool midc>
            inline uint64_t HashMultiple(const char** str) {
                if (!*str) {
                    uint64_t base = 0;
                    if constexpr (prefix) {
                        base = Func::Hash(this->prefix);
                    }
                    if constexpr (suffix) {
                        base = Func::Hash(this->suffix, base);
                    }
                    return base;
                }
                uint64_t base;
                if constexpr (prefix) {
                    base = Func::Hash(*(str++), Func::Hash(this->prefix));
                } else {
                    base = Func::Hash(*(str++));
                }

                while (*(str)) {
                    base = Func::Hash(mid, base);
                    base = Func::Hash(*(str++), base);
                }

                if constexpr (suffix) {
                    base = Func::Hash(this->suffix, base);
                }

                return base;
            }

            template<typename Func, bool prefix, bool suffix, bool midc, bool prePost = false>
            inline void TestHash(VmHashes func, const char** str) {
                if (!UseFunc(func)) {
                    return;
                }
                uint64_t v = HashMultiple<Func, prefix, suffix, midc>(str);
                if constexpr (prePost) {
                    v = Func::HashPost(v);
                }
                auto it = hashes.find(v & hashutils::MASK60);
                if (it != hashes.end()) {
                    std::lock_guard lg{ mtx };
                    if (done.contains(v))
                        return;
                    done.insert(v);
                    found++;
                    std::ostringstream oss{};
                    if constexpr (prefix) {
                        oss << this->prefix;
                    }
                    if (*str) {
                        oss << *str;
                        while (*(++str)) {
                            if constexpr (midc)
                                oss << mid;
                            oss << *str;
                        }
                    }
                    if constexpr (suffix) {
                        oss << this->suffix;
                    }
                    std::string strs{ oss.str() };

                    {

                        output << std::hex << v << "," << strs << std::endl;
                        LOG_INFO("{:x},{}", v, strs);
                    }
                }
            }

            template<bool prefix, bool suffix, bool midc>
            inline void TestHashes(const char** str) {
                TestHash<HashFnv1a, prefix, suffix, midc>(HASH_FNVA, str);
                TestHash<HashFnv1a32, prefix, suffix, midc>(HASH_FNVA32, str);
                TestHash<HashPrime, prefix, suffix, midc>(HASH_PRIME, str);
                TestHash<HashDJB2, prefix, suffix, midc>(HASH_DJB2, str);
                TestHash<HashT10Scr, prefix, suffix, midc>(HASH_SCR_T10, str);
                TestHash<HashT10ScrSP, prefix, suffix, midc, true>(HASH_SCR_T10_SP, str);
                TestHash<HashT10OmnVar, prefix, suffix, midc>(HASH_OMNVAR, str);
                TestHash<HashT89Scr, prefix, suffix, midc, true>(HASH_SCR_T89, str);
                TestHash<HashT7, prefix, suffix, midc, true>(HASH_SCR_T89, str);
                TestHash<HashJupScr, prefix, suffix, midc>(HASH_SCR_JUP, str);
                TestHash<HashIWAsset, prefix, suffix, midc>(HASH_RES, str);
                TestHash<HashIWDVar, prefix, suffix, midc>(HASH_DVAR, str);
            }
        };

        int hashbrutedict(int argc, const char* argv[]) {
            if (argc < 6) {
                return tool::BAD_USAGE;
            }

            HashDataDict data{ argv[3], argv[4] };

            std::string dictBuffer;
            std::vector<const char*> dictVec{ ReadDict(argv[5], dictBuffer) };

            if (argc >= 7 && argv[6][0]) {
                data.prefix = argv[6];
                LOG_INFO("prefix: {}", data.prefix);
            }
            if (argc >= 8 && argv[7][0]) {
                data.suffix = argv[7];
                LOG_INFO("suffix: {}", data.suffix);
            }
            if (argc >= 9) {
                data.mid = argv[8];
                LOG_INFO("middle: {}", data.mid);
            }
            size_t maxLen{ std::string::npos };
            if (argc >= 10) {
                size_t count = (size_t)utils::ParseFormatInt(argv[9]);
                if (count) {
                    maxLen = 1;
                    for (size_t i = 0; i < count; i++) {
                        maxLen *= dictVec.size();
                    }
                    maxLen++;
                }
                LOG_INFO("count: {}", count);
            }

            std::vector<std::filesystem::path> files{ GetHashFiles(argv[2]) };
            LOG_TRACE("{} file(s) loaded...", files.size());

            std::unordered_set<uint64_t> hashesTmp{};
            ScanHashes(files, hashesTmp);

            for (uint64_t h : hashesTmp) {
                data.hashes.insert(h & hashutils::MASK60);
            }

            LOG_INFO("Find {} hash(es) for {} dict word(s)", data.hashes.size(), dictVec.size());

            if (data.prefix || data.suffix) {
                if (data.prefix && data.suffix) {
                    if (*data.mid) {
                        tool::hash::text_expand::GetDynamicAsyncDict<HashDataDict>(
                            maxLen,
                            [](const char** str, HashDataDict* data) { data->TestHashes<true, true, true>(str); },
                            dictVec.data(),
                            &data
                        );
                    } else {
                        tool::hash::text_expand::GetDynamicAsyncDict<HashDataDict>(
                            maxLen,
                            [](const char** str, HashDataDict* data) { data->TestHashes<true, true, false>(str); },
                            dictVec.data(),
                            &data
                        );
                    }
                } else if (data.suffix) {
                    if (*data.mid) {
                        tool::hash::text_expand::GetDynamicAsyncDict<HashDataDict>(
                            maxLen,
                            [](const char** str, HashDataDict* data) { data->TestHashes<false, true, true>(str); },
                            dictVec.data(),
                            &data
                        );
                    } else {
                        tool::hash::text_expand::GetDynamicAsyncDict<HashDataDict>(
                            maxLen,
                            [](const char** str, HashDataDict* data) { data->TestHashes<false, true, false>(str); },
                            dictVec.data(),
                            &data
                        );
                    }
                } else {
                    if (*data.mid) {
                        tool::hash::text_expand::GetDynamicAsyncDict<HashDataDict>(
                            maxLen,
                            [](const char** str, HashDataDict* data) { data->TestHashes<true, false, true>(str); },
                            dictVec.data(),
                            &data
                        );
                    } else {
                        tool::hash::text_expand::GetDynamicAsyncDict<HashDataDict>(
                            maxLen,
                            [](const char** str, HashDataDict* data) { data->TestHashes<true, false, false>(str); },
                            dictVec.data(),
                            &data
                        );
                    }
                }
            } else {
                if (*data.mid) {
                    tool::hash::text_expand::GetDynamicAsyncDict<HashDataDict>(
                        maxLen,
                        [](const char** str, HashDataDict* data) { data->TestHashes<false, false, true>(str); },
                        dictVec.data(),
                        &data
                    );
                } else {
                    tool::hash::text_expand::GetDynamicAsyncDict<HashDataDict>(
                        maxLen,
                        [](const char** str, HashDataDict* data) { data->TestHashes<false, false, false>(str); },
                        dictVec.data(),
                        &data
                    );
                }
            }

            return tool::OK;
        }

#ifdef _WIN32
        void hashscanner() {
            tool::nui::NuiUseDefaultWindow dw{};

            static char inPath[MAX_PATH + 1]{ 0 };
            static char outPath[MAX_PATH + 1]{ 0 };
            static char dictPath[MAX_PATH + 1]{ 0 };
            static char startStr[0x100]{ 0 };
            static char midStr[sizeof(startStr)]{ '_' };
            static char endStr[sizeof(startStr)]{ 0 };
            static int count{ 2 };
            static std::string guessOut{};
            static std::unordered_set<uint64_t> loadedHashes{};
            static std::once_flag of;
            static std::string notif{};

            std::call_once(of, [] {
                std::string inPathCfg = core::config::GetString("hash.scanner.input", "");
                std::string outPathCfg = core::config::GetString("hash.scanner.output", "");
                std::string dictPathCfg = core::config::GetString("hash.scanner.dict", "");
                count = (int)core::config::GetInteger("hash.scanner.count", count);

                if (count <= 0)
                    count = 1;
                snprintf(outPath, sizeof(outPath), "%s", outPathCfg.c_str());
                snprintf(inPath, sizeof(inPath), "%s", inPathCfg.c_str());
                snprintf(dictPath, sizeof(dictPath), "%s", dictPathCfg.c_str());
            });
            ::hash::HashAlg::SyncAlgCfg();

            bool c{};
            ImGui::SeparatorText("Config");
            if (ImGui::InputText("input file", inPath, sizeof(inPath))) {
                core::config::SetString("hash.scanner.input", inPath);
                c = true;
            }
            if (ImGui::Button("Open input file...")) {
                if (tool::nui::OpenFile(L"Input file", L"Any file\0*.*\0", inPath, sizeof(inPath), OFN_PATHMUSTEXIST)) {
                    core::config::SetString("hash.scanner.input", inPath);
                    c = true;
                }
            }
            ImGui::Separator();
            if (ImGui::InputText("Output file", outPath, sizeof(outPath))) {
                core::config::SetString("hash.scanner.output", outPath);
                c = true;
            }
            if (ImGui::Button("Open output file...")) {
                if (tool::nui::OpenFile(
                        L"Output file",
                        L"Csv file (.csv)\0*.csv\0All\0*.*\0",
                        outPath,
                        sizeof(outPath),
                        OFN_PATHMUSTEXIST
                    )) {
                    core::config::SetString("hash.scanner.output", outPath);
                    c = true;
                }
            }
            ImGui::Separator();
            if (ImGui::InputText("Dictionary file", dictPath, sizeof(dictPath))) {
                core::config::SetString("hash.scanner.dict", dictPath);
                c = true;
            }
            if (ImGui::Button("Open dictionary file...")) {
                if (tool::nui::OpenFile(
                        L"Dictionary file",
                        L"Text file (.txt)\0*.txt\0All\0*.*\0",
                        dictPath,
                        sizeof(dictPath),
                        OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST
                    )) {
                    core::config::SetString("hash.scanner.dict", dictPath);
                    c = true;
                }
            }
            ImGui::Separator();

            if (ImGui::Button("Load hashes")) {
                loadedHashes.clear();
                std::vector<std::filesystem::path> files{ tool::hash::scanner::GetHashFiles(inPath) };
                LOG_TRACE("{} file(s) loaded...", files.size());
                tool::hash::scanner::ScanHashes(files, loadedHashes);
            }

            if (loadedHashes.size()) {
                ImGui::Text("%llu hash(es) loaded", loadedHashes.size());

                ImGui::SeparatorText("Scan options");

                if (ImGui::BeginCombo("Selected hashes", nullptr, ImGuiComboFlags_NoPreview)) {
                    for (::hash::HashAlg& alg : ::hash::HashAlg::algs) {
                        if (ImGui::Checkbox(alg.desc, &alg.selected)) {
                            core::config::SetBool(std::format("hash.alg.{}", alg.id), alg.selected);
                            c = true;
                        }
                    }
                    ImGui::EndCombo();
                }

                ImGui::InputText("Start", startStr, sizeof(startStr));
                ImGui::InputText("Middle", midStr, sizeof(midStr));
                ImGui::InputText("End", endStr, sizeof(endStr));
                if (ImGui::SliderInt("Count", &count, 1, 10, "%d")) {
                    core::config::SetInteger("hash.scanner.count", count);
                    c = true;
                }

                static BS::thread_pool pool{};
                static tool::hash::text_expand::AsyncStop asyncStop{};

                if (asyncStop.IsRunning()) {
                    if (ImGui::Button("Stop")) {
                        asyncStop.Stop();
                    }
                } else if (asyncStop.IsStop()) {
                    ImGui::Text("Stopping...");
                } else if (ImGui::Button("Start")) {
                    notif = "";
                    std::ifstream dictIs{ dictPath };

                    if (!dictIs) {
                        notif = std::format("Can't open {}", dictPath);
                    } else {
                        std::string line{};
                        core::memory_allocator::MemoryAllocator alloc{};

                        std::vector<const char*> dictVec{};

                        while (dictIs.good() && std::getline(dictIs, line)) {
                            dictVec.push_back((const char*)alloc.Alloc(line));
                        }
                        dictVec.push_back(nullptr);
                        dictIs.close();

                        size_t maxLen{};
                        if (count) {
                            maxLen = 1;
                            for (size_t i = 0; i < count; i++) {
                                maxLen *= dictVec.size();
                            }
                            maxLen++;
                        } else {
                            maxLen = std::string::npos;
                        }
                        tool::hash::text_expand::GetDynamicAsyncDict<void>(
                            maxLen,
                            [](const char** str, void* data) {
                                for (::hash::HashAlg& alg : ::hash::HashAlg::algs) {
                                    static thread_local char buff[0x400];
                                    tool::hash::text_expand::MergeInto(buff, sizeof(buff), str, midStr);
                                    uint64_t h{ alg.hashFunc(buff) };

                                    // todo: check h
                                }
                            },
                            dictVec.data(),
                            nullptr
                        );
                    }
                }

            } else {
                ImGui::Text("No hash loaded");
            }

            if (!notif.empty()) {
                ImGui::Separator();

                ImGui::Text("%s", notif.data());
            }

            if (c)
                tool::nui::SaveNextConfig();
        }
#endif

        int hashbrutedb(int argc, const char* argv[]) {
            if (tool::NotEnoughParam(argc, 3)) {
                return tool::BAD_USAGE;
            }

            const char* dir{ argv[2] };
            HashData data{ argv[3], argv[4] };

            std::filesystem::path database;
            if (tool::NotEnoughParam(argc, 4)) {
                actscli::ActsOptions& opt{ actscli::options() };
                if (opt.wniFiles) {
                    database = opt.wniFiles;
                } else {
                    database = utils::GetProgDir() / deps::scobalula::wni::packageIndexDir;
                }
            } else {
                database = argv[5];
            }

            std::vector<std::filesystem::path> files{ GetHashFiles(dir) };
            ScanHashes(files, data.hashes);

            core::memory_allocator::MemoryAllocator memory{};

            std::unordered_map<uint64_t, const char*> strings{};

            // read known files (todo: add acef option)
            if (!deps::scobalula::wni::ReadWNIFiles(
                    database,
                    [&strings](uint64_t hash, const char* str) { strings[hash] = str; },
                    [&memory](size_t len) -> void* { return memory.Alloc(len); }
                ) ||
                !deps::dzporter::cdb::ReadCDBFiles(
                    database,
                    [&strings](uint64_t hash, const char* str) { strings[hash] = str; },
                    [&memory](size_t len) -> void* { return memory.Alloc(len); }
                )) {
                LOG_ERROR("Error reading database {}", database.string());
                return tool::BASIC_ERROR;
            }

            LOG_INFO("Loaded {} known hashes from database", strings.size());

            std::unordered_set<uint64_t> doneChecks{};
            for (auto& [k, _str] : strings) {
                // we are using a custom allocator, so the strings are write-safe
                char* str{ (char*)_str };

                // test that we don't already have it in another hash function
                data.TestHashes(str);

                std::string_view sv{ str };

                if (sv.ends_with(".gsc") || sv.ends_with(".csc") || sv.ends_with(".gsh") || sv.ends_with(".lua")) {
                    str[sv.size() - 4] = '\0';

                    // remove extention
                    data.TestHashes(str);

                    size_t pos{ sv.find_last_of("/\\") };
                    if (pos != std::string::npos) {
                        // test filename only
                        data.TestHashes(str + pos + 1);
                    }

                    // we put back the extention for the next test
                    str[sv.size() - 4] = '.';
                }

                size_t pathEnd{ sv.find_last_of("/\\") };

                char* filename{};
                if (pathEnd != std::string::npos) {
                    // test filename only
                    data.TestHashes(str + pathEnd + 1);
                    filename = str + pathEnd + 1;
                } else {
                    // not a path
                    filename = str;
                }

                constexpr const char* dividers = "/\\._-:";

                /*
                size_t div;
                char* tokenLastToken{ str };
                while ((div = sv.find_first_of(dividers)) != std::string::npos) {
                        char old{ str[div] };
                        str[div] = '\0';

                        uint64_t h{ ::hash::Hash64((const char*)tokenLastToken) };
                        if (!doneChecks.contains(h)) {
                                doneChecks.insert(h);
                                data.TestHashes(tokenLastToken);
                        }

                        str[div] = old;
                        tokenLastToken = str + div + 1;

                }
                */
            }

            LOG_INFO("found {} hash(es)", data.found);

            return tool::OK;
        }

        int kvphashscan(int argc, const char* argv[]) {
            if (argc < 4) {
                return tool::BAD_USAGE;
            }
            std::vector<std::filesystem::path> files{ GetHashFiles(argv[2]) };
            LOG_TRACE("{} file(s) loaded...", files.size());
            std::unordered_set<uint64_t> hashes{};
            ScanHashes(files, hashes);
            LOG_INFO("Find {} hash(es)", hashes.size());

            LOG_INFO("read default file...");
            hashutils::ReadDefaultFile();

            utils::OutFileCE output{ argv[3], true, std::ios::app };

            for (auto& [k, str] : hashutils::GetMap()) {
                uint64_t v{ ::hash::HashKVP(str) };
                auto it{ hashes.find(v) };
                if (it == hashes.end()) {
                    continue;
                }

                output << std::hex << v << "," << str << "\n";
                LOG_INFO("{:x},{}", v, str);
            }

            LOG_INFO("Dump into {}", argv[3]);
            return tool::OK;
        }

        ADD_TOOL(hashscan, "hash", " [dir] [output]", "scan hashes in a directory", hashscan);
        ADD_TOOL(scanlookup, "hash", " [dir] [output]", "scan hashes in a directory with lookup", scanlookup);
        ADD_TOOL(
            hashbrute, "hash", " [dir] [output] (prefix) (suffix)", "brute search hashes in a directory", hashbrute
        );
        ADD_TOOL(
            hashbrutedict, "hash", " [dir] [output] [algorithm] [dict] (prefix=) (suffix=) (middle=_) (count=infinity)",
            "brute search hashes in a directory with dictionary", hashbrutedict
        );
        ADD_TOOL(
            hashbrutedb, "hash", " [dir] [output] (type) (database)",
            "brute search hashes in a directory with database", hashbrutedb
        );
        ADD_TOOL(strscan, "hash", " [dir] [output]", "brute search hashes in a directory with dictionary", strscan);
        ADD_TOOL(strmerge, "hash", " [files]+ [output]", "merge string files", strmerge);
        ADD_TOOL(kvphashscan, "hash", " [files]+ [output]", "kvphashscan", kvphashscan);
#ifdef _WIN32
        ADD_TOOL_NUI(hashscanner, "Hash Brute Searcher", hashscanner);
#endif
    } // namespace

} // namespace tool::hash::scanner