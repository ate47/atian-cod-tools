#include <includes.hpp>
#include <tools/tools.hpp>

#include <catch2/catch_session.hpp>

namespace {
    /*
     * Run the unit tests (Catch2) compiled inside the library (BUILD_TESTS), the parameters after the tool name are
     * the Catch2 parameters, for example:
     *   acts test --list-tests
     *   acts test "[ast]"
     */
    int tests(int argc, const char* argv[]) {
        // argv[0] is the executable name, argv[1] is the tool name, the rest are for Catch2
        std::vector<const char*> args{};
        args.push_back(argv[0]);
        for (int i = 2; i < argc; i++) {
            args.push_back(argv[i]);
        }

        Catch::Session session{};
        int result{ session.run((int)args.size(), args.data()) };

        return result == 0 ? tool::OK : tool::BASIC_ERROR;
    }

    ADD_TOOL(test, "dev", " [catch2 params]", "Run the unit tests", tests);
} // namespace
