#include <includes.hpp>

#include <catch2/benchmark/catch_benchmark.hpp>
#include <catch2/catch_test_macros.hpp>
#include <core/hashes/hash_store.hpp>
#include <core/memory_allocator.hpp>
#include <deps/dzporter_cdb.hpp>
#include <tests/test_utils.hpp>

/*
 * Benchmarks of the hash store container: std::unordered_map (the previous storage) against core::hashes::HashStoreMap.
 * The two containers are compared in the same process, with the same keys and the same access patterns as
 * core::hashes::AddPrecomputed (operator[]) and core::hashes::ExtractPtr (find).
 *
 * The tests are hidden (tag '.'):
 *
 *   acts test "[hashstore][benchmark]" --benchmark-samples 20
 *   acts test "[hashstore][benchmark][memory]"
 *
 * The number of hashes is 1000000 by default, it can be changed with the environment variable ACTS_BENCH_HASHES.
 *
 * The [real] tests use the CDB files of the hash index (acts download_hash_index), read from the package_index
 * directory next to the program, or from the directory of the environment variable ACTS_BENCH_HASH_DIR:
 *
 *   acts test "[hashstore][benchmark][real]" --benchmark-samples 20
 */

namespace {
    using StdMap = std::unordered_map<uint64_t, const char*>;
    using DenseMap = core::hashes::HashStoreMap;

    size_t BenchHashCount() {
        const char* custom{ std::getenv("ACTS_BENCH_HASHES") };
        if (custom) {
            size_t count{ (size_t)std::strtoull(custom, nullptr, 10) };
            if (count) {
                return count;
            }
        }
        return 1000000;
    }

    struct BenchData {
        std::vector<std::string> names{};
        std::vector<uint64_t> keys{};   // keys stored in the map, in insertion order
        std::vector<uint64_t> hits{};   // the same keys, in a random order
        std::vector<uint64_t> misses{}; // keys which aren't in the map
    };

    BenchData BuildData(size_t count) {
        BenchData data{};
        data.names.reserve(count);
        data.keys.reserve(count);
        data.misses.reserve(count);

        for (size_t i = 0; i < count; i++) {
            std::string name{ std::format("acts_bench_name_{}", i) };
            // the store contains 64 bits (masked to 60 bits) and 32 bits hashes
            data.keys.push_back(i & 1 ? hash::HashT89Scr(name.c_str()) : hash::Hash64(name.c_str()) & hash::MASK60);
            std::string missing{ std::format("acts_bench_missing_{}", i) };
            data.misses.push_back(hash::Hash64(missing.c_str()) & hash::MASK60);
            data.names.emplace_back(std::move(name));
        }

        data.hits = data.keys;
        std::mt19937_64 random{ 0x41435453 };
        std::shuffle(data.hits.begin(), data.hits.end(), random);
        return data;
    }

    // same logic as core::hashes::AddPrecomputed (without the string clone)
    template<typename Map>
    void Insert(Map& map, uint64_t key, const char* str) {
        const char*& value{ map[key & hash::MASK60] };
        if (!value) {
            value = str;
        }
    }

    template<typename Map>
    size_t Fill(Map& map, const BenchData& data, bool reserve) {
        if (reserve) {
            map.reserve(data.keys.size());
        }
        for (size_t i = 0; i < data.keys.size(); i++) {
            Insert(map, data.keys[i], data.names[i].c_str());
        }
        return map.size();
    }

    // same logic as core::hashes::ExtractPtr
    template<typename Map>
    size_t Lookup(const Map& map, const std::vector<uint64_t>& keys) {
        size_t found{};
        for (uint64_t key : keys) {
            const auto it = map.find(key & hash::MASK60);
            if (it != map.end()) {
                found += (size_t)*it->second;
            }
        }
        return found;
    }

    template<typename Map>
    void BenchmarkFill(const char* name, const BenchData& data, bool reserve) {
        BENCHMARK_ADVANCED(std::string{ name })(Catch::Benchmark::Chronometer meter) {
            // the maps are destroyed after the measure
            std::vector<Map> maps(meter.runs());
            meter.measure([&](int i) { return Fill(maps[i], data, reserve); });
        };
    }

    template<typename Map>
    void BenchmarkAccess(const std::string& name, const BenchData& data) {
        Map map{};
        Fill(map, data, false);

        BENCHMARK(name + ": lookup hits") { return Lookup(map, data.hits); };
        BENCHMARK(name + ": lookup misses") { return Lookup(map, data.misses); };
        // a second hash file containing the same hashes
        BENCHMARK(name + ": insert known hashes") { return Fill(map, data, false); };
        BENCHMARK(name + ": iterate") {
            uint64_t sum{};
            for (const auto& [key, value] : map) {
                sum += key;
            }
            return sum;
        };
    }

    template<typename Map>
    void BenchmarkCDB(const char* name, const std::filesystem::path& file, bool reserve) {
        BENCHMARK_ADVANCED(std::string{ name })(Catch::Benchmark::Chronometer meter) {
            std::vector<Map> maps(meter.runs());
            std::vector<core::memory_allocator::MemoryAllocator> allocs(meter.runs());
            meter.measure([&](int i) {
                Map& map{ maps[i] };
                std::function<void(size_t)> reserveHashes{};
                if (reserve) {
                    reserveHashes = [&map](size_t count) { map.reserve(count + map.size()); };
                }
                deps::dzporter::cdb::ReadCDBFile(
                    file,
                    [&map](uint64_t hash, const char* str) { Insert(map, hash, str); },
                    [&allocs, i](size_t len) -> void* { return allocs[i].Alloc<byte>(len); },
                    nullptr,
                    reserveHashes
                );
                return map.size();
            });
        };
    }

    std::vector<std::filesystem::path> FindRealHashFiles() {
        const char* custom{ std::getenv("ACTS_BENCH_HASH_DIR") };
        std::filesystem::path dir{ custom ? std::filesystem::path{ custom } : utils::GetProgDir() / "package_index" };
        std::vector<std::filesystem::path> files{};
        utils::GetFileRecurseExt(dir, files, ".cdb\0");
        std::sort(files.begin(), files.end());
        return files;
    }

    // same as the loading of the hash index: all the files into the same map, with a reserve per file
    template<typename Map>
    size_t LoadFiles(
        Map& map, core::memory_allocator::MemoryAllocator& alloc, const std::vector<std::filesystem::path>& files,
        bool reserve
    ) {
        std::function<void(size_t)> reserveHashes{};
        if (reserve) {
            reserveHashes = [&map](size_t count) { map.reserve(count + map.size()); };
        }
        for (const std::filesystem::path& file : files) {
            deps::dzporter::cdb::ReadCDBFile(
                file,
                [&map](uint64_t hash, const char* str) { Insert(map, hash, str); },
                [&alloc](size_t len) -> void* { return alloc.Alloc<byte>(len); },
                nullptr,
                reserveHashes
            );
        }
        return map.size();
    }

    template<typename Map>
    void BenchmarkRealLoad(const char* name, const std::vector<std::filesystem::path>& files, bool reserve) {
        BENCHMARK_ADVANCED(std::string{ name })(Catch::Benchmark::Chronometer meter) {
            std::vector<Map> maps(meter.runs());
            std::vector<core::memory_allocator::MemoryAllocator> allocs(meter.runs());
            meter.measure([&](int i) { return LoadFiles(maps[i], allocs[i], files, reserve); });
        };
    }

    template<typename Map>
    void BenchmarkRealLookup(
        const std::string& name, const std::vector<std::filesystem::path>& files, const std::vector<uint64_t>& hits,
        const std::vector<uint64_t>& misses
    ) {
        Map map{};
        core::memory_allocator::MemoryAllocator alloc{};
        LoadFiles(map, alloc, files, true);

        // 1000000 lookups per run
        BENCHMARK(name + ": 1M lookup hits") { return Lookup(map, hits); };
        BENCHMARK(name + ": 1M lookup misses") { return Lookup(map, misses); };
    }

    // memory requested by the containers, the overhead of the system allocator (per node) isn't included
    struct MemoryCounter {
        static inline size_t current{};
        static inline size_t peak{};
        static inline size_t blocks{};
    };

    template<typename T>
    struct CountingAllocator {
        using value_type = T;

        CountingAllocator() = default;
        template<typename U>
        CountingAllocator(const CountingAllocator<U>&) {}

        T* allocate(size_t n) {
            MemoryCounter::current += n * sizeof(T);
            MemoryCounter::peak = std::max(MemoryCounter::peak, MemoryCounter::current);
            MemoryCounter::blocks++;
            return std::allocator<T>{}.allocate(n);
        }

        void deallocate(T* ptr, size_t n) {
            MemoryCounter::current -= n * sizeof(T);
            MemoryCounter::blocks--;
            std::allocator<T>{}.deallocate(ptr, n);
        }

        template<typename U>
        bool operator==(const CountingAllocator<U>&) const {
            return true;
        }
    };

    using CountedStdMap = std::unordered_map<
        uint64_t, const char*, std::hash<uint64_t>, std::equal_to<uint64_t>,
        CountingAllocator<std::pair<const uint64_t, const char*>>>;
    using CountedDenseMap = ankerl::unordered_dense::map<
        uint64_t, const char*, ankerl::unordered_dense::hash<uint64_t>, std::equal_to<uint64_t>,
        CountingAllocator<std::pair<uint64_t, const char*>>>;

    template<typename Map>
    std::string MeasureMemory(const char* name, const BenchData& data, bool reserve) {
        MemoryCounter::peak = MemoryCounter::current;
        const size_t before{ MemoryCounter::current };
        const size_t blocksBefore{ MemoryCounter::blocks };

        Map map{};
        Fill(map, data, reserve);

        return std::format(
            "{:<36} used {:6.1f} MiB, peak {:6.1f} MiB, {} allocation(s)\n",
            name,
            (MemoryCounter::current - before) / 1048576.0,
            (MemoryCounter::peak - before) / 1048576.0,
            MemoryCounter::blocks - blocksBefore
        );
    }

    template<typename Map>
    std::string MeasureRealMemory(const char* name, const std::vector<std::filesystem::path>& files, bool reserve) {
        MemoryCounter::peak = MemoryCounter::current;
        const size_t before{ MemoryCounter::current };

        Map map{};
        core::memory_allocator::MemoryAllocator alloc{};
        LoadFiles(map, alloc, files, reserve);

        return std::format(
            "{:<36} used {:6.1f} MiB, peak {:6.1f} MiB\n",
            name,
            (MemoryCounter::current - before) / 1048576.0,
            (MemoryCounter::peak - before) / 1048576.0
        );
    }
} // namespace

TEST_CASE("benchmark: hash store container, load", "[.][lib][hashstore][benchmark][load]") {
    const BenchData data{ BuildData(BenchHashCount()) };
    INFO("hashes: " << data.keys.size());

    StdMap expected{};
    DenseMap dense{};
    REQUIRE(Fill(expected, data, false) == Fill(dense, data, false));
    REQUIRE(Lookup(expected, data.hits) == Lookup(dense, data.hits));
    REQUIRE(Lookup(expected, data.misses) == Lookup(dense, data.misses));

    BenchmarkFill<StdMap>("std::unordered_map", data, false);
    BenchmarkFill<StdMap>("std::unordered_map, reserved", data, true);
    BenchmarkFill<DenseMap>("unordered_dense", data, false);
    BenchmarkFill<DenseMap>("unordered_dense, reserved", data, true);
}

TEST_CASE("benchmark: hash store container, access", "[.][lib][hashstore][benchmark][access]") {
    const BenchData data{ BuildData(BenchHashCount()) };
    INFO("hashes: " << data.keys.size());

    BenchmarkAccess<StdMap>("std::unordered_map", data);
    BenchmarkAccess<DenseMap>("unordered_dense", data);
}

TEST_CASE("benchmark: hash store container, CDB file load", "[.][lib][hashstore][benchmark][cdb]") {
    const BenchData data{ BuildData(BenchHashCount()) };
    acts_test::TempDir tmp{ "bench_hashstore_cdb" };
    const std::filesystem::path file{ tmp / "bench.cdb" };
    {
        std::map<std::string, std::unordered_set<uint64_t>> content{};
        for (size_t i = 0; i < data.keys.size(); i++) {
            content[data.names[i]].insert(data.keys[i]);
        }
        deps::dzporter::cdb::CompressCDBFile(content, file);
    }
    REQUIRE(std::filesystem::exists(file));

    BenchmarkCDB<StdMap>("CDB into std::unordered_map", file, false);
    BenchmarkCDB<StdMap>("CDB into std::unordered_map, reserved", file, true);
    BenchmarkCDB<DenseMap>("CDB into unordered_dense", file, false);
    BenchmarkCDB<DenseMap>("CDB into unordered_dense, reserved", file, true);
}

TEST_CASE("benchmark: hash store container, real hash index", "[.][lib][hashstore][benchmark][real]") {
    const std::vector<std::filesystem::path> files{ FindRealHashFiles() };
    if (files.empty()) {
        SKIP("no CDB file, run acts download_hash_index");
    }

    std::vector<uint64_t> hits{};
    {
        StdMap expected{};
        DenseMap dense{};
        core::memory_allocator::MemoryAllocator alloc{};
        REQUIRE(LoadFiles(expected, alloc, files, false) == LoadFiles(dense, alloc, files, true));
        for (const auto& [key, value] : expected) {
            const auto it = dense.find(key);
            if (it == dense.end() || std::strcmp(it->second, value)) {
                FAIL("different value for the key " << key);
            }
            hits.push_back(key);
        }
    }
    WARN(files.size() << " file(s), " << hits.size() << " unique hashes");

    std::mt19937_64 random{ 0x41435453 };
    std::shuffle(hits.begin(), hits.end(), random);
    hits.resize(std::min<size_t>(hits.size(), 1000000));
    std::vector<uint64_t> misses(hits.size());
    for (uint64_t& miss : misses) {
        miss = random() & hash::MASK60;
    }

    BenchmarkRealLoad<StdMap>("load: std::unordered_map", files, false);
    BenchmarkRealLoad<StdMap>("load: std::unordered_map, reserved", files, true);
    BenchmarkRealLoad<DenseMap>("load: unordered_dense", files, false);
    BenchmarkRealLoad<DenseMap>("load: unordered_dense, reserved", files, true);

    BenchmarkRealLookup<StdMap>("std::unordered_map", files, hits, misses);
    BenchmarkRealLookup<DenseMap>("unordered_dense", files, hits, misses);
}

TEST_CASE("benchmark: hash store container, real hash index memory", "[.][lib][hashstore][benchmark][memory][real]") {
    const std::vector<std::filesystem::path> files{ FindRealHashFiles() };
    if (files.empty()) {
        SKIP("no CDB file, run acts download_hash_index");
    }

    std::string report{ "containers only, without the strings\n" };
    report += MeasureRealMemory<CountedStdMap>("std::unordered_map", files, false);
    report += MeasureRealMemory<CountedStdMap>("std::unordered_map, reserved", files, true);
    report += MeasureRealMemory<CountedDenseMap>("unordered_dense", files, false);
    report += MeasureRealMemory<CountedDenseMap>("unordered_dense, reserved", files, true);
    WARN(report);
}

TEST_CASE("benchmark: hash store container, memory", "[.][lib][hashstore][benchmark][memory]") {
    const BenchData data{ BuildData(BenchHashCount()) };

    std::string report{ std::format("{} hashes\n", data.keys.size()) };
    report += MeasureMemory<CountedStdMap>("std::unordered_map", data, false);
    report += MeasureMemory<CountedStdMap>("std::unordered_map, reserved", data, true);
    report += MeasureMemory<CountedDenseMap>("unordered_dense", data, false);
    report += MeasureMemory<CountedDenseMap>("unordered_dense, reserved", data, true);
    WARN(report);
}
