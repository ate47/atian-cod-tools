#include <includes.hpp>

#include <catch2/catch_test_macros.hpp>
#include <core/bytebuffer.hpp>
#include <core/bytebuffer_file.hpp>

namespace {
    using core::bytebuffer::ByteBuffer;
    using core::bytebuffer::FileReader;
} // namespace

TEST_CASE("byte buffer: constructors and positions", "[lib][bytebuffer]") {
    std::vector<byte> vec{ 1, 2, 3, 4, 5, 6, 7, 8 };
    std::string str{ "abcdefgh" };
    byte raw[]{ 1, 2, 3, 4 };

    ByteBuffer fromVector{ vec };
    ByteBuffer fromString{ str };
    ByteBuffer fromPtr{ raw, sizeof(raw) };
    ByteBuffer fromPtrOffset{ raw, sizeof(raw), 2 };

    CHECK(fromVector.Length() == 8);
    CHECK(fromVector.Size() == 8);
    CHECK(fromString.Length() == 8);
    CHECK(fromPtr.Length() == 4);

    CHECK(fromVector.Loc() == 0);
    CHECK(fromVector.Remaining() == 8);
    CHECK_FALSE(fromVector.End());

    CHECK(fromPtrOffset.Loc() == 2);
    CHECK(fromPtrOffset.Remaining() == 2);

    // the buffer isn't copied
    CHECK(fromVector.GetBuffer() == vec.data());
    CHECK(fromPtr.GetBuffer() == raw);
}

TEST_CASE("byte buffer: reading", "[lib][bytebuffer]") {
    std::vector<byte> data{ 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09 };
    ByteBuffer bb{ data };

    CHECK(bb.CanRead(4));
    CHECK(bb.CanRead(9));
    CHECK_FALSE(bb.CanRead(10));

    // little endian machine
    CHECK(bb.Read<uint8_t>() == 0x01);
    CHECK(bb.Loc() == 1);
    CHECK(bb.Read<uint16_t>() == 0x0302);
    CHECK(bb.Read<uint32_t>() == 0x07060504);
    CHECK(bb.Remaining() == 2);

    byte out[2]{};
    bb.Read(out, sizeof(out));
    CHECK(out[0] == 0x08);
    CHECK(out[1] == 0x09);
    CHECK(bb.End());
    CHECK(bb.Remaining() == 0);

    SECTION("reading too much") {
        CHECK_THROWS_AS(bb.Read<uint8_t>(), std::runtime_error);
        CHECK_THROWS_AS(bb.Read(out, 1), std::runtime_error);
    }
}

TEST_CASE("byte buffer: goto, skip and align", "[lib][bytebuffer]") {
    std::vector<byte> data(16, 0);
    for (size_t i = 0; i < data.size(); i++) {
        data[i] = (byte)i;
    }
    ByteBuffer bb{ data };

    bb.Goto(5);
    CHECK(bb.Loc() == 5);
    CHECK(bb.Read<uint8_t>() == 5);

    bb.GotoEnd();
    CHECK(bb.Loc() == 16);
    CHECK(bb.End());

    // goto the end is valid, after is not
    CHECK_NOTHROW(bb.Goto(16));
    CHECK_THROWS_AS(bb.Goto(17), std::runtime_error);

    bb.Goto(0);
    bb.Skip(3);
    CHECK(bb.Loc() == 3);
    bb.Skip<uint32_t>(2);
    CHECK(bb.Loc() == 11);

    bb.Goto(1);
    bb.Align<uint32_t>();
    CHECK(bb.Loc() == 4);
    bb.Align<uint32_t>();
    CHECK(bb.Loc() == 4);
    bb.Align(8);
    CHECK(bb.Loc() == 8);
}

TEST_CASE("byte buffer: location stack", "[lib][bytebuffer]") {
    std::vector<byte> data(32, 0);
    ByteBuffer bb{ data };

    bb.Goto(4);
    bb.PushLocation();
    bb.Goto(10);
    bb.PushLocation();
    bb.Goto(20);

    bb.PopLocation();
    CHECK(bb.Loc() == 10);
    bb.PopLocation();
    CHECK(bb.Loc() == 4);

    CHECK_THROWS_AS(bb.PopLocation(), std::runtime_error);

    for (size_t i = 0; i < core::bytebuffer::BYTE_BUFFER_MAX_LOC_STACK; i++) {
        bb.PushLocation();
    }
    CHECK_THROWS_AS(bb.PushLocation(), std::runtime_error);
}

TEST_CASE("byte buffer: endian", "[lib][bytebuffer]") {
    std::vector<byte> data{ 0x12, 0x34, 0x56, 0x78, 0x12, 0x34, 0x56, 0x78 };
    ByteBuffer bb{ data };

    CHECK(bb.GetEndian() == std::endian::native);

    bb.SetEndian(std::endian::big);
    CHECK(bb.GetEndian() == std::endian::big);
    CHECK(bb.ReadNumber<uint32_t>() == 0x12345678);

    bb.SetEndian(std::endian::little);
    CHECK(bb.ReadNumber<uint32_t>() == 0x78563412);

    SECTION("endian stack") {
        bb.Goto(0);
        bb.SetEndian(std::endian::big);
        bb.PushEndian();
        bb.SetEndian(std::endian::little);
        CHECK(bb.ReadNumber<uint16_t>() == 0x3412);
        bb.PopEndian();
        CHECK(bb.GetEndian() == std::endian::big);
        CHECK(bb.ReadNumber<uint16_t>() == 0x5678);

        CHECK_THROWS_AS(bb.PopEndian(), std::runtime_error);
    }
}

TEST_CASE("byte buffer: variable length numbers", "[lib][bytebuffer]") {
    SECTION("vbyte, the first bytes have the highest bits") {
        std::vector<byte> data{ 0x7F, 0x81, 0x00, 0x82, 0x01 };
        ByteBuffer bb{ data };
        CHECK(bb.ReadVByte() == 127);
        CHECK(bb.ReadVByte() == 128);
        CHECK(bb.ReadVByte() == 257);
        CHECK(bb.End());
    }

    SECTION("inverted vbyte, the first bytes have the lowest bits") {
        std::vector<byte> data{ 0x85, 0x01, 0x82 };
        ByteBuffer bb{ data };
        CHECK(bb.ReadVByteInv() == 5);
        CHECK(bb.ReadVByteInv() == 257);
        CHECK(bb.End());
    }

    SECTION("signed vbyte") {
        std::vector<byte> data{ 0x04, 0x05, 0x00 };
        ByteBuffer bb{ data };
        CHECK(bb.ReadSignedVByte() == 2);
        CHECK(bb.ReadSignedVByte() == -3);
        CHECK(bb.ReadSignedVByte() == 0);
    }

    SECTION("truncated") {
        std::vector<byte> data{ 0x81 };
        ByteBuffer bb{ data };
        CHECK_THROWS_AS(bb.ReadVByte(), std::runtime_error);
    }
}

TEST_CASE("byte buffer: strings", "[lib][bytebuffer]") {
    SECTION("sized strings") {
        std::vector<byte> data{ 3, 'a', 'b', 'c', 2, 0, 'd', 'e' };
        ByteBuffer bb{ data };

        uint8_t len{};
        CHECK(bb.ReadSizedString<uint8_t>(&len) == "abc");
        CHECK(len == 3);
        CHECK(bb.ReadSizedString<uint16_t>() == "de");
        CHECK(bb.End());
    }

    SECTION("vbyte sized strings") {
        std::vector<byte> data{ 2, 'a', 'b', 0x83, 'x', 'y', 'z' };
        ByteBuffer bb{ data };

        uint64_t len{};
        CHECK(bb.ReadVByteSizedString(&len) == "ab");
        CHECK(len == 2);
        // inverted: the last byte has the highest bit
        CHECK(bb.ReadVByteInvSizedString(&len) == "xyz");
        CHECK(len == 3);
    }

    SECTION("zero terminated strings") {
        std::vector<byte> data{ 'h', 'e', 'l', 'l', 'o', 0, 'x', 0 };
        ByteBuffer bb{ data };

        uint64_t len{};
        CHECK(bb.ReadUnkString(&len) == "hello");
        CHECK(len == 5);
        CHECK(bb.Loc() == 6);
        CHECK(bb.ReadUnkString() == "x");
        CHECK(bb.End());
    }

    SECTION("long zero terminated strings") {
        std::string text(100, 'z');
        std::vector<byte> data(text.begin(), text.end());
        data.push_back(0);
        ByteBuffer bb{ data };
        CHECK(bb.ReadUnkString() == text);
    }

    SECTION("pointers to strings") {
        std::vector<byte> data{ 'a', 'b', 'c', 0, 'd', ',', 'e', 0 };
        ByteBuffer bb{ data };

        size_t len{};
        const char* first{ bb.ReadString(&len) };
        CHECK(std::string{ first } == "abc");
        CHECK(len == 3);
        CHECK(first == (const char*)data.data());
        CHECK(bb.Loc() == 4);

        // read until a custom character
        const char* second{ bb.ReadString(&len, ',') };
        CHECK(len == 1);
        CHECK(second == (const char*)data.data() + 4);
        CHECK(bb.Loc() == 6);
    }
}

TEST_CASE("byte buffer: objects, arrays and pointers", "[lib][bytebuffer]") {
    struct TestStruct {
        uint32_t a;
        uint32_t b;
    };
    std::vector<byte> data{ 1, 0, 0, 0, 2, 0, 0, 0, 3, 0, 4, 0, 5, 0 };
    ByteBuffer bb{ data };

    std::unique_ptr<TestStruct> obj{ bb.ReadObject<TestStruct>() };
    CHECK(obj->a == 1);
    CHECK(obj->b == 2);

    std::unique_ptr<uint16_t[]> arr{ bb.ReadArray<uint16_t>(3) };
    CHECK(arr[0] == 3);
    CHECK(arr[1] == 4);
    CHECK(arr[2] == 5);
    CHECK(bb.End());

    bb.Goto(8);
    uint16_t* ptr{ bb.ReadPtr<uint16_t>(2) };
    // the pointer is in the buffer
    CHECK((byte*)ptr == data.data() + 8);
    CHECK(bb.Loc() == 12);
    CHECK(bb.Ptr<byte>() == data.data() + 12);
    CHECK(bb.Ptr<byte>(1) == data.data() + 13);

    CHECK_THROWS_AS(bb.ReadPtr<uint32_t>(), std::runtime_error);
    CHECK_THROWS_AS(bb.ReadArray<uint32_t>(2), std::runtime_error);
}

TEST_CASE("byte buffer: search", "[lib][bytebuffer]") {
    std::vector<byte> data{ 1, 2, 3, 4, 2, 3, 9 };
    ByteBuffer bb{ data };

    byte pattern[]{ 2, 3 };
    byte missing[]{ 7, 7 };

    CHECK(bb.Find(pattern, sizeof(pattern)) == 1);
    CHECK(bb.Find(pattern, sizeof(pattern), 2) == 4);
    CHECK(bb.Find(pattern, sizeof(pattern), 5) == std::string::npos);
    CHECK(bb.Find(missing, sizeof(missing)) == std::string::npos);

    const std::vector<size_t> expected{ 1, 4 };
    CHECK(bb.FindAll(pattern, sizeof(pattern)) == expected);
    CHECK(bb.FindAll(missing, sizeof(missing)).empty());

    SECTION("masks") {
        byte maskedPattern[]{ 0x00, 0x00 };
        byte mask[]{ 0xF0, 0xF0 };
        // the high nibble is 0 for all the bytes
        CHECK(bb.FindMasked(maskedPattern, mask, sizeof(maskedPattern)) == 0);
        CHECK(bb.FindAllMasked(maskedPattern, mask, sizeof(maskedPattern)).size() == 6);

        byte exact[]{ 0x04, 0x02 };
        byte exactMask[]{ 0xFF, 0xFF };
        CHECK(bb.FindMasked(exact, exactMask, sizeof(exact)) == 3);
        CHECK(bb.FindMasked(exact, exactMask, sizeof(exact), 4) == std::string::npos);
    }
}

// Find and FindAll use Ptr(curr) with a location already relative to the buffer, and Ptr adds the current position
TEST_CASE("byte buffer: search from the current position", "[lib][bytebuffer][!mayfail]") {
    std::vector<byte> data{ 1, 2, 3, 4, 2, 3, 9 };
    ByteBuffer bb{ data };
    byte pattern[]{ 2, 3 };

    bb.Goto(2);
    CHECK(bb.Find(pattern, sizeof(pattern)) == 4);

    const std::vector<size_t> expected{ 4 };
    CHECK(bb.FindAll(pattern, sizeof(pattern)) == expected);
}

TEST_CASE("file reader: reading", "[lib][bytebuffer]") {
    const std::string content{ std::string{ "\x01\x00\x00\x00\x02\x00\x00\x00", 8 } + "abc" };
    std::istringstream is{ content };

    FileReader reader{ is };

    CHECK(reader.Length() == 11);
    CHECK(reader.Loc() == 0);
    CHECK(reader.Remaining() == 11);

    CHECK(reader.Read<uint32_t>() == 1);
    CHECK(reader.Read<uint32_t>() == 2);
    CHECK(reader.Loc() == 8);
    CHECK(reader.CanRead(3));
    CHECK_FALSE(reader.CanRead(4));

    SECTION("read the end") {
        std::string text(3, ' ');
        reader.Read(text.data(), text.size());
        CHECK(text == "abc");
        CHECK(reader.End());
        CHECK_THROWS_AS(reader.Read<uint8_t>(), std::runtime_error);
    }

    SECTION("goto") {
        reader.Goto(4);
        CHECK(reader.Loc() == 4);
        CHECK(reader.Read<uint32_t>() == 2);

        reader.Goto(0);
        CHECK(reader.Read<uint32_t>() == 1);

        reader.GotoEnd();
        CHECK(reader.End());
        CHECK_THROWS_AS(reader.Goto(12), std::runtime_error);
    }

    SECTION("location stack and endian") {
        reader.Goto(0);
        reader.SetEndian(std::endian::big);
        CHECK(reader.ReadNumber<uint32_t>() == 0x01000000);
        reader.PushLocation();
        reader.Goto(8);
        reader.PopLocation();
        CHECK(reader.Loc() == 4);
    }
}
