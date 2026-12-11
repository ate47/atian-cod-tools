#include <includes.hpp>

#include <catch2/catch_test_macros.hpp>
#include <tools/gsc/gsc_opcodes.hpp>
#include <utils/hash.hpp>

namespace {
    using namespace tool::gsc::opcode;

    using HashFunc = uint64_t (*)(const char*);
    using ChainHashFunc = uint64_t (*)(const char*, uint64_t);

    // the hash algorithm expected for a vm
    struct VmHashCase {
        const char* name;
        VMId vm;
        // hash of the names (functions, variables...)
        HashFunc field;
        // hash of the names with a start value (chained hashes), null if the vm doesn't support them
        ChainHashFunc fieldChain;
        // hash of the paths
        HashFunc path;
        ChainHashFunc pathChain;
    };

    uint64_t Acts(const char* str) { return hash::Hash64A(str); }
    uint64_t ActsChain(const char* str, uint64_t start) { return hash::Hash64A(str, start); }
    uint64_t T7(const char* str) { return hash::HashT7(str); }
    uint64_t T89(const char* str) { return hash::HashT89Scr(str); }
    uint64_t T10(const char* str) { return hash::HashT10Scr(str); }
    uint64_t T10Chain(const char* str, uint64_t start) { return hash::HashT10Scr(str, start); }
    uint64_t T10Sp(const char* str) { return hash::HashT10ScrSP(str); }
    uint64_t Jup(const char* str) { return hash::HashJupScr(str); }
    uint64_t JupChain(const char* str, uint64_t start) { return hash::HashJupScr(str, start); }
    uint64_t Path(const char* str) { return hash::Hash64(str); }
    uint64_t PathChain(const char* str, uint64_t start) { return hash::Hash64(str, start); }
    uint64_t PathIW(const char* str) { return hash::HashIWAsset(str); }
    uint64_t PathIWChain(const char* str, uint64_t start) { return hash::HashIWAsset(str, start); }

    const VmHashCase VM_HASH_CASES[]{
        // VMF_HASH_ACTS
        { "acts", VMI_ACTS_F1, Acts, ActsChain, Path, PathChain },
        // VMF_HASH_T7
        { "t7", VMI_T7_1C, T7, nullptr, Path, PathChain },
        // default hash (t8, t9)
        { "t8", VMI_T8_36, T89, nullptr, Path, PathChain },
        { "t9", VMI_T9_38, T89, nullptr, Path, PathChain },
        // VMF_HASH_CER + VMF_HASH_PATH_IW
        { "t10", VMI_T10_14, T10, T10Chain, PathIW, PathIWChain },
        { "bo7", VMI_SAT_1A, T10, T10Chain, PathIW, PathIWChain },
        // VMF_HASH_CER_SP + VMF_HASH_PATH_IW
        { "t10 sp", VMI_T10_0B, T10Sp, nullptr, PathIW, PathIWChain },
        // VMF_HASH_IW + VMF_HASH_PATH_IW
        { "jup", VMI_JUP_8B, Jup, JupChain, PathIW, PathIWChain },
    };

    const char* const NAMES[]{ "a", "test", "Some_Function", "scripts/shared/util", "scripts\\shared\\util" };
    constexpr uint64_t CHAIN_START{ 0x1234567890abcdefull };

    VmInfo* GetVmInfo(VMId vm) {
        VmInfo* info{};
        REQUIRE(IsValidVm(vm, info));
        REQUIRE(info != nullptr);
        return info;
    }
} // namespace

TEST_CASE("gsc vm: hash of the names", "[gsc][hash][vm]") {
    for (const VmHashCase& hcase : VM_HASH_CASES) {
        DYNAMIC_SECTION(hcase.name) {
            VmInfo* info{ GetVmInfo(hcase.vm) };

            for (const char* name : NAMES) {
                INFO("name: " << name);
                CHECK(info->HashField(name) == hcase.field(name));
                CHECK(info->HashField(std::string{ name }) == hcase.field(name));
            }

            // empty names
            CHECK(info->HashField("") == 0);
            CHECK(info->HashField(nullptr) == 0);
        }
    }
}

TEST_CASE("gsc vm: hash of the names with a start value", "[gsc][hash][vm]") {
    for (const VmHashCase& hcase : VM_HASH_CASES) {
        DYNAMIC_SECTION(hcase.name) {
            VmInfo* info{ GetVmInfo(hcase.vm) };

            for (const char* name : NAMES) {
                INFO("name: " << name);
                if (hcase.fieldChain) {
                    // the start value is the start of the hash
                    CHECK(info->HashField(name, CHAIN_START) == hcase.fieldChain(name, CHAIN_START));
                    CHECK(info->HashField(name, CHAIN_START) != info->HashField(name));
                } else {
                    // the vm can't chain the hashes
                    CHECK(info->HashField(name, CHAIN_START) == 0);
                }
            }
        }
    }
}

TEST_CASE("gsc vm: hash of the paths", "[gsc][hash][vm]") {
    for (const VmHashCase& hcase : VM_HASH_CASES) {
        DYNAMIC_SECTION(hcase.name) {
            VmInfo* info{ GetVmInfo(hcase.vm) };

            for (const char* name : NAMES) {
                INFO("name: " << name);
                CHECK(info->HashPath(name) == hcase.path(name));
                CHECK(info->HashPath(name, CHAIN_START) == hcase.pathChain(name, CHAIN_START));
                CHECK(info->HashPath(name, CHAIN_START) != info->HashPath(name));
                // the file path is hashed like a name
                CHECK(info->HashFilePath(name) == info->HashField(name));
                CHECK(info->HashFilePath(name, CHAIN_START) == info->HashField(name, CHAIN_START));
            }

            // empty paths
            CHECK(info->HashPath("") == 0);
            CHECK(info->HashPath(nullptr) == 0);
        }
    }
}

TEST_CASE("gsc vm: hash patterns", "[gsc][hash][vm]") {
    // the patterns are the hashes themselves, for all the vms
    for (const VmHashCase& hcase : VM_HASH_CASES) {
        DYNAMIC_SECTION(hcase.name) {
            VmInfo* info{ GetVmInfo(hcase.vm) };

            CHECK(info->HashField("hash_1234") == 0x1234);
            CHECK(info->HashField("var_abcdef") == 0xabcdef);
            CHECK(info->HashField("function_1") == 0x1);
            CHECK(info->HashField("namespace_ff") == 0xff);
            CHECK(info->HashField("script_10") == 0x10);
            CHECK(info->HashField("event_20") == 0x20);
            CHECK(info->HashPath("file_1234") == 0x1234);
            CHECK(info->HashPath("script_1234") == 0x1234);
        }
    }
}

TEST_CASE("gsc vm: hash is case and separator insensitive", "[gsc][hash][vm]") {
    for (const VmHashCase& hcase : VM_HASH_CASES) {
        DYNAMIC_SECTION(hcase.name) {
            VmInfo* info{ GetVmInfo(hcase.vm) };

            CHECK(info->HashField("TestName") == info->HashField("testname"));
            CHECK(info->HashPath("Scripts\\Shared\\Util") == info->HashPath("scripts/shared/util"));
        }
    }
}
