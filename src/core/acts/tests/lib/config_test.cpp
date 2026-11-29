#include <includes.hpp>

#include <catch2/catch_test_macros.hpp>
#include <core/config.hpp>

namespace {
    using core::config::ConfigEnumData;
    using core::config::JDoc;

    enum class TestMode { Fast, Slow, Auto };

    const ConfigEnumData TEST_ENUM[]{
        { "one", 1 },
        { "two", 2 },
        { "three", 3 },
    };

    // parse a document and check it is valid
    void ParseDoc(JDoc& doc, const std::string& json) { REQUIRE(doc.ParseDocument(json)); }
} // namespace

TEST_CASE("config: read values", "[lib][config]") {
    JDoc doc{};
    ParseDoc(
        doc,
        "{ \"int\": -42, \"uint\": 18446744073709551615, \"double\": 1.5, \"bool\": true, \"str\": \"hello\","
        "  \"nested\": { \"value\": 7, \"deep\": { \"name\": \"deep value\" } } }"
    );

    CHECK(doc.GetInteger("int") == -42);
    CHECK(doc.GetUnsignedInteger("uint") == 18446744073709551615ull);
    CHECK(doc.GetDouble("double") == 1.5);
    CHECK(doc.GetBool("bool"));
    CHECK(doc.GetString("str") == "hello");
    CHECK(std::string{ doc.GetCString("str") } == "hello");

    // paths are separated with '.'
    CHECK(doc.GetInteger("nested.value") == 7);
    CHECK(doc.GetString("nested.deep.name") == "deep value");

    // integers can be read as doubles
    CHECK(doc.GetDouble("int") == -42.0);
}

TEST_CASE("config: default values are written when a value is missing", "[lib][config]") {
    JDoc doc{};
    ParseDoc(doc, "{ \"existing\": 1 }");

    // the default value is returned
    CHECK(doc.GetInteger("missing", 5) == 5);
    CHECK(doc.GetString("a.b.c", "def") == "def");
    CHECK(doc.GetBool("flag", true));
    CHECK(doc.GetDouble("ratio", 0.25) == 0.25);

    // ... and stored, so the next default value is ignored
    CHECK(doc.GetInteger("missing", 9) == 5);
    CHECK(doc.GetString("a.b.c", "other") == "def");
    CHECK(doc.GetBool("flag", false));
    CHECK(doc.GetDouble("ratio", 1.0) == 0.25);

    // the existing value isn't changed
    CHECK(doc.GetInteger("existing", 3) == 1);
}

TEST_CASE("config: wrong types use the default value", "[lib][config]") {
    JDoc doc{};
    ParseDoc(doc, "{ \"str\": \"text\", \"num\": 12, \"flag\": true }");

    CHECK(doc.GetInteger("str", 4) == 4);
    CHECK(doc.GetBool("num", false) == false);
    CHECK(doc.GetString("flag", "def") == "def");
}

TEST_CASE("config: null default strings aren't written", "[lib][config]") {
    JDoc doc{};
    ParseDoc(doc, "{}");

    CHECK(doc.GetCString("missing.path") == nullptr);
    CHECK(doc.ToString() == "{}");
}

TEST_CASE("config: invalid paths", "[lib][config]") {
    JDoc doc{};
    ParseDoc(doc, "{ \"a\": 1 }");

    // empty paths use the default value
    CHECK(doc.GetInteger("", 3) == 3);
    // 'a' isn't an object
    CHECK(doc.GetInteger("a.b", 8) == 8);
}

TEST_CASE("config: set values", "[lib][config]") {
    JDoc doc{};

    SECTION("empty document") {
        doc.SetInteger("a", 1);
        doc.SetUnsignedInteger("b.c", 18446744073709551615ull);
        doc.SetDouble("d", 2.5);
        doc.SetString("e.f.g", "text");
        doc.SetBool("h", true);

        CHECK(doc.GetInteger("a") == 1);
        CHECK(doc.GetUnsignedInteger("b.c") == 18446744073709551615ull);
        CHECK(doc.GetDouble("d") == 2.5);
        CHECK(doc.GetString("e.f.g") == "text");
        CHECK(doc.GetBool("h"));
    }

    SECTION("overwrite with another type") {
        ParseDoc(doc, "{ \"a\": 1 }");
        doc.SetString("a", "now a string");
        CHECK(doc.GetString("a") == "now a string");
        // not a number anymore
        CHECK(doc.GetInteger("a", 12) == 12);
    }

    SECTION("null values") {
        ParseDoc(doc, "{ \"a\": 1 }");
        doc.SetNull("a");
        CHECK(doc.GetInteger("a", 5) == 5);
    }
}

TEST_CASE("config: to string", "[lib][config]") {
    JDoc doc{};
    ParseDoc(doc, "{ \"a\": 1, \"b\": { \"c\": [1, 2] } }");

    CHECK(doc.ToString() == "{\"a\":1,\"b\":{\"c\":[1,2]}}");

    // the pretty version uses new lines and is the same document
    const std::string pretty{ doc.ToString(true) };
    CHECK(pretty.find('\n') != std::string::npos);

    JDoc other{};
    ParseDoc(other, pretty);
    CHECK(other.ToString() == doc.ToString());
}

TEST_CASE("config: parse errors", "[lib][config]") {
    JDoc doc{};
    CHECK_FALSE(doc.ParseDocument(std::string{ "{ not json" }));
    CHECK_FALSE(doc.ParseDocument(std::string{ "" }));
    CHECK(doc.ParseDocument(std::string{ "[]" }));
}

TEST_CASE("config: enums", "[lib][config]") {
    JDoc doc{};
    ParseDoc(doc, "{ \"mode\": \"TWO\", \"bad\": \"unknown\" }");

    // the names aren't case sensitive
    CHECK(doc.GetEnum("mode", TEST_ENUM, std::size(TEST_ENUM), 1) == 2);
    // default values for missing/invalid values
    CHECK(doc.GetEnum("missing", TEST_ENUM, std::size(TEST_ENUM), 3) == 3);
    CHECK(doc.GetEnum("bad", TEST_ENUM, std::size(TEST_ENUM), 1) == 1);

    doc.SetEnum("set", 3, TEST_ENUM, std::size(TEST_ENUM));
    CHECK(doc.GetString("set") == "three");
    CHECK(doc.GetEnum("set", TEST_ENUM, std::size(TEST_ENUM), 1) == 3);

    // unknown enum values aren't written
    doc.SetEnum("unset", 42, TEST_ENUM, std::size(TEST_ENUM));
    CHECK(doc.GetCString("unset") == nullptr);

    SECTION("parse an enum value") {
        CHECK(core::config::ParseEnumValue("One", TEST_ENUM, std::size(TEST_ENUM), 0) == 1);
        CHECK(core::config::ParseEnumValue("none", TEST_ENUM, std::size(TEST_ENUM), 7) == 7);
        CHECK(core::config::ParseEnumValue("", TEST_ENUM, std::size(TEST_ENUM), 7) == 7);
        CHECK(core::config::ParseEnumValue(nullptr, TEST_ENUM, std::size(TEST_ENUM), 7) == 7);
    }
}

TEST_CASE("config: typed getters", "[lib][config]") {
    JDoc doc{};
    ParseDoc(
        doc,
        "{ \"int\": -1, \"uint\": 7, \"flag\": true, \"ratio\": 0.5, \"name\": \"abc\", \"mode\": \"slow\" }"
    );

    CHECK(doc.Get<int>("int", 0) == -1);
    CHECK(doc.Get<int64_t>("int", 0) == -1);
    CHECK(doc.Get<uint32_t>("uint", 0) == 7);
    CHECK(doc.Get<bool>("flag", false));
    CHECK(doc.Get<float>("ratio", 0.f) == 0.5f);
    CHECK(doc.Get<double>("ratio", 0.) == 0.5);
    CHECK(doc.Get<std::string>("name", std::string{ "def" }) == "abc");
    CHECK(doc.Get<std::string>(std::string{ "name" }, std::string{ "def" }) == "abc");

    // defaults
    CHECK(doc.Get<int>("missing_int", 12) == 12);
    CHECK(doc.Get<std::string>("missing_str", std::string{ "def" }) == "def");

    // enums use the names of the values
    CHECK(doc.Get<TestMode>("mode", TestMode::Fast) == TestMode::Slow);
    CHECK(doc.Get<TestMode>("missing_mode", TestMode::Auto) == TestMode::Auto);
}

TEST_CASE("config: arrays", "[lib][config]") {
    JDoc doc{};
    ParseDoc(doc, "{ \"list\": [1, 2, 3], \"obj\": { \"a\": 1 }, \"none\": null }");

    SECTION("load") {
        int values[8]{};
        size_t count{ doc.Load("list", values) };
        REQUIRE(count == 3);
        CHECK(values[0] == 1);
        CHECK(values[1] == 2);
        CHECK(values[2] == 3);
        CHECK(values[3] == 0);
    }

    SECTION("count output") {
        int values[8]{};
        uint32_t size{};
        CHECK(doc.Load<int, uint32_t>("list", values, &size) == 3);
        CHECK(size == 3);
    }

    SECTION("missing array") {
        int values[8]{};
        CHECK(doc.Load("missing", values) == 0);
        CHECK(doc.Load("none", values) == 0);
    }

    SECTION("invalid arrays") {
        int values[2]{};
        // too many values
        CHECK_THROWS_AS(doc.Load("list", values), std::runtime_error);
        // not an array
        CHECK_THROWS_AS(doc.Load("obj", values), std::runtime_error);
    }
}

TEST_CASE("config: sub objects", "[lib][config]") {
    JDoc doc{};
    ParseDoc(doc, "{ \"a\": { \"b\": 42, \"c\": { \"d\": \"deep\" } } }");

    JDoc::ConfigGenericType sub{ doc.GetSubVal("a") };
    CHECK(sub.GetInteger("b") == 42);
    CHECK(sub.GetString("c.d") == "deep");

    // the sub object is a reference to the document
    sub.SetInteger("b", 43);
    CHECK(doc.GetInteger("a.b") == 43);

    JDoc::ConfigGenericType created{ doc.CreateSubVal("x.y") };
    created.SetInteger("z", 1);
    CHECK(doc.GetInteger("x.y.z") == 1);
}

TEST_CASE("config: scan strings", "[lib][config]") {
    JDoc doc{};
    ParseDoc(doc, "{ \"pos\": \"1 2 3\", \"bad\": \"1 x 3\" }");

    int a{};
    int b{};
    int c{};
    CHECK(doc.ScanString("pos", "%d %d %d", &a, &b, &c));
    CHECK(a == 1);
    CHECK(b == 2);
    CHECK(c == 3);

    // missing data isn't an error
    CHECK(doc.ScanString("missing", "%d %d %d", &a, &b, &c));
    // not enough values
    CHECK_FALSE(doc.ScanString("bad", "%d %d %d", &a, &b, &c));
}

// the ConfigGeneric version of the operator is inverted compared to the ConfigGenericRefs one
TEST_CASE("config: bool operator", "[lib][config][!mayfail]") {
    JDoc empty{};
    CHECK_FALSE(static_cast<bool>(empty));

    JDoc doc{};
    ParseDoc(doc, "{}");
    CHECK(static_cast<bool>(doc));
}
