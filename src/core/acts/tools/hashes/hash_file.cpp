#include <includes.hpp>
#include <cli/cli_options.hpp>
#include <tools/hashes/hash_scanner.hpp>
#include <core/config.hpp>

namespace {
    struct HashEntry {
        uint64_t hash;
        std::string str;
    };

    bool CleanHash(char* string) {
        bool any{};
        for (; *string; string++) {
            if (*string == '\\') {
                *string = '/';
                any = true;
            }
        }

        return any;
    }

    void ReadHashFileObject(
        const std::filesystem::path& path, std::unordered_map<std::filesystem::path, uint64_t>& map,
        const core::config::RapidJsonGeneric& entry, const std::filesystem::path& parent
    ) {
        if (!entry.IsObject()) {
            throw std::runtime_error(std::format("can't read {}: not an object: {}", path.string(), entry.GetString()));
        }
        for (auto& [k, v] : entry.GetObj()) {
            if (!_strcmpi(k.GetString(), "__comment__")) {
                continue; // ignore
            }
            if (v.IsString()) {
                map[parent / k.GetString()] = tool::hash::scanner::ReadVmHashes(v.GetString());
            } else if (v.IsObject()) {
                ReadHashFileObject(path, map, v, parent / k.GetString());
            }
        }
    }

    std::unordered_map<std::filesystem::path, uint64_t> ReadHashFile(const std::filesystem::path& path) {
        std::unordered_map<std::filesystem::path, uint64_t> map{};

        core::config::RapidJsonDocument doc{};

        if (!core::config::ParseJson(path, doc)) {
            throw std::runtime_error(std::format("can't read {}", path.string()));
        }

        std::filesystem::path parent{ std::filesystem::absolute(path).parent_path() };

        ReadHashFileObject(path, map, doc, parent);

        return map;
    }

    int sort_file(int argc, const char* argv[]) {
        cli::options::CliOptions opts{};
        bool help{};
        bool validate{};
        size_t maxUnknownErrors{ 10 };
        const char* hashfile{};
        opts.addOption(&help, "show help", "--help", "", "-h")
            .addOption(&validate, "validate files", "--validate", "", "-v")
            .addOption(&maxUnknownErrors, "max errors per file (default 10)", "--max-errors", "", "-e")
            .addOption(&hashfile, "hash file to validate the hashes", "--hash-file", " (file)", "-f");

        if (!opts.ComputeOptions(2, argc, argv) || help) {
            opts.PrintOptions();
            return tool::OK;
        }
        if (opts.NotEnoughParam(1)) {
            return tool::BAD_USAGE;
        }

        std::unordered_map<std::filesystem::path, uint64_t> hashesMap{};
        if (hashfile) {
            hashesMap = ReadHashFile(hashfile);
        }

        if (!maxUnknownErrors) {
            maxUnknownErrors = ~0ull;
        }

        int r{ tool::OK };

        std::vector<std::filesystem::path> files{};
        utils::GetFileRecurseExt(opts[0], files, ".csv\0");

        if (files.empty()) {
            LOG_ERROR("can't find any csv file in {}", opts[0]);
            return tool::BAD_USAGE;
        }

        for (std::filesystem::path& path : files) {
            size_t cleaned{};
            size_t unknown{};
            bool isSorted{ true };
            bool hasDup{};
            std::vector<HashEntry> entries{};

            uint64_t hashVal{};

            if (hashfile) {
                // search full name
                std::filesystem::path loc{ std::filesystem::absolute(path) };
                decltype(hashesMap)::iterator hmit{ hashesMap.find(loc) };

                if (hmit == hashesMap.end()) {
                    // search without extension
                    loc.replace_extension();
                    decltype(hashesMap)::iterator hmit2{ hashesMap.find(loc) };
                    if (hmit2 == hashesMap.end()) {
                        LOG_ERROR(
                            "missing hash file definition in {} for {}, no check will be done",
                            hashfile,
                            path.string()
                        );
                        unknown++;
                    } else {
                        hashVal = hmit2->second;
                    }
                } else {
                    hashVal = hmit->second;
                }
            }

            {
                utils::InFileCE is{ path, true };

                uint64_t last{};
                std::string line{};
                while (is->good() && std::getline(*is, line)) {
                    size_t cut{ line.find(',') };
                    if (cut == std::string::npos) {
                        continue; // bad line
                    }

                    char* l{ line.data() };
                    l[cut] = 0;
                    uint64_t hash{ std::strtoull(line.data(), nullptr, 16) };
                    if (last >= hash) {
                        if (last == hash) {
                            hasDup = true;
                        } else {
                            isSorted = false;
                        }
                    }
                    last = hash;

                    char* data{ &l[cut + 1] };

                    if (CleanHash(data)) {
                        cleaned++;
                    }
                    if (hashVal && !tool::hash::scanner::ValidateTestHashes(hashVal, data, hash, hash::MASK60)) {
                        unknown++;
                        if (unknown < maxUnknownErrors) {
                            LOG_ERROR("Can't find hash algorithm for string \"{}\" / hash_{:x}", data, hash);
                        } else if (unknown == maxUnknownErrors) {
                            LOG_ERROR("Too many errors");
                        }
                        continue;
                    }

                    entries.emplace_back(hash, data);
                }
            }

            LOG_INFO("loaded {} entry(ies) from {}", entries.size(), path.string());

            core::logs::loglevel nfo{ validate ? core::logs::LVL_ERROR : core::logs::LVL_INFO };
            bool needsUpdate{};

            if (!isSorted) {
                LOG_LVLF(nfo, "the file isn't sorted");
                std::sort(entries.begin(), entries.end(), [](HashEntry& a, HashEntry& b) { return a.hash < b.hash; });
                needsUpdate = true;
            }

            // count the duplicated elements

            if (hasDup) {
                LOG_LVLF(nfo, "the file contains duplicated elements");
                needsUpdate = true;
            }
            if (cleaned) {
                LOG_LVLF(nfo, "the file contains uncleaned elements");
                needsUpdate = true;
            }
            if (unknown) {
                LOG_LVLF(nfo, "the file has unknown elements");
                needsUpdate = true;
            }

            if (validate) {
                if (unknown) {
                    r = tool::BASIC_ERROR;
                }
                if (needsUpdate) {
                    LOG_ERROR("the file isn't sorted correctly");
                    r = tool::BASIC_ERROR;
                } else {
                    LOG_INFO("the file is sorted correctly");
                }
                continue;
            }

            if (!needsUpdate) {
                LOG_INFO("nothing to update");
                continue;
            }

            {
                utils::OutFileCE os{ path, true };

                uint64_t last{};
                for (HashEntry& entry : entries) {
                    if (entry.hash == last) {
                        continue; // ignored
                    }

                    // write back the entry
                    os << std::hex << entry.hash << "," << entry.str << "\n";

                    last = entry.hash;
                }

                LOG_INFO("write {}", path.string());
            }
        }

        return r;
    }

    int mach_hashes(int argc, const char* argv[]) {
        using namespace tool::hash::scanner;
        if (tool::NotEnoughParam(argc, 2)) {
            return tool::BAD_USAGE;
        }

        utils::InFileCE is{ argv[2], true };
        uint64_t alg{ tool::hash::scanner::ReadVmHashes(argv[3]) };

        uint64_t valids{};
        uint64_t checked{};
        std::string line{};
        while (is->good() && std::getline(*is, line)) {
            size_t cut{ line.find(',') };
            if (cut == std::string::npos) {
                continue; // bad line
            }

            char* l{ line.data() };
            l[cut] = 0;
            uint64_t hash{ std::strtoull(line.data(), nullptr, 16) & ::hash::MASK60 };

            char* str{ &l[cut + 1] };
            checked++;

            if (!hash && !*str) {
                valids++;
                continue; // ok
            }

            size_t t{};
            if ((alg & HASH_FNVA) && (::hash::Hash64A(str) & ::hash::MASK60) == hash)
                t++;
            if ((alg & HASH_FNVA32) && (::hash::HashX32(str) & ::hash::MASK60) == hash)
                t++;
            if ((alg & HASH_PRIME) && (::hash::HashPrime(str) & ::hash::MASK60) == hash)
                t++;
            if ((alg & HASH_DJB2) && (::hash::HashDJB2(str) & ::hash::MASK60) == hash)
                t++;
            if ((alg & HASH_SCR_T10) && (::hash::HashT10Scr(str) & ::hash::MASK60) == hash)
                t++;
            if ((alg & HASH_SCR_T10_SP) && (::hash::HashT10ScrSP(str) & ::hash::MASK60) == hash)
                t++;
            if ((alg & HASH_OMNVAR) && (::hash::HashT10OmnVar(str) & ::hash::MASK60) == hash)
                t++;
            if ((alg & HASH_SCR_T89) && (::hash::HashT89Scr(str) & ::hash::MASK60) == hash)
                t++;
            if ((alg & HASH_SCR_JUP) && (::hash::HashJupScr(str) & ::hash::MASK60) == hash)
                t++;
            if ((alg & HASH_RES) && (::hash::HashIWAsset(str) & ::hash::MASK60) == hash)
                t++;
            if ((alg & HASH_DVAR) && (::hash::HashIWDVar(str) & ::hash::MASK60) == hash)
                t++;
            if ((alg & HASH_T7) && (::hash::HashT7(str) & ::hash::MASK60) == hash)
                t++;

            if (!t) {
                LOG_WARNING("MISSING .. {:x},{}", hash, str);
            } else if (t != 1) {
                LOG_WARNING("TOO MANY . {:x},{}", hash, str);
            } else {
                valids++;
            }
        }
        LOG_INFO("validate strings: {}/{} ({:.4}%)", valids, checked, 100.0 * valids / checked);

        return valids == checked ? tool::OK : tool::BASIC_ERROR;
    }

    ADD_TOOL(sort_file, "hash", " [files]", "sort a csv hash file", sort_file);
    ADD_TOOL(mach_hashes, "hash", " [files]", "match hashes in hash file", mach_hashes);
} // namespace