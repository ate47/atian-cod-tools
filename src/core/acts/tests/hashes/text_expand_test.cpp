#include <includes.hpp>

#include <catch2/catch_test_macros.hpp>
#include <tools/hashes/text_expand.hpp>

namespace {
    namespace text_expand = tool::hash::text_expand;

    template<size_t StrSize>
    struct ExpandMapVal {
        size_t tests{};
        char str[StrSize]{};
    };

    // the callbacks can be called by multiple threads: they only record the results, the asserts are done after
    template<size_t StrSize>
    struct ExpandMap {
        std::unordered_map<uint64_t, ExpandMapVal<StrSize>> map{};
        std::vector<std::string> unknown{};
        std::mutex mtx{};

        void Visit(const char* str) {
            uint64_t h{ ::hash::Hash64A(str) };
            std::lock_guard lg{ mtx };
            typename std::unordered_map<uint64_t, ExpandMapVal<StrSize>>::iterator it{ map.find(h) };
            if (it == map.end()) {
                unknown.emplace_back(str);
                return;
            }
            it->second.tests++;
        }

        void CheckAll() {
            std::string unknownStr{};
            for (const std::string& str : unknown) {
                unknownStr += " " + str;
            }
            INFO("unknown entries:" << unknownStr);
            CHECK(unknown.empty());

            size_t missing{};
            for (const std::pair<const uint64_t, ExpandMapVal<StrSize>>& entry : map) {
                if (!entry.second.tests) {
                    INFO("missing val for key " << entry.second.str);
                    CHECK(entry.second.tests);
                    missing++;
                }
            }
            CHECK(missing == 0);
        }
    };

    // fill the map with all the combinations of 3 characters
    void FillCharMap(ExpandMap<4>& map, const char* dict, size_t dictSize) {
        char buff[4]{};
        for (size_t i = 0; i < dictSize; i++) {
            for (size_t j = 0; j < dictSize; j++) {
                for (size_t k = 0; k < dictSize; k++) {
                    buff[0] = dict[i];
                    buff[1] = dict[j];
                    buff[2] = dict[k];

                    ExpandMapVal<4>& v{ map.map[::hash::Hash64A(buff)] };
                    std::memcpy(v.str, buff, sizeof(v.str));
                }
            }
        }
    }

    constexpr const char* DICT_MID = "_";

    const char* GenTmpStr(const char** strings, const char* mid) {
        static thread_local char buffer[0x200];

        char* b{ buffer };
        text_expand::MergeInto(b, sizeof(buffer), strings, mid);
        return b;
    }

    void RunDictTest(bool sync) {
        ExpandMap<32> map{};

        const char* dict[]{ "aaaaa", "bbbb", "ccc", "eeeee", "ddd", "gggggg", nullptr };
        constexpr size_t dictSize = sizeof(dict) / sizeof(*dict);

        const char* arr[4]{};
        char buff[0x100]{};
        for (size_t i = 0; i < dictSize; i++) {
            for (size_t j = 0; j < dictSize; j++) {
                for (size_t k = 0; k < dictSize; k++) {
                    arr[0] = dict[i];
                    arr[1] = dict[j];
                    arr[2] = dict[k];
                    text_expand::MergeInto(buff, sizeof(buff), arr, DICT_MID);

                    ExpandMapVal<32>& v{ map.map[::hash::Hash64A(buff)] };
                    std::memcpy(v.str, buff, std::min(sizeof(v.str), sizeof(buff)));
                }
            }
        }

        text_expand::AsyncStop as{};

        BS::thread_pool pool{ sync ? 1u : 4u };
        text_expand::GetDynamicAsyncDictPtr(
            dictSize * dictSize * dictSize,
            [](const char** strs, void* data) { ((ExpandMap<32>*)data)->Visit(GenTmpStr(strs, DICT_MID)); },
            dict,
            &pool,
            &map,
            &as
        );

        pool.wait();
        as.running = false;

        map.CheckAll();
    }
} // namespace

TEST_CASE("text expand: sync", "[hashes][text_expand]") {
    ExpandMap<4> map{};

    char dict[]{ "abcdefgh" };
    constexpr size_t dictSize = sizeof(dict);

    FillCharMap(map, dict, dictSize);

    text_expand::GetDynamicPtr(
        dictSize * dictSize * dictSize,
        [](const char* str, void* data) { ((ExpandMap<4>*)data)->Visit(str); },
        &map,
        dict,
        dictSize
    );

    map.CheckAll();
}

TEST_CASE("text expand: async", "[hashes][text_expand]") {
    ExpandMap<4> map{};

    char dict[]{ "abcdefgh" };
    constexpr size_t dictSize = sizeof(dict);

    FillCharMap(map, dict, dictSize);

    text_expand::GetDynamicAsyncPtr(
        dictSize * dictSize * dictSize,
        [](const char* str, void* data) { ((ExpandMap<4>*)data)->Visit(str); },
        &map,
        dict,
        dictSize
    );

    map.CheckAll();
}

TEST_CASE("text expand: dictionary sync", "[hashes][text_expand]") { RunDictTest(true); }

TEST_CASE("text expand: dictionary async", "[hashes][text_expand]") { RunDictTest(false); }
