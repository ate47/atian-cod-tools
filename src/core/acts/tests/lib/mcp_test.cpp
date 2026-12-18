#include <includes.hpp>

#include <catch2/catch_test_macros.hpp>
#include <acts_api/http_server.h>
#include <acts_api/mcp.h>
#include <deps/base64.hpp>
#include <rapidjson/document.h>
#include <tools/mcp/mcp.hpp>
#include <tools/mcp/mcp_tool.hpp>

namespace {
    // legacy tool, returns a text
    std::string LegacyTool(const rapidjson::Value& args, bool& isError) {
        if (!args.IsObject() || !args.HasMember("fail")) {
            return "legacy ok";
        }
        isError = true;
        return "legacy fail";
    }
    ADD_MCP_TOOL(test_mcp_legacy, "test-mcp", "Test tool", nullptr, LegacyTool);

    struct HandlerData {
        std::string lastArgs{};
        bool hasArgs{};
        int calls{};
    };

    const char IMAGE_DATA[]{ "\x89PNG\x01\x02\x03" };

    ActsStatus ResultTool(const char* arguments, ActsAPIMcp_Result* result, void* ud) {
        HandlerData* data{ (HandlerData*)ud };
        data->calls++;
        data->hasArgs = arguments != nullptr;
        data->lastArgs = arguments ? arguments : "";

        if (arguments && std::string{ arguments }.find("fail") != std::string::npos) {
            ActsAPIMcp_Result_AddText(result, "partial");
            ActsAPIMcp_Result_SetError(result, "something failed");
            return ACTS_STATUS_ERROR;
        }
        if (arguments && std::string{ arguments }.find("throw") != std::string::npos) {
            throw std::runtime_error("boom");
        }
        ActsAPIMcp_Result_AddImage(result, IMAGE_DATA, sizeof(IMAGE_DATA) - 1, "image/png");
        ActsAPIMcp_Result_AddText(result, "done");
        return ACTS_STATUS_OK;
    }

    ActsHandle Register(const char* name, const char* category, HandlerData* data) {
        ActsAPIMcp_ToolDef def{};
        def.structSize = sizeof(def);
        def.name = name;
        def.category = category;
        def.description = "Result tool";
        def.inputSchema = R"({"type":"object","properties":{"value":{"type":"string"}}})";
        def.handler = ResultTool;
        def.ud = data;
        return ActsAPIMcp_RegisterTool(&def);
    }

    // call a tool through the JSON-RPC layer
    rapidjson::Document Call(const char* tool, const std::string& arguments, const char* category = nullptr) {
        std::string body{ std::format(
            R"({{"jsonrpc":"2.0","id":1,"method":"tools/call","params":{{"name":"{}","arguments":{}}}}})",
            tool,
            arguments
        ) };
        int status{};
        std::string response{ tool::mcp::HandleRpc(body, status, category) };
        CHECK(status == 200);
        rapidjson::Document doc{};
        doc.Parse(response.c_str());
        REQUIRE_FALSE(doc.HasParseError());
        return doc;
    }
} // namespace

TEST_CASE("mcp: legacy tool returns one text", "[lib][mcp]") {
    rapidjson::Document doc{ Call("test_mcp_legacy", "{}") };
    const rapidjson::Value& result{ doc["result"] };
    REQUIRE(result["content"].Size() == 1);
    CHECK(std::string{ result["content"][0]["type"].GetString() } == "text");
    CHECK(std::string{ result["content"][0]["text"].GetString() } == "legacy ok");
    CHECK_FALSE(result["isError"].GetBool());

    rapidjson::Document err{ Call("test_mcp_legacy", R"({"fail":true})") };
    CHECK(err["result"]["isError"].GetBool());
}

TEST_CASE("mcp: sdk tool returns an image and a text", "[lib][mcp]") {
    HandlerData data{};
    ActsHandle handle{ Register("test_mcp_sdk", "test-mcp", &data) };
    REQUIRE(IS_ACTS_HANDLE_VALID(handle));

    SECTION("result contents") {
        rapidjson::Document doc{ Call("test_mcp_sdk", R"({"value":"x"})") };
        const rapidjson::Value& content{ doc["result"]["content"] };
        REQUIRE(content.Size() == 2);
        CHECK(std::string{ content[0]["type"].GetString() } == "image");
        CHECK(std::string{ content[0]["mimeType"].GetString() } == "image/png");
        CHECK(
            base64_decode(std::string{ content[0]["data"].GetString() }) ==
            std::string(IMAGE_DATA, sizeof(IMAGE_DATA) - 1)
        );
        CHECK(std::string{ content[1]["text"].GetString() } == "done");
        CHECK_FALSE(doc["result"]["isError"].GetBool());
        CHECK(data.calls == 1);
        // the arguments are sent as json
        CHECK(data.lastArgs.find("\"value\"") != std::string::npos);
    }

    SECTION("an error keeps the contents and adds the message") {
        rapidjson::Document doc{ Call("test_mcp_sdk", R"({"fail":1})") };
        const rapidjson::Value& content{ doc["result"]["content"] };
        REQUIRE(content.Size() == 2);
        CHECK(std::string{ content[0]["text"].GetString() } == "partial");
        CHECK(std::string{ content[1]["text"].GetString() } == "something failed");
        CHECK(doc["result"]["isError"].GetBool());
    }

    SECTION("an exception is a tool error") {
        rapidjson::Document doc{ Call("test_mcp_sdk", R"({"throw":1})") };
        CHECK(doc["result"]["isError"].GetBool());
        CHECK(std::string{ doc["result"]["content"][0]["text"].GetString() } == "boom");
    }

    SECTION("categories") {
        CHECK_FALSE(Call("test_mcp_sdk", "{}", "test-mcp").HasMember("error"));
        CHECK(Call("test_mcp_sdk", "{}", "gsc").HasMember("error"));
    }

    ActsAPICloseHandle(handle);
}

TEST_CASE("mcp: sdk tool registration", "[lib][mcp]") {
    HandlerData data{};

    SECTION("a duplicate name is refused") {
        ActsHandle first{ Register("test_mcp_dup", "test-mcp", &data) };
        REQUIRE(IS_ACTS_HANDLE_VALID(first));
        CHECK_FALSE(IS_ACTS_HANDLE_VALID(Register("test_mcp_dup", "test-mcp", &data)));
        // a static tool can't be replaced either
        CHECK_FALSE(IS_ACTS_HANDLE_VALID(Register("test_mcp_legacy", "test-mcp", &data)));
        ActsAPICloseHandle(first);
    }

    SECTION("invalid definitions") {
        CHECK_FALSE(IS_ACTS_HANDLE_VALID(ActsAPIMcp_RegisterTool(nullptr)));
        CHECK_FALSE(IS_ACTS_HANDLE_VALID(Register("bad name", "test-mcp", &data)));
        CHECK_FALSE(IS_ACTS_HANDLE_VALID(Register("", "test-mcp", &data)));
        CHECK_FALSE(IS_ACTS_HANDLE_VALID(Register("test_mcp_nocat", "", &data)));

        ActsAPIMcp_ToolDef def{};
        def.structSize = sizeof(def);
        def.name = "test_mcp_nohandler";
        def.category = "test-mcp";
        CHECK_FALSE(IS_ACTS_HANDLE_VALID(ActsAPIMcp_RegisterTool(&def)));
    }

    SECTION("closing the handle unregisters the tool") {
        ActsHandle handle{ Register("test_mcp_close", "test-mcp", &data) };
        REQUIRE(IS_ACTS_HANDLE_VALID(handle));
        CHECK(tool::mcp::FindMcpTool("test_mcp_close"));
        ActsAPICloseHandle(handle);
        CHECK_FALSE(tool::mcp::FindMcpTool("test_mcp_close"));
        // the name can be used again
        ActsHandle again{ Register("test_mcp_close", "test-mcp", &data) };
        CHECK(IS_ACTS_HANDLE_VALID(again));
        ActsAPICloseHandle(again);
    }
}

TEST_CASE("mcp: sdk tool is listed", "[lib][mcp]") {
    HandlerData data{};
    ActsHandle handle{ Register("test_mcp_list", "test-mcp", &data) };
    REQUIRE(IS_ACTS_HANDLE_VALID(handle));

    int found{};
    ActsAPIHttpServer_ListMcpTools(
        [](const ActsAPIHttpServer_McpTool* tool, void* ud) -> bool {
            if (std::string{ tool->name } == "test_mcp_list") {
                (*(int*)ud)++;
            }
            return true;
        },
        &found
    );
    CHECK(found == 1);
    ActsAPICloseHandle(handle);
}
