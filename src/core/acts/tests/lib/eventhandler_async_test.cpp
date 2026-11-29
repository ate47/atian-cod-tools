#include <includes.hpp>

#include <catch2/catch_test_macros.hpp>
#include <core/eventhandler.hpp>
#include <core/async.hpp>

/*
 * The handlers are registered in a global container and can't be removed, each test uses its own event names and the
 * registrations aren't done inside sections (a test case is executed once per section).
 */

TEST_CASE("event handler: callbacks are called in the registration order", "[lib][eventhandler]") {
    constexpr uint64_t EVENT = 0x7e570001;
    static std::vector<int> calls{};

    core::eventhandler::RegisterEventCallback(EVENT, [](void* data) { calls.push_back(1); });
    core::eventhandler::RegisterEventCallback(EVENT, [](void* data) { calls.push_back(2); });
    // callback without a parameter
    core::eventhandler::RegisterEventCallback(EVENT, std::function<void()>{ [] { calls.push_back(3); } });

    calls.clear();
    core::eventhandler::RunEvent(EVENT);
    const std::vector<int> expected{ 1, 2, 3 };
    CHECK(calls == expected);

    // each run calls all the callbacks
    calls.clear();
    core::eventhandler::RunEvent(EVENT);
    CHECK(calls == expected);
}

TEST_CASE("event handler: unknown events do nothing", "[lib][eventhandler]") {
    CHECK_NOTHROW(core::eventhandler::RunEvent(0x7e570002));
    CHECK_NOTHROW(core::eventhandler::RunEvent(0x7e570002, nullptr));
}

TEST_CASE("event handler: events are isolated", "[lib][eventhandler]") {
    static int first{};
    static int second{};

    core::eventhandler::RegisterEventCallback(0x7e570003, [](void*) { first++; });
    core::eventhandler::RegisterEventCallback(0x7e570004, [](void*) { second++; });

    first = 0;
    second = 0;
    core::eventhandler::RunEvent(0x7e570003);
    CHECK(first == 1);
    CHECK(second == 0);

    core::eventhandler::RunEvent(0x7e570004);
    core::eventhandler::RunEvent(0x7e570004);
    CHECK(first == 1);
    CHECK(second == 2);
}

TEST_CASE("event handler: data pointer", "[lib][eventhandler]") {
    static void* received{};

    core::eventhandler::RegisterEventCallback(0x7e570005, [](void* data) { received = data; });

    int value{ 42 };
    core::eventhandler::RunEvent(0x7e570005, &value);
    CHECK(received == &value);

    core::eventhandler::RunEvent(0x7e570005);
    CHECK(received == nullptr);
}

TEST_CASE("event handler: typed events without data", "[lib][eventhandler]") {
    static int count{};

    // the event name can come from a string
    constexpr core::eventhandler::EventInfo<> EVENT{ "test_event_void" };
    CHECK(EVENT.GetName() == hash::Hash64("test_event_void"));

    EVENT.Callback([] { count++; });

    count = 0;
    EVENT.Call();
    EVENT.Call();
    CHECK(count == 2);
}

TEST_CASE("event handler: typed events with data", "[lib][eventhandler]") {
    struct EventData {
        int value;
    };
    static int byRef{};
    static int byPtr{};

    constexpr core::eventhandler::EventInfo<EventData> EVENT{ 0x7e570006 };
    CHECK(EVENT.GetName() == 0x7e570006);

    // the callbacks can take a reference or a pointer
    EVENT.Callback([](EventData& data) { byRef += data.value; });
    EVENT.Callback([](EventData* data) { byPtr += data->value; });

    EventData data{ 5 };
    byRef = 0;
    byPtr = 0;

    // call with a reference
    EVENT.Call(data);
    CHECK(byRef == 5);
    CHECK(byPtr == 5);

    // call with a pointer
    EVENT.Call(&data);
    CHECK(byRef == 10);
    CHECK(byPtr == 10);

    // the callbacks can edit the data
    EVENT.Callback([](EventData& d) { d.value *= 2; });
    EVENT.Call(data);
    CHECK(data.value == 10);
}

TEST_CASE("async: modes", "[lib][async]") {
    const uint64_t original{ core::async::GetAsyncTypes() };

    core::async::SetAsync(0);
    CHECK(core::async::GetAsyncTypes() == 0);
    CHECK_FALSE(core::async::IsSync(core::async::AT_ANY));
    CHECK_FALSE(core::async::IsSync(core::async::AT_LOGS));

    core::async::SetAsync(core::async::AT_LOGS | core::async::AT_HASHES);
    CHECK(core::async::GetAsyncTypes() == (core::async::AT_LOGS | core::async::AT_HASHES));
    CHECK(core::async::IsSync(core::async::AT_LOGS));
    CHECK(core::async::IsSync(core::async::AT_HASHES));
    CHECK_FALSE(core::async::IsSync(core::async::AT_ANY));

    core::async::SetAsync(core::async::AT_ALL);
    CHECK(core::async::IsSync(core::async::AT_ANY));
    CHECK(core::async::IsSync(core::async::AT_LOGS));
    CHECK(core::async::IsSync(core::async::AT_HASHES));

    core::async::SetAsync(original);
}

TEST_CASE("async: optional lock guard", "[lib][async]") {
    std::mutex mutex{};

    SECTION("with a mutex") {
        {
            core::async::opt_lock_guard<std::mutex> guard{ &mutex };
            // locked, a lock from the same thread would be undefined
            bool locked{ true };
            std::thread other{ [&mutex, &locked] {
                locked = mutex.try_lock();
                if (locked) {
                    mutex.unlock();
                }
            } };
            other.join();
            CHECK_FALSE(locked);
        }
        // unlocked at the end of the scope
        CHECK(mutex.try_lock());
        mutex.unlock();
    }

    SECTION("without a mutex") {
        std::mutex* none{};
        CHECK_NOTHROW(core::async::opt_lock_guard<std::mutex>{ none });
    }
}
