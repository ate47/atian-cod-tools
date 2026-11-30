#include <includes.hpp>

#include <catch2/catch_test_macros.hpp>
#include <utils/enumlist.hpp>

namespace {
    enum Fruit : int {
        FRUIT_APPLE,
        FRUIT_PEAR,
        FRUIT_BANANA,
        FRUIT_CHERRY,
        FRUIT_INVALID,
    };

    Fruit LookupFruit(const char* name) {
        if (!std::strcmp(name, "apple")) {
            return FRUIT_APPLE;
        }
        if (!std::strcmp(name, "pear")) {
            return FRUIT_PEAR;
        }
        if (!std::strcmp(name, "banana")) {
            return FRUIT_BANANA;
        }
        if (!std::strcmp(name, "cherry")) {
            return FRUIT_CHERRY;
        }
        return FRUIT_INVALID;
    }

    using FruitList = utils::EnumList<Fruit, FRUIT_INVALID>;
    // a list with more values than the enum
    using BigFruitList = utils::EnumList<Fruit, FRUIT_INVALID, 40>;
} // namespace

TEST_CASE("enum list: set and clear", "[lib][enumlist]") {
    FruitList list{ LookupFruit };

    list.Clear();
    CHECK(list.Empty());
    CHECK_FALSE(list[FRUIT_APPLE]);
    CHECK_FALSE(list[FRUIT_CHERRY]);

    list.Set(FRUIT_PEAR, true);
    CHECK_FALSE(list.Empty());
    CHECK(list[FRUIT_PEAR]);
    CHECK_FALSE(list[FRUIT_APPLE]);
    CHECK_FALSE(list[FRUIT_BANANA]);

    list.Set(FRUIT_CHERRY, true);
    CHECK(list[FRUIT_CHERRY]);

    list.Set(FRUIT_PEAR, false);
    CHECK_FALSE(list[FRUIT_PEAR]);
    CHECK(list[FRUIT_CHERRY]);

    list.Clear();
    CHECK(list.Empty());
    CHECK_FALSE(list[FRUIT_CHERRY]);
}

TEST_CASE("enum list: add by name", "[lib][enumlist]") {
    FruitList list{ LookupFruit };
    list.Clear();

    list.Add("banana");
    CHECK(list[FRUIT_BANANA]);
    CHECK_FALSE(list[FRUIT_APPLE]);
    CHECK_FALSE(list.Empty());

    CHECK_THROWS_AS(list.Add("potato"), std::runtime_error);

    SECTION("without a lookup") {
        FruitList noLookup{ nullptr };
        CHECK_THROWS_AS(noLookup.Add("apple"), std::runtime_error);
    }
}

TEST_CASE("enum list: load a config", "[lib][enumlist]") {
    FruitList list{ LookupFruit };
    list.Clear();

    SECTION("simple list") {
        list.LoadConfig("apple,banana");
        CHECK(list[FRUIT_APPLE]);
        CHECK(list[FRUIT_BANANA]);
        CHECK_FALSE(list[FRUIT_PEAR]);
        CHECK_FALSE(list[FRUIT_CHERRY]);
    }

    SECTION("empty elements") {
        list.LoadConfig(",,pear,,cherry,");
        CHECK(list[FRUIT_PEAR]);
        CHECK(list[FRUIT_CHERRY]);
        CHECK_FALSE(list[FRUIT_APPLE]);
    }

    SECTION("one element") {
        list.LoadConfig("apple");
        CHECK(list[FRUIT_APPLE]);
        CHECK_FALSE(list[FRUIT_PEAR]);
    }

    SECTION("empty configs") {
        list.LoadConfig(nullptr);
        list.LoadConfig("");
        CHECK(list.Empty());
        CHECK_FALSE(list[FRUIT_APPLE]);
    }

    SECTION("invalid name") {
        CHECK_THROWS_AS(list.LoadConfig("apple,potato"), std::runtime_error);
        // the previous values were loaded
        CHECK(list[FRUIT_APPLE]);
    }
}

TEST_CASE("enum list: more than 8 values", "[lib][enumlist]") {
    BigFruitList list{ LookupFruit };
    list.Clear();

    // the values over 8 use the next bytes of the buffer
    list.Set((Fruit)9, true);
    list.Set((Fruit)39, true);

    CHECK(list[(Fruit)9]);
    CHECK(list[(Fruit)39]);
    CHECK_FALSE(list[(Fruit)8]);
    CHECK_FALSE(list[(Fruit)10]);
    CHECK_FALSE(list[(Fruit)38]);
}
