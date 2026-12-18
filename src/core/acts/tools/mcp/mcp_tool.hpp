#pragma once
#include <rapidjson/document.h>
#include <acts_api/mcp.h>

/*
 * Result of a tool call (opaque type of the SDK, see acts_api/mcp.h), the handlers using the result API fill it.
 */
struct ActsAPIMcp_Result {
    enum ContentType : uint8_t {
        TEXT,
        IMAGE,
    };
    struct Content {
        ContentType type{};
        // text content: the text, image content: the raw image data (encoded in base64 in the response)
        std::string data{};
        // image content: mime type
        std::string mimeType{};
    };
    std::vector<Content> contents{};
    // message added at the end of the contents when set
    std::string error{};
    bool isError{};
};

namespace tool::mcp {
    using McpResult = ::ActsAPIMcp_Result;

    // Handler of an MCP tool using the result API (SDK handler), the arguments are sent as a JSON string
    using McpToolResultHandler = ActsAPIMcp_ToolHandler;

    /*
     * Handler of an MCP tool
     * @param args "arguments" object of the call (can be null if none were sent)
     * @param isError [out] set to true to report a tool error
     * @return text content returned to the client
     */
    using McpToolHandler = std::string (*)(const rapidjson::Value& args, bool& isError);

    /*
     * MCP tool definition
     */
    struct McpTool {
        const char* name;
        // category of the tool, it is used by the /mcp/{category} endpoint (the /mcp endpoint has all the tools)
        const char* category;
        const char* description;
        // JSON schema of the arguments
        const char* inputSchema;
        // handler returning a text, nullptr if resultHandler is used
        McpToolHandler handler;
        // handler returning a result (several contents, images), used instead of handler when it isn't null
        McpToolResultHandler resultHandler{};
        // user data sent to resultHandler
        void* ud{};
    };

    /*
     * @return the Mcp tools list
     */
    std::vector<McpTool*>& GetMcpTools();

    /*
     * Run a tool and fill the result, the errors and the exceptions of the handler are reported in the result
     * @param tool tool to call
     * @param args "arguments" object of the call (can be null if none were sent)
     * @param result result to fill
     */
    void CallMcpTool(const McpTool& tool, const rapidjson::Value& args, McpResult& result);

    /*
     * Register a tool at runtime, the tool must live until UnregisterMcpTool is called
     * @param tool tool
     * @return false if a tool with the same name already exists
     */
    bool RegisterMcpTool(McpTool* tool);

    /*
     * Unregister a tool added with RegisterMcpTool
     * @param tool tool
     */
    void UnregisterMcpTool(McpTool* tool);

    /*
     * Find a Mcp tool
     * @param name tool name
     * @return tool or nullptr
     */
    McpTool* FindMcpTool(const char* name);

    /*
     * @return the sorted list of the categories used by the Mcp tools
     */
    std::vector<std::string> GetMcpCategories();

    /*
     * Check if a category is used by at least one Mcp tool
     * @param category category name (case insensitive)
     * @return true if the category exists
     */
    bool HasMcpCategory(const char* category);

    /*
     * Check if a tool is in a category
     * @param tool tool
     * @param category category name (case insensitive), nullptr for all the categories
     * @return true if the tool is in the category
     */
    bool IsMcpToolInCategory(const McpTool& tool, const char* category);

} // namespace tool::mcp

// Register a MCP tool (same order as ADD_TOOL: name, category), the category is a string ("common", "gsc", ...) used to
// filter the tools by endpoint
#define ADD_MCP_TOOL(name, category, desc, schema, handler)                                                            \
    utils::ArrayAdder<tool::mcp::McpTool, tool::mcp::McpTool> __mcpTool_##name {                                       \
        tool::mcp::GetMcpTools(), #name, category, desc, schema, handler                                               \
    }
