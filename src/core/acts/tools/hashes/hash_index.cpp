#include <includes.hpp>
#include <regex>
#include <utils/io_utils.hpp>
#include <cli/cli_options.hpp>
#include <acts_api/hash.h>
#include <deps/miniz.hpp>
#include <deps/scobalula_wni.hpp>
#include <deps/dzporter_cdb.hpp>
#include <tools/compatibility/acts_acef.hpp>
#include <core/extension/acef_hash.hpp>

namespace {
    // for now the cdb loading has the lowest memory footprint, but none are any faster
    constexpr const char* HashIndexURL =
        "https://github.com/ate47/HashIndex/releases/download/release-cdb/hashes-all.zip";

    int merge_hash_index(int argc, const char* argv[]);
    int MergeHashIndex(const char* compression, const utils::ProgressListener& progress = nullptr);

    const char* knownExtensions[]{ ".acef", ".wni", ".cdb" };

    struct HashIndex {
        const char* id;
        const char* desc;
        const char* url;
        bool ignored{};
        const char* path{};
        // optional regex matched against the file name of the zip entries, null to extract everything
        const char* filter{};
    } hashIndexes[]{
        { "acts", "default HashIndex", HashIndexURL, true },
        { "acts-wni",
          "HashIndex wni format",
          "https://github.com/ate47/HashIndex/releases/download/release/hashes-all.zip",
          true },
        { "acts-cdb",
          "HashIndex cdb format",
          "https://github.com/ate47/HashIndex/releases/download/release-cdb/hashes-all.zip" },
        { "acts-acef",
          "HashIndex acef format",
          "https://github.com/ate47/HashIndex/releases/download/release-acef/hashes-all.zip",
          true },
        { "echo000-cndb",
          "echo000/cod-name-db package",
          "https://github.com/echo000/cod-name-db/releases/latest/download/hash_pkg.zip",
          false,
          "package_index",
          "fnv1a_.*" },
    };

    HashIndex* FindIndex(const char* name) {
        for (HashIndex& hi : hashIndexes) {
            if (!_strcmpi(name, hi.id)) {
                return &hi;
            }
        }
        return nullptr;
    }

    void CleanupPrevious(std::filesystem::path path) {
        std::filesystem::path curr{ path };
        for (const char* ke : knownExtensions) {
            path.replace_extension(ke);
            if (std::filesystem::remove(path) && curr != path) {
                LOG_INFO("remove previous file: {}", path.string());
            }
        }
    }

    void DownloadIndex(
        const char* idx, const char* path, const char* filter = nullptr,
        const utils::ProgressListener& progress = nullptr
    ) {
        LOG_INFO("Downloading {}...", idx);

        std::vector<byte> buff{};

        if (!utils::io::DownloadFile(idx, buff, false, progress)) {
            throw std::runtime_error(std::format("Can't download {}", idx));
        }

        LOG_INFO("Downloaded {}B, extracting...", utils::FancyNumber(buff.size()));

        miniz_cpp::zip_file zf{ buff };

        std::filesystem::path dir{ utils::GetProgDir() };
        if (path) {
            dir = dir / path;
        }

        std::regex filterRegex{};
        if (filter) {
            filterRegex = std::regex{ filter };
        }

        for (miniz_cpp::zip_info& member : zf.infolist()) {
            if (filter &&
                !std::regex_match(std::filesystem::path{ member.filename }.filename().string(), filterRegex)) {
                LOG_DEBUG("Ignore {}, doesn't match the filter {}", member.filename, filter);
                continue;
            }
            std::filesystem::path out{ dir / member.filename };
            std::filesystem::create_directories(out.parent_path());
            CleanupPrevious(out);
            LOG_INFO("Extracting into {}", out.string());

            std::string hashFileData{ zf.read(member.filename) };

            if (!utils::WriteFile(out, hashFileData)) {
                LOG_ERROR("Can't write file {}", out.string());
                continue;
            }
        }
    }

    std::filesystem::path GetMergedAcefPath() {
        std::filesystem::path in{ utils::GetProgDir() / "package_index" };
        return in / "merged_hash.acef";
    }

    void CleanupHashIndex(bool withMergedAcef) {
        std::filesystem::path in{ utils::GetProgDir() / "package_index" };
        std::vector<std::filesystem::path> files{};
        utils::GetFileRecurseExt(in, files, ".wni\0.cdb\0");

        LOG_INFO("cleanup hash files...");
        for (const std::filesystem::path& p : files) {
            std::filesystem::remove(p);
            LOG_DEBUG("Deleted {}", p.string());
        }

        if (withMergedAcef) {
            std::filesystem::path merged{ GetMergedAcefPath() };
            if (std::filesystem::exists(merged)) {
                std::filesystem::remove(merged);
                LOG_DEBUG("Deleted {}", merged.string());
            }
        }
    }

    int download_hash_index(int argc, const char* argv[]) {
        cli::options::CliOptions opts{};
        bool showHelp{};
        bool showIndexes{};
        bool mergeAfter{};
        bool noMergeAfter{};
        bool freshIndex{};
        bool allIndexes{};
        const char* compressionFormat{};
        const char* path{};
        opts.addOption(&showHelp, "show help", "--help", "", "-h");
        opts.addOption(&freshIndex, "fresh index", "--fresh", "", "-f");
        opts.addOption(&showIndexes, "print know hash indexes", "--list", "", "-l");
        opts.addOption(&allIndexes, "download all indexes", "--all", "", "-a");
        opts.addOption(&noMergeAfter, "disable merge hashes after download", "--no-merge", "", "-M");
        opts.addOption(&mergeAfter, "merge hashes after download", "--merge", "", "-m", core::logs::LVL_DEBUG);
        opts.addOption(&compressionFormat, "compression to merge", "--merge-comp", "", "-c");
        opts.addOption(&path, "path to extract", "--path", "", "-p");

        if (!opts.ComputeOptions(2, argc, argv) || showHelp) {
            opts.PrintOptions();
            return showHelp ? tool::OK : tool::BAD_USAGE;
        }

        if (mergeAfter) {
            LOG_WARNING("--merge done by default now, it is not required anymore");
        }

        if (showIndexes) {
            LOG_INFO("hash indexes: ({})", ACTS_ARRAYSIZE(hashIndexes));
            for (HashIndex& hi : hashIndexes) {
                LOG_INFO("- {} : {}", hi.id, hi.desc);
            }
            return tool::OK;
        }

        if (freshIndex) {
            CleanupHashIndex(true);
        }

        if (allIndexes) {
            for (HashIndex& hi : hashIndexes) {
                if (hi.ignored) {
                    continue;
                }
                DownloadIndex(hi.url, hi.path, hi.filter);
            }
        } else if (opts.NotEnoughParam(1)) {
            DownloadIndex(HashIndexURL, nullptr);
        } else {
            for (size_t i = 0; i < opts.ParamsCount(); i++) {
                HashIndex* idx{ FindIndex(opts[i]) };
                if (idx) {
                    DownloadIndex(idx->url, idx->path, idx->filter);
                } else {
                    DownloadIndex(opts[i], nullptr);
                }
            }
        }
        LOG_INFO("Index updated");

        if (!noMergeAfter) {
            return MergeHashIndex(compressionFormat);
        }
        return tool::OK;
    }

    int merge_hash_index(int argc, const char* argv[]) {
        return MergeHashIndex(tool::NotEnoughParam(argc, 1) ? nullptr : argv[2]);
    }

    int MergeHashIndex(const char* compression, const utils::ProgressListener& progress) {
        LOG_INFO("Merging hash index...");

        std::filesystem::path in{ utils::GetProgDir() / "package_index" };
        std::filesystem::path out{ GetMergedAcefPath() };
        std::filesystem::create_directories(in);

        core::memory_allocator::MemoryAllocator alloc{};
        std::map<std::string, std::unordered_set<uint64_t>> hashMap{};

        std::vector<std::filesystem::path> wnis{};
        std::vector<std::filesystem::path> cdbs{};
        utils::GetFileRecurseExt(in, wnis, ".wni\0");
        utils::GetFileRecurseExt(in, cdbs, ".cdb\0");

        LOG_INFO("Loading hash files...");

        // knowing the hash extraction tools are passing a 60 bits mask, we can clean it here too
        constexpr uint64_t MASK = hash::MASK60;

        // the files loading takes the first half of the progression (one step per file), the compression the second
        constexpr float LOAD_PROGRESS_SHARE = 50.f;
        utils::ProgressListener loadProgress{ utils::SubProgress(progress, 0.f, LOAD_PROGRESS_SHARE) };
        bool hasPrevious{ std::filesystem::exists(out) };
        size_t loadSteps{ wnis.size() + cdbs.size() + (hasPrevious ? 1 : 0) };
        size_t loadDone{};
        std::function<void()> fileLoaded{ [&]() {
            loadDone++;
            if (loadProgress) {
                loadProgress((float)loadDone * 100.f / (float)loadSteps);
            }
        } };
        if (progress) {
            progress(0.f);
        }

        for (const std::filesystem::path& p : wnis) {
            LOG_DEBUG("Load {}", p.string());
            if (!deps::scobalula::wni::ReadWNIFile(p, [&hashMap](uint64_t hash, const char* str) {
                    hashMap[str].insert(hash & MASK);
                })) {
                return tool::BASIC_ERROR;
            }
            fileLoaded();
        }
        for (const std::filesystem::path& p : cdbs) {
            LOG_DEBUG("Load {}", p.string());
            if (!deps::dzporter::cdb::ReadCDBFile(p, [&hashMap](uint64_t hash, const char* str) {
                    hashMap[str].insert(hash & MASK);
                })) {
                return tool::BASIC_ERROR;
            }
            fileLoaded();
        }
        if (hasPrevious) {
            LOG_DEBUG("Load previous storage {}", out.string());
            if (!core::acef::hash::ReadACEFHashes(
                    [&hashMap](uint64_t hash, const char* str) { hashMap[str].insert(hash & MASK); },
                    out
                )) {
                return tool::BASIC_ERROR;
            }
            fileLoaded();
        }

        if (hashMap.empty()) {
            LOG_INFO("nothing to merge.");
            if (progress) {
                progress(100.f);
            }
            return tool::OK;
        }

        utils::compress::CompressionAlgorithm alg;
        if (!compression) {
            alg = core::acef::DEFAULT_COMPRESS;
        } else {
            alg = utils::compress::GetConfigName(compression);
        }

        LOG_DEBUG("Building hash acef block...");
        core::acef::AcefBlock hashBlock{ core::acef::hash::CreateACEFBlockHash(hashMap, alloc) };
        core::acef::CompressACEFBlock(
            &hashBlock,
            1,
            alg,
            out,
            utils::SubProgress(progress, LOAD_PROGRESS_SHARE, 100.f)
        );

        CleanupHashIndex(false);

        LOG_INFO("done.");

        return tool::OK;
    }

    ADD_TOOL(download_hash_index, "hash", " (url)", "Download the latest hash index", download_hash_index);
    ADD_TOOL(merge_hash_index, "hash", "", "Merge hash index", merge_hash_index);
} // namespace

void ActsAPIHash_GetHashIndexes(ActsAPIHash_HashIndexHandler handler, void* ud) {
    if (!handler) {
        return;
    }
    for (HashIndex& hi : hashIndexes) {
        if (hi.ignored) {
            continue;
        }
        ActsAPIHash_HashIndex out{};
        out.structSize = sizeof(out);
        out.id = hi.id;
        out.desc = hi.desc;
        out.ignored = hi.ignored;
        if (!handler(&out, ud)) {
            break;
        }
    }
}

ActsStatus ActsAPIHash_DownloadHashIndexes(const ActsAPIHash_DownloadHashIndexesOption* options) {
    if (!options || options->structSize == 0) {
        ActsAPISetLastMessage("Invalid structSize for options");
        return ACTS_STATUS_ERROR;
    }
    const char** ids{ options->ids };
    size_t count{ options->idsCount };
    bool fresh{ options->fresh };
    bool merge{ options->merge };
    const char* compression{ options->compression };
    ActsProgressHandler* progress{ options->progress };
    try {
        std::vector<HashIndex*> toDownload{};
        std::vector<const char*> customUrls{};
        for (size_t i = 0; i < count; i++) {
            HashIndex* idx{ FindIndex(ids[i]) };
            if (idx) {
                toDownload.push_back(idx);
            } else {
                customUrls.push_back(ids[i]);
            }
        }
        if (toDownload.empty() && customUrls.empty()) {
            ActsAPISetLastMessage("No hash index selected");
            return ACTS_STATUS_ERROR;
        }

        size_t total{ toDownload.size() + customUrls.size() + (merge ? 1 : 0) };
        size_t done{};
        const char* currentMsg{ "" };
        // global listener, sent to the SDK progress handler (0-1)
        utils::ProgressListener global{};
        if (progress && progress->handler) {
            global = [&](float percent) { progress->handler(percent / 100.f, currentMsg, progress->ud); };
        }
        // listener of the current step, it takes one share of the global progression
        std::function<utils::ProgressListener(const char*)> startStep{ [&](const char* msg) {
            currentMsg = msg;
            float start{ (float)done * 100.f / (float)total };
            float end{ (float)(done + 1) * 100.f / (float)total };
            if (global) {
                global(start);
            }
            return utils::SubProgress(global, start, end);
        } };

        if (fresh) {
            CleanupHashIndex(true);
        }
        for (HashIndex* idx : toDownload) {
            DownloadIndex(idx->url, idx->path, idx->filter, startStep(idx->id));
            done++;
        }
        for (const char* url : customUrls) {
            DownloadIndex(url, nullptr, nullptr, startStep(url));
            done++;
        }
        if (merge) {
            if (MergeHashIndex(compression, startStep("Merging hash index...")) != tool::OK) {
                ActsAPISetLastMessage("Can't merge the hash index");
                return ACTS_STATUS_ERROR;
            }
            done++;
        }
        currentMsg = "Done";
        if (global) {
            global(100.f);
        }
    } catch (std::exception& e) {
        ActsAPISetLastMessage("%s", e.what());
        return ACTS_STATUS_ERROR;
    }
    ActsAPISetLastMessage("Hash index updated, restart to load the new hashes");
    return ACTS_STATUS_OK;
}
