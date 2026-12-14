#include <includes.hpp>

#include <catch2/catch_test_macros.hpp>
#include <tools/gsc/gsc_opcodes.hpp>

namespace {
    using namespace tool::gsc::opcode;

    // all the real platforms, PLATFORM_UNKNOWN and PLATFORM_COUNT excluded
    std::vector<Platform> AllPlatforms() {
        std::vector<Platform> plts{};
        for (int i = PLATFORM_UNKNOWN + 1; i < PLATFORM_COUNT; i++) {
            plts.push_back((Platform)i);
        }
        return plts;
    }
} // namespace

TEST_CASE("vminfo platforms", "[lib][gsc][opcodes]") {
    SECTION("empty vm has no platform") {
        VmInfo vm{};
        for (Platform plt : AllPlatforms()) {
            REQUIRE_FALSE(vm.HasPlatform(plt));
            REQUIRE_FALSE(vm.IsPlatformBigEndian(plt));
        }
    }

    SECTION("each platform is stored independently, including the ones past the 8th bit") {
        // the platform masks used to be 8 bits wide, PLATFORM_MW4 (9) was lost
        REQUIRE(PLATFORM_COUNT > 8);

        for (Platform plt : AllPlatforms()) {
            VmInfo vm{};
            vm.AddPlatform(plt);
            vm.SetPlatformBigEndian(plt);

            for (Platform other : AllPlatforms()) {
                INFO("added: " << (int)plt << ", checked: " << (int)other);
                REQUIRE(vm.HasPlatform(other) == (other == plt));
                REQUIRE(vm.IsPlatformBigEndian(other) == (other == plt));
            }
        }
    }

    SECTION("all platforms together") {
        VmInfo vm{};
        for (Platform plt : AllPlatforms()) {
            vm.AddPlatform(plt);
        }
        for (Platform plt : AllPlatforms()) {
            REQUIRE(vm.HasPlatform(plt));
            REQUIRE_FALSE(vm.IsPlatformBigEndian(plt));
        }
    }

    SECTION("the endian mask is independent from the platform mask") {
        VmInfo vm{};
        vm.AddPlatform(PLATFORM_PC);
        vm.AddPlatform(PLATFORM_MW4);
        vm.SetPlatformBigEndian(PLATFORM_MW4);

        REQUIRE(vm.HasPlatform(PLATFORM_PC));
        REQUIRE(vm.HasPlatform(PLATFORM_MW4));
        REQUIRE_FALSE(vm.IsPlatformBigEndian(PLATFORM_PC));
        REQUIRE(vm.IsPlatformBigEndian(PLATFORM_MW4));
    }

    SECTION("unknown platform is ignored") {
        VmInfo vm{};
        vm.AddPlatform(PLATFORM_UNKNOWN);
        vm.SetPlatformBigEndian(PLATFORM_UNKNOWN);
        REQUIRE(vm.platforms == 0);
        REQUIRE(vm.platformEndians == 0);
        REQUIRE_FALSE(vm.HasPlatform(PLATFORM_UNKNOWN));
        REQUIRE_FALSE(vm.IsPlatformBigEndian(PLATFORM_UNKNOWN));
    }
}
