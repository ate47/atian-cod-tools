#include <includes.hpp>

#include <catch2/catch_test_macros.hpp>
#include <utils/utils.hpp>
#include <tests/test_utils.hpp>

/*
 * Strings
 */

TEST_CASE("utils: EqualIgnoreCase", "[lib][utils]") {
    CHECK(utils::EqualIgnoreCase("Hello", "hELLO"));
    CHECK(utils::EqualIgnoreCase("", ""));
    // the path separators are the same
    CHECK(utils::EqualIgnoreCase("scripts\\shared", "SCRIPTS/shared"));

    CHECK_FALSE(utils::EqualIgnoreCase("abc", "abd"));
    CHECK_FALSE(utils::EqualIgnoreCase("abc", "abcd"));
    CHECK_FALSE(utils::EqualIgnoreCase("abcd", "abc"));

    const std::string str{ "Value" };
    CHECK(utils::EqualIgnoreCase(str, "vALUE"));
    CHECK(utils::EqualIgnoreCase("vALUE", str));
    CHECK(utils::EqualIgnoreCase(str, std::string{ "VALUE" }));
}

TEST_CASE("utils: UpperCase, LowerCase and MapString", "[lib][utils]") {
    char buffer[]{ "Hello World 42!" };

    CHECK(std::string{ utils::UpperCase(buffer) } == "HELLO WORLD 42!");
    CHECK(std::string{ utils::LowerCase(buffer) } == "hello world 42!");

    // the string is edited in place
    CHECK(std::string{ buffer } == "hello world 42!");

    CHECK(std::string{ utils::MapString(buffer, [](char c) -> char {
              return c == ' ' ? '_' : c;
          }) } == "hello_world_42!");

    char empty[]{ "" };
    CHECK(std::string{ utils::UpperCase(empty) }.empty());
}

TEST_CASE("utils: va", "[lib][utils]") {
    CHECK(std::string{ utils::va("%d-%s-%x", 5, "x", 255) } == "5-x-ff");

    // the buffers are different for the successive calls
    char* a{ utils::va("first") };
    char* b{ utils::va("second") };
    CHECK(a != b);
    CHECK(std::string{ a } == "first");
    CHECK(std::string{ b } == "second");

    char* clone{ utils::CloneString("clone") };
    CHECK(std::string{ clone } == "clone");
}

TEST_CASE("utils: FormatString", "[lib][utils]") {
    const std::string input{ "a\nb\tc\r\"q\"\\" };
    const std::string expected{ "a\\nb\\tc\\r\\\"q\\\"\\\\" };
    CHECK(utils::FormatString(input.c_str()) == expected);

    // not printable characters
    std::string control{ "x" };
    control.push_back(0x01);
    control.push_back((char)0xC3);
    CHECK(utils::FormatString(control.c_str()) == "x\\x01\\xc3");

    CHECK(utils::FormatString("plain text 123") == "plain text 123");
    CHECK(utils::FormatString("") == "");

    SECTION("streams") {
        std::ostringstream os{};
        utils::PrintFormattedString(os, nullptr);
        CHECK(os.str() == "nullptr");

        // with a length, the string can contain \0
        std::ostringstream osLen{};
        const char data[]{ 'a', 0, 'b' };
        utils::PrintFormattedString(osLen, data, sizeof(data));
        CHECK(osLen.str() == "a\\x00b");

        std::ostringstream osJson{};
        std::string jsonInput{ "a\n\"" };
        jsonInput.push_back(0x01);
        utils::PrintFormattedStringJson(osJson, jsonInput.c_str());
        CHECK(osJson.str() == "a\\n\\\"\\u0001");
    }
}

TEST_CASE("utils: ParseFormatInt", "[lib][utils]") {
    CHECK(utils::ParseFormatInt("0") == 0);
    CHECK(utils::ParseFormatInt("42") == 42);
    CHECK(utils::ParseFormatInt("-5") == -5);
    CHECK(utils::ParseFormatInt("0x1F") == 31);
    CHECK(utils::ParseFormatInt("0b101") == 5);
    CHECK(utils::ParseFormatInt("017") == 15);

    CHECK_THROWS_AS(utils::ParseFormatInt(""), std::runtime_error);
    CHECK_THROWS_AS(utils::ParseFormatInt(nullptr), std::runtime_error);
}

TEST_CASE("utils: FancyNumber", "[lib][utils]") {
    CHECK(std::string{ utils::FancyNumber(0) } == "0");
    CHECK(std::string{ utils::FancyNumber(999) } == "999");
    CHECK(std::string{ utils::FancyNumber(1000) } == "1K");
    CHECK(std::string{ utils::FancyNumber(1500) } == "1K");
    CHECK(std::string{ utils::FancyNumber(999999) } == "999K");
    CHECK(std::string{ utils::FancyNumber(2500000) } == "2M");
    CHECK(std::string{ utils::FancyNumber(3500000000ull) } == "3G");

    // base 1024
    CHECK(std::string{ utils::FancyNumber(1023, false) } == "1023");
    CHECK(std::string{ utils::FancyNumber(1024, false) } == "1K");
    CHECK(std::string{ utils::FancyNumber(5 * 1024 * 1024ull, false) } == "5M");
}

// 1000 * 1000 is 1000K
TEST_CASE("utils: FancyNumber on the unit limits", "[lib][utils][!mayfail]") {
    CHECK(std::string{ utils::FancyNumber(1000000) } == "1M");
    CHECK(std::string{ utils::FancyNumber(1000000000) } == "1G");
    CHECK(std::string{ utils::FancyNumber(1024 * 1024, false) } == "1M");
}

TEST_CASE("utils: IsProbablyHex", "[lib][utils]") {
    CHECK_FALSE(utils::IsProbablyHex(0));
    CHECK_FALSE(utils::IsProbablyHex(-1));
    CHECK_FALSE(utils::IsProbablyHex(100));
    CHECK_FALSE(utils::IsProbablyHex(0x7FF));
    CHECK_FALSE(utils::IsProbablyHex(0x12345678));

    CHECK(utils::IsProbablyHex(0x800));
    CHECK(utils::IsProbablyHex(0x1000));
    CHECK(utils::IsProbablyHex(0xFFFFFF00));
}

TEST_CASE("utils: ctob", "[lib][utils]") {
    CHECK(utils::ctob('0') == 0);
    CHECK(utils::ctob('9') == 9);
    CHECK(utils::ctob('a') == 10);
    CHECK(utils::ctob('F') == 15);
    CHECK_THROWS_AS(utils::ctob('g'), std::invalid_argument);
    CHECK_THROWS_AS(utils::ctob(' '), std::invalid_argument);
}

TEST_CASE("utils: string conversions", "[lib][utils]") {
    CHECK(utils::StrToWStr("hello") == L"hello");
    CHECK(utils::WStrToStr(L"hello") == "hello");
    CHECK(utils::WStrToStr(utils::StrToWStr("round trip 123")) == "round trip 123");
}

/*
 * Numbers and buffers
 */

TEST_CASE("utils: CatLocated", "[lib][utils]") {
    CHECK(utils::CatLocated(0x11223344, 0x55667788) == 0x5566778811223344ull);
    std::pair<uint32_t, uint32_t> located{ utils::UnCatLocated(0x5566778811223344ull) };
    CHECK(located.first == 0x11223344);
    CHECK(located.second == 0x55667788);

    CHECK(utils::CatLocated32(0x1122, 0x3344) == 0x33441122u);
    std::pair<uint16_t, uint16_t> located32{ utils::UnCatLocated32(0x33441122u) };
    CHECK(located32.first == 0x1122);
    CHECK(located32.second == 0x3344);

    CHECK(utils::CatLocated16(0x11, 0x22) == 0x2211);
    std::pair<byte, byte> located16{ utils::UnCatLocated16(0x2211) };
    CHECK(located16.first == 0x11);
    CHECK(located16.second == 0x22);

    // round trip
    std::pair<uint32_t, uint32_t> trip{ utils::UnCatLocated(utils::CatLocated(0xFFFFFFFF, 1)) };
    CHECK(trip.first == 0xFFFFFFFF);
    CHECK(trip.second == 1);
}

TEST_CASE("utils: GetMaxSize", "[lib][utils]") {
    CHECK(utils::GetMaxSize<uint8_t>() == 0xFF);
    CHECK(utils::GetMaxSize<int8_t>() == 0x7F);
    CHECK(utils::GetMaxSize<uint16_t>() == 0xFFFF);
    CHECK(utils::GetMaxSize<int16_t>() == 0x7FFF);
    CHECK(utils::GetMaxSize<uint32_t>() == 0xFFFFFFFF);
}

TEST_CASE("utils: alignment", "[lib][utils]") {
    CHECK(utils::Aligned<uint32_t, size_t>(size_t{ 0 }) == 0);
    CHECK(utils::Aligned<uint32_t, size_t>(size_t{ 1 }) == 4);
    CHECK(utils::Aligned<uint32_t, size_t>(size_t{ 4 }) == 4);
    CHECK(utils::Aligned<uint32_t, size_t>(size_t{ 5 }) == 8);
    CHECK(utils::Aligned<uint64_t, size_t>(size_t{ 9 }) == 16);
    CHECK(utils::AlignedC<uint32_t, size_t>(size_t{ 9 }) == 12);
    CHECK(utils::Aligned<size_t>(size_t{ 5 }, 8) == 8);
    CHECK(utils::Aligned<size_t>(size_t{ 16 }, 8) == 16);

    alignas(16) byte buffer[32]{};
    CHECK(utils::Aligned<uint64_t>(buffer + 1) == buffer + 8);
    CHECK(utils::Aligned<uint64_t>(buffer + 8) == buffer + 8);
}

TEST_CASE("utils: SwapByte", "[lib][utils]") {
    uint32_t v32{ 0x01020304 };
    utils::SwapByte(&v32, sizeof(v32));
    CHECK(v32 == 0x04030201);

    uint16_t v16{ 0x0102 };
    utils::SwapByte(&v16, sizeof(v16));
    CHECK(v16 == 0x0201);

    uint8_t v8{ 0x12 };
    utils::SwapByte(&v8, sizeof(v8));
    CHECK(v8 == 0x12);
}

TEST_CASE("utils: write into a buffer", "[lib][utils]") {
    std::vector<byte> data{};

    SECTION("values") {
        CHECK(utils::WriteValue<uint32_t>(data, 0x04030201u) == 0);
        CHECK(utils::WriteValue<uint16_t>(data, (uint16_t)0x0605) == 4);
        const std::vector<byte> expected{ 1, 2, 3, 4, 5, 6 };
        CHECK(data == expected);

        // raw pointer
        const byte raw[]{ 7, 8 };
        CHECK(utils::WriteValue(data, raw, sizeof(raw)) == 6);
        CHECK(data.size() == 8);
        CHECK(data[7] == 8);
    }

    SECTION("strings") {
        CHECK(utils::WriteString(data, "hi") == 0);
        CHECK(utils::WriteString(data, "x") == 3);
        const std::vector<byte> expected{ 'h', 'i', 0, 'x', 0 };
        CHECK(data == expected);
    }

    SECTION("sized strings") {
        CHECK(utils::WriteSizedString<uint8_t>(data, "abc") == 0);
        const std::vector<byte> expected{ 3, 'a', 'b', 'c' };
        CHECK(data == expected);

        const std::string tooLong(300, 'x');
        CHECK_THROWS_AS(utils::WriteSizedString<uint8_t>(data, tooLong.c_str()), std::runtime_error);
        // 300 chars are fine with 16 bits
        CHECK_NOTHROW(utils::WriteSizedString<uint16_t>(data, tooLong.c_str()));
    }

    SECTION("padded values") {
        CHECK(utils::WritePaddedValue<uint32_t, uint8_t>(data, (uint8_t)5) == 0);
        const std::vector<byte> expected{ 5, 0, 0, 0 };
        CHECK(data == expected);
    }

    SECTION("allocations") {
        CHECK(utils::Allocate(data, 4) == 0);
        CHECK(utils::Allocate(data, 2) == 4);
        CHECK(data.size() == 6);
        CHECK(std::all_of(data.begin(), data.end(), [](byte b) { return b == 0; }));

        uint32_t& value{ utils::Allocate<uint32_t>(data) };
        value = 0xAABBCCDD;
        CHECK(data.size() == 10);
        CHECK(*(uint32_t*)&data[6] == 0xAABBCCDD);
    }

    SECTION("into a stream") {
        std::ostringstream os{};
        utils::WriteValue<uint16_t>(os, (uint16_t)0x0201);
        CHECK(os.str() == std::string{ "\x01\x02", 2 });
    }
}

TEST_CASE("utils: CloseEnd", "[lib][utils]") {
    int closed{};
    {
        utils::CloseEnd ce{ [&closed] { closed++; } };
        CHECK(closed == 0);
    }
    CHECK(closed == 1);
}

TEST_CASE("utils: PtrOrElse", "[lib][utils]") {
    int a{ 1 };
    int b{ 2 };
    CHECK(utils::PtrOrElse(&a, &b) == &a);
    CHECK(utils::PtrOrElse<int>(nullptr, &b) == &b);
    CHECK(utils::PtrOrElse<int>(nullptr) == nullptr);
}

/*
 * Paths
 */

TEST_CASE("utils: IsSubDir", "[lib][utils]") {
    CHECK(utils::IsSubDir("a/b", "a/b/c"));
    CHECK(utils::IsSubDir("a", "a"));
    // the child is smaller than the parent
    CHECK_FALSE(utils::IsSubDir("a/b/c", "a/b"));
    CHECK_FALSE(utils::IsSubDir("a/b", "a"));
}

// the name of the parent element is compared to itself
TEST_CASE("utils: IsSubDir with different names", "[lib][utils][!mayfail]") {
    CHECK_FALSE(utils::IsSubDir("a/b", "x/y/z"));
    CHECK_FALSE(utils::IsSubDir("a/b", "a/c/d"));
    CHECK(utils::IsSubDir("A/B", "a/b/c"));
}

/*
 * Files
 */

TEST_CASE("utils: read and write files", "[lib][utils][files]") {
    acts_test::TempDir dir{ "utils_files" };
    const std::filesystem::path file{ dir / "data.bin" };

    // binary data with zeros
    const std::vector<byte> content{ 'a', 0, 'b', 0xFF, '\r', '\n', 'c' };

    SECTION("vector") {
        REQUIRE(utils::WriteFile(file, content));

        std::vector<byte> read{};
        REQUIRE(utils::ReadFile(file, read));
        CHECK(read == content);

        // append
        REQUIRE(utils::ReadFile(file, read, true));
        CHECK(read.size() == content.size() * 2);
    }

    SECTION("string") {
        const std::string text{ "line 1\nline 2\r\nline 3" };
        REQUIRE(utils::WriteFile(file, text));

        std::string read{};
        REQUIRE(utils::ReadFile(file, read));
        // the files are read in binary mode
        CHECK(read == text);

        REQUIRE(utils::ReadFile(file, read, true));
        CHECK(read == text + text);
    }

    SECTION("pointer") {
        REQUIRE(utils::WriteFile(file, content.data(), content.size()));
        std::vector<byte> read{};
        REQUIRE(utils::ReadFile(file, read));
        CHECK(read == content);
    }

    SECTION("empty file") {
        REQUIRE(utils::WriteFile(file, std::string{}));
        std::string read{ "not empty" };
        REQUIRE(utils::ReadFile(file, read));
        CHECK(read.empty());
    }

    SECTION("missing file") {
        std::string readString{};
        std::vector<byte> readVector{};
        CHECK_FALSE(utils::ReadFile(dir / "missing.bin", readString));
        CHECK_FALSE(utils::ReadFile(dir / "missing.bin", readVector));
    }

    SECTION("read with a custom allocator") {
        REQUIRE(utils::WriteFile(file, std::string{ "abc" }));

        size_t len{};
        void* ptr{ utils::ReadFilePtr(file, &len, [](size_t size) { return std::malloc(size); }) };
        REQUIRE(ptr != nullptr);
        CHECK(len == 3);
        // the buffer is null terminated
        CHECK(std::string{ (const char*)ptr } == "abc");
        std::free(ptr);

        CHECK(utils::ReadFilePtr(dir / "missing.bin", &len, [](size_t size) { return std::malloc(size); }) == nullptr);
    }

    SECTION("read not aligned") {
        REQUIRE(utils::WriteFile(file, std::string{ "abcd" }));

        void* buffer{};
        size_t size{};
        REQUIRE(utils::ReadFileNotAlign(file, buffer, size, true));
        REQUIRE(buffer != nullptr);
        CHECK(size == 4);
        CHECK(std::string{ (const char*)buffer } == "abcd");
        std::free(buffer);
    }

    SECTION("read aligned") {
        REQUIRE(utils::WriteFile(file, std::string{ "abcdefgh" }));

        std::vector<byte> buffer{};
        void* aligned{};
        size_t size{};
        REQUIRE(utils::ReadFileAlign(file, buffer, aligned, size));
        CHECK(size == 8);
        CHECK(((uintptr_t)aligned & 0xF) == 0);
        CHECK(!std::memcmp(aligned, "abcdefgh", 8));
    }

    SECTION("write in a missing directory") {
        CHECK_FALSE(utils::WriteFile(dir / "missing_dir" / "file.bin", content));
    }
}

TEST_CASE("utils: file lists", "[lib][utils][files]") {
    acts_test::TempDir dir{ "utils_filelist" };
    dir.Write("a.gsc", "a");
    dir.Write("sub/b.csc", "b");
    dir.Write("sub/c.txt", "c");
    dir.Write("sub/deep/d.gsc", "d");

    SECTION("all the files") {
        std::vector<std::filesystem::path> files{};
        utils::GetFileRecurse(dir.Path(), files);
        CHECK(files.size() == 4);
    }

    SECTION("extensions") {
        std::vector<std::filesystem::path> files{};
        utils::GetFileRecurseExt(dir.Path(), files, ".gsc\0.csc\0");
        CHECK(files.size() == 3);
    }

    SECTION("extensions with relative paths") {
        std::vector<std::filesystem::path> files{};
        utils::GetFileRecurseExt(dir.Path(), files, ".gsc\0", true);
        std::sort(files.begin(), files.end());
        REQUIRE(files.size() == 2);
        CHECK(files[0] == std::filesystem::path{ "a.gsc" });
        CHECK(files[1] == std::filesystem::path{ "sub/deep/d.gsc" });
    }

    SECTION("predicate") {
        std::vector<std::filesystem::path> files{};
        utils::GetFileRecurse(
            dir.Path(),
            files,
            [](const std::filesystem::path& p) { return p.filename() == "c.txt"; },
            true
        );
        REQUIRE(files.size() == 1);
        CHECK(files[0] == std::filesystem::path{ "sub/c.txt" });
    }

    SECTION("a file is returned as is") {
        std::vector<std::filesystem::path> files{};
        utils::GetFileRecurse(dir / "a.gsc", files);
        REQUIRE(files.size() == 1);
        CHECK(files[0] == dir / "a.gsc");
    }

    SECTION("missing directory") {
        std::vector<std::filesystem::path> files{};
        utils::GetFileRecurse(dir / "missing", files);
        CHECK(files.empty());
    }
}

TEST_CASE("utils: program directory", "[lib][utils][files]") { CHECK(std::filesystem::exists(utils::GetProgDir())); }
