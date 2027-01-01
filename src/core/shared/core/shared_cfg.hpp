#pragma once
#include <core/logs.hpp>
#include <core/memory_allocator.hpp>
#include <hook/library.hpp>
#include <core/hashes/hash_store.hpp>

namespace core::shared_cfg {

    struct SharedCfgLogs {
        core::logs::loglevel loglevel = core::logs::LVL_INFO;
        const char* logfile{};
        bool basiclog{};
        bool noStdLogs{};
        std::ostream* outStream{};
        std::ostream* cout{};
        std::ostream* cerr{};
        core::logs::logcallback callback{};

        std::vector<std::string> paths{};
        std::vector<std::string> ignoredPaths{};
    };
    struct SharedCfgHashes {
        core::memory_allocator::MemoryAllocator alloc{};
        core::hashes::HashStoreMap defstrings{};
    };

    struct SharedCfgPlugins {
        std::unordered_map<std::string, hook::library::Library> loaded{};
        std::filesystem::path pluginsDir{};
    };

    struct SharedCfg {
        SharedCfgLogs log;
        SharedCfgHashes hashes;
        SharedCfgPlugins plugins;
    };

    SharedCfg& GetSharedConfig();
    void SetSharedConfig(SharedCfg* cfg);
} // namespace core::shared_cfg