#include <includes.hpp>

#include <catch2/catch_test_macros.hpp>
#include <core/raw_file.hpp>
#include <core/raw_file_json.hpp>
#include <core/hashes/raw_file_extractor.hpp>

namespace {
    std::vector<byte> BuildHelloRawFile() {
        core::raw_file::RawFileWriter writer{};

        writer << "test: " << "#\"" << core::raw_file::RFHash{ hash::Hash64("test") } << "\"";

        return writer.Build();
    }

    // read a raw file as a string, the hashes are resolved with the hash store
    std::string ReadAllRawFile(std::vector<byte>& data) {
        core::bytebuffer::ByteBuffer bb{ data };
        core::raw_file::RawFileReader reader{ bb, nullptr, [](uint64_t c, bool escaped) -> const char* {
                                                 return hashutils::ExtractTmp("hash", c);
                                             } };

        return reader.ReadAll();
    }

    // write a json using all the types and return the text version
    std::string WriteTestJson(core::raw_file::json::RawFileJsonWriter& writer) {
        hashutils::AddPrecomputed(hash::Hash64("test"), "test", true);

        writer.BeginObject();
        writer.WriteFieldNameString("test");
        writer.WriteValueNumber(42);
        writer.WriteFieldNameString("test2");
        writer.WriteValueNumber(42.69);
        writer.WriteFieldNameString("test_null");
        writer.WriteValueNull();
        writer.WriteFieldNameString("string");
        writer.WriteValueString("hello world");
        writer.WriteFieldNameString("empty_array");
        writer.BeginArray();
        writer.EndArray();
        writer.WriteFieldNameString("array2");
        writer.BeginArray();
        writer.BeginObject();
        writer.WriterFieldNameHash(hash::Hash64("test"));
        writer.WriteValueString("56");
        writer.EndObject();
        writer.WriteValueNumber(52);
        writer.WriteValueString("qzdzdq");
        writer.WriteValueString("hdrhrd");
        writer.WriteValueNull();
        writer.BeginArray();
        writer.BeginObject();
        writer.EndObject();
        writer.EndArray();
        writer.BeginArray();
        writer.EndArray();
        writer.EndArray();
        writer.BeginObject();
        writer.EndObject();
        writer.EndObject();

        std::vector<byte> data{ writer.Build() };
        return ReadAllRawFile(data);
    }
} // namespace

TEST_CASE("raw file: write and read fields", "[lib][rawfile]") {
    std::vector<byte> buff{ BuildHelloRawFile() };

    REQUIRE(buff.size() >= 8);
    CHECK(*(uint64_t*)buff.data() == core::raw_file::MAGIC);

    core::bytebuffer::ByteBuffer bb{ buff };
    core::raw_file::RawFileReader reader{ bb };

    REQUIRE(reader.GotoNextField());
    CHECK(reader.GetType() == core::raw_file::RFDT_STRING);
    CHECK(std::string{ "test: #\"" } == reader.GetString());

    REQUIRE(reader.GotoNextField());
    CHECK(reader.GetType() == core::raw_file::RFDT_HASH);
    CHECK(hash::Hash64("test") == reader.GetHash());

    REQUIRE(reader.GotoNextField());
    CHECK(reader.GetType() == core::raw_file::RFDT_STRING);
    CHECK(std::string{ "\"" } == reader.GetString());

    CHECK_FALSE(reader.GotoNextField());
}

TEST_CASE("raw file: read all with hash resolution", "[lib][rawfile]") {
    std::vector<byte> buff{ BuildHelloRawFile() };

    hashutils::AddPrecomputed(hash::Hash64("test"), "test", true);

    CHECK(ReadAllRawFile(buff) == "test: #\"test\"");
}

TEST_CASE("raw file: json writer", "[lib][rawfile][json]") {
    SECTION("default format") {
        core::raw_file::json::RawFileJsonWriter writer{};
        std::string res{ WriteTestJson(writer) };

        INFO(res);
        CHECK(res.find("hello world") != std::string::npos);
        CHECK(res.find("qzdzdq") != std::string::npos);
    }

    SECTION("reduced format") {
        core::raw_file::json::RawFileJsonWriter writer{};
        writer.SetFormat(core::raw_file::json::JFF_REDUCED);
        std::string res{ WriteTestJson(writer) };

        INFO(res);
        CHECK(res.find("hello world") != std::string::npos);
        CHECK(res.find("qzdzdq") != std::string::npos);
    }

    SECTION("inline format") {
        core::raw_file::json::RawFileJsonWriter writer{ core::raw_file::json::JFF_INLINE };
        std::string res{ WriteTestJson(writer) };

        INFO(res);
        CHECK(res.find("hello world") != std::string::npos);
        CHECK(res.find("qzdzdq") != std::string::npos);
    }
}
