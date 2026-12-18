#include <includes.hpp>
#include <tools/mcp/mcp_tool.hpp>
#include <acts_api/http_server.h>
#include <acts_api_impl/api_impl.hpp>
#include <core/config.hpp>
#include <rapidjson/stringbuffer.h>
#include <rapidjson/writer.h>

namespace tool::mcp {
    std::vector<McpTool*>& GetMcpTools() {
        static std::vector<McpTool*> tools;
        return tools;
    }
    McpTool* FindMcpTool(const char* name) {
        for (McpTool* tool : GetMcpTools()) {
            if (!_strcmpi(tool->name, name)) {
                return tool;
            }
        }
        return nullptr;
    }
    std::vector<std::string> GetMcpCategories() {
        std::set<std::string> categories{};
        for (const McpTool* tool : GetMcpTools()) {
            categories.insert(tool->category);
        }
        return { categories.begin(), categories.end() };
    }
    bool RegisterMcpTool(McpTool* tool) {
        if (FindMcpTool(tool->name)) {
            return false;
        }
        GetMcpTools().push_back(tool);
        return true;
    }
    void UnregisterMcpTool(McpTool* tool) { std::erase(GetMcpTools(), tool); }
    void CallMcpTool(const McpTool& tool, const rapidjson::Value& args, McpResult& result) {
        try {
            if (tool.resultHandler) {
                std::string argsJson{};
                if (!args.IsNull()) {
                    rapidjson::StringBuffer buffer{};
                    rapidjson::Writer<rapidjson::StringBuffer> writer{ buffer };
                    args.Accept(writer);
                    argsJson = std::string{ buffer.GetString(), buffer.GetSize() };
                }
                ActsStatus status{ tool.resultHandler(args.IsNull() ? nullptr : argsJson.c_str(), &result, tool.ud) };
                if (status != ACTS_STATUS_OK) {
                    result.isError = true;
                }
            } else {
                std::string text{ tool.handler(args, result.isError) };
                result.contents.emplace_back(McpResult::TEXT, std::move(text));
            }
        } catch (std::exception& e) {
            result.isError = true;
            result.error = e.what();
        }
        if (result.isError && result.contents.empty() && result.error.empty()) {
            result.error = "Tool error";
        }
    }
    bool HasMcpCategory(const char* category) {
        for (const McpTool* tool : GetMcpTools()) {
            if (!_strcmpi(tool->category, category)) {
                return true;
            }
        }
        return false;
    }
    bool IsMcpToolInCategory(const McpTool& tool, const char* category) {
        return !category || !_strcmpi(tool.category, category);
    }
    namespace {
#ifndef CI_BUILD

        // Blank tools, placeholders to be replaced by real tools

        std::string BlankTool(const rapidjson::Value& args, bool& isError) { return "blank"; }

        std::string BlankToolArgs(const rapidjson::Value& args, bool& isError) {
            if (!args.IsObject() || !args.HasMember("value") || !args["value"].IsString()) {
                isError = true;
                return "Missing 'value' argument";
            }
            return std::format("blank: {}", args["value"].GetString());
        }

        ADD_MCP_TOOL(blank_tool, "common", "Blank tool, does nothing", nullptr, BlankTool);
        ADD_MCP_TOOL(
            blank_tool_args, "common", "Blank tool with an argument",
            R"({"type":"object","properties":{"value":{"type":"string","description":"Blank value"}},"required":["value"]})",
            BlankToolArgs
        );
#endif

        int mcp_tools(int argc, const char* argv[]) {
            std::vector<mcp::McpTool*>& tools{ mcp::GetMcpTools() };
            LOG_INFO("MCP tools ({}):", tools.size());
            for (mcp::McpTool* tool : tools) {
                LOG_INFO("[{}] {} - {}", tool->category, tool->name, tool->description);
            }

            return tool::OK;
        }
        ADD_TOOL(mcp_tools, "dev", "", "print mcp tools", mcp_tools);
    } // namespace

} // namespace tool::mcp

ActsStatus ActsAPIHttpServer_ListMcpTools(ActsAPIHttpServer_ListMcpTools_Callback callback, void* ud) {
    ACTS_API_ASSERT_NOT_NULL(callback);
    for (const tool::mcp::McpTool* tool : tool::mcp::GetMcpTools()) {
        ActsAPIHttpServer_McpTool info{ tool->name, tool->category, tool->description, tool->inputSchema };
        if (!callback(&info, ud)) {
            break;
        }
    }
    return ACTS_STATUS_OK;
}

namespace {
    // tool registered with the SDK, the handle owns it and unregisters it when it is closed
    class SdkMcpTool {
      public:
        std::string name;
        std::string category;
        std::string description;
        std::string inputSchema;
        bool hasSchema;
        tool::mcp::McpTool tool;

        SdkMcpTool(const ActsAPIMcp_ToolDef& def)
            : name(def.name), category(def.category), description(def.description ? def.description : ""),
              inputSchema(def.inputSchema ? def.inputSchema : ""), hasSchema(def.inputSchema != nullptr),
              tool{ name.c_str(),
                    category.c_str(),
                    description.c_str(),
                    hasSchema ? inputSchema.c_str() : nullptr,
                    nullptr,
                    def.handler,
                    def.ud } {}
        ~SdkMcpTool() { tool::mcp::UnregisterMcpTool(&tool); }
    };

    bool IsValidToolName(const char* name) {
        if (!name || !*name) {
            return false;
        }
        for (const char* c{ name }; *c; c++) {
            if (!isalnum((unsigned char)*c) && *c != '_') {
                return false;
            }
        }
        return true;
    }
} // namespace

ActsHandle ActsAPIMcp_RegisterTool(const ActsAPIMcp_ToolDef* def) {
    if (!def || def->structSize == 0) {
        ActsAPISetLastMessage("Invalid structSize for the tool definition");
        return INVALID_ACTS_HANDLE_VALUE;
    }
    const char* name{ SIZED_STRUCT_MEMBER(def, name, (const char*)nullptr) };
    const char* category{ SIZED_STRUCT_MEMBER(def, category, (const char*)nullptr) };
    ActsAPIMcp_ToolHandler handler{ SIZED_STRUCT_MEMBER(def, handler, (ActsAPIMcp_ToolHandler) nullptr) };

    if (!IsValidToolName(name)) {
        ActsAPISetLastMessage("Invalid tool name, only [a-zA-Z0-9_] characters are accepted");
        return INVALID_ACTS_HANDLE_VALUE;
    }
    if (!category || !*category) {
        ActsAPISetLastMessage("Missing tool category");
        return INVALID_ACTS_HANDLE_VALUE;
    }
    if (!handler) {
        ActsAPISetLastMessage("Missing tool handler");
        return INVALID_ACTS_HANDLE_VALUE;
    }

    ActsAPIMcp_ToolDef copy{};
    copy.structSize = sizeof(copy);
    copy.name = name;
    copy.category = category;
    copy.description = SIZED_STRUCT_MEMBER(def, description, (const char*)nullptr);
    copy.inputSchema = SIZED_STRUCT_MEMBER(def, inputSchema, (const char*)nullptr);
    copy.handler = handler;
    copy.ud = SIZED_STRUCT_MEMBER(def, ud, (void*)nullptr);

    SdkMcpTool* tool{ ActsAPIImpl_New<SdkMcpTool>(copy) };
    if (!tool::mcp::RegisterMcpTool(&tool->tool)) {
        ActsAPICloseHandle((ActsHandle)tool);
        ActsAPISetLastMessage("A tool named %s already exists", name);
        return INVALID_ACTS_HANDLE_VALUE;
    }
    return (ActsHandle)tool;
}

ActsStatus ActsAPIMcp_Result_AddText(ActsAPIMcp_Result* result, const char* text) {
    ACTS_API_ASSERT_NOT_NULL(result);
    ACTS_API_ASSERT_NOT_NULL(text);
    result->contents.emplace_back(ActsAPIMcp_Result::TEXT, text);
    return ACTS_STATUS_OK;
}

ActsStatus ActsAPIMcp_Result_AddImage(ActsAPIMcp_Result* result, const void* data, size_t size, const char* mimeType) {
    ACTS_API_ASSERT_NOT_NULL(result);
    ACTS_API_ASSERT_NOT_NULL(data);
    ACTS_API_ASSERT_NOT_NULL(mimeType);
    result->contents
        .emplace_back(ActsAPIMcp_Result::IMAGE, std::string{ (const char*)data, size }, std::string{ mimeType });
    return ACTS_STATUS_OK;
}

ActsStatus ActsAPIMcp_Result_SetError(ActsAPIMcp_Result* result, const char* message) {
    ACTS_API_ASSERT_NOT_NULL(result);
    ACTS_API_ASSERT_NOT_NULL(message);
    result->isError = true;
    result->error = message;
    return ACTS_STATUS_OK;
}
