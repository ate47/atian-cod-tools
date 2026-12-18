#ifndef __ACTS_API_MCP_H__
#define __ACTS_API_MCP_H__
#include "api.h"
#include <stddef.h>
/*
 * MCP tools API of the ACTS common library.
 *
 * The tools of the common library are registered at load time with the ADD_MCP_TOOL macro. This API lets another
 * module (the UI library, a plugin, ...) add its own tools to the MCP server at runtime, and return richer results
 * than a text (images, several contents).
 *
 * The tools registered with this API are served by the embedded http server (see http_server.h) like the other
 * ones: they are available on the /mcp and /mcp/{category} endpoints and are listed by
 * ActsAPIHttpServer_ListMcpTools.
 *
 * Threading: a tool handler is called from the thread driving the server (the thread calling
 * ActsAPIHttpServer_Poll, or the thread of the http_server tool), this is the Qt main thread for the UI. It is the
 * owner of the registration which must make sure the handler can be called from there.
 */

/*
 * Result of a tool call, only valid during the call of the handler. A result can have several contents, they are
 * sent to the client in the order they were added.
 */
typedef struct ActsAPIMcp_Result ActsAPIMcp_Result;

/*
 * Tool handler.
 * @param arguments "arguments" object of the call as a JSON string, null if the client sent none. Only valid during
 *                  the call.
 * @param result result to fill, the contents added with ActsAPIMcp_Result_* are sent to the client.
 * @param ud user data of the tool definition
 * @return ACTS_STATUS_OK on success, anything else to report a tool error, in this case the contents of the result
 *         are kept and the message set by ActsAPIMcp_Result_SetError (if any) is added at the end.
 */
typedef ActsStatus (*ActsAPIMcp_ToolHandler)(const char* arguments, ActsAPIMcp_Result* result, void* ud);

/*
 * MCP tool definition
 * The strings are copied by ActsAPIMcp_RegisterTool, they don't need to live after the call.
 */
typedef struct {
    size_t structSize;
    // tool name, it should be unique, only [a-zA-Z0-9_] characters are accepted
    const char* name;
    // tool category, the tool is available on the /mcp and /mcp/{category} endpoints
    const char* category;
    // tool description, the text sent to the model to explain how to use the tool
    const char* description;
    // JSON schema of the tool arguments, null if the tool doesn't have any
    const char* inputSchema;
    // tool handler
    ActsAPIMcp_ToolHandler handler;
    // user data sent to the handler
    void* ud;
} ActsAPIMcp_ToolDef;

/*
 * Register a tool in the MCP server, use ActsAPICloseHandle to unregister it. The tool can be registered before or
 * after the server is started.
 * @param def tool definition
 * @return tool handle, or an invalid handle if the tool can't be registered (invalid definition, name already used),
 *         see ActsGetAPILastMessage
 */
ACTS_COMMON_API ActsHandle ActsAPIMcp_RegisterTool(const ActsAPIMcp_ToolDef* def);

/*
 * Add a text content to a result.
 * @param result result, only valid in the handler
 * @param text null terminated UTF-8 text
 * @return success or failure, ActsGetAPILastMessage is set to the result status
 */
ACTS_COMMON_API ActsStatus ActsAPIMcp_Result_AddText(ActsAPIMcp_Result* result, const char* text);

/*
 * Add an image content to a result, the data is copied and sent to the client encoded in base64.
 * @param result result, only valid in the handler
 * @param data image file data (png, jpeg, ...)
 * @param size size of the data
 * @param mimeType mime type of the data (like "image/png")
 * @return success or failure, ActsGetAPILastMessage is set to the result status
 */
ACTS_COMMON_API ActsStatus
ActsAPIMcp_Result_AddImage(ActsAPIMcp_Result* result, const void* data, size_t size, const char* mimeType);

/*
 * Mark a result as a tool error and set the message sent to the client, an error is a failure of the tool itself
 * (invalid arguments, unknown window, ...) the model can read and fix. The handler should also return an error
 * status.
 * @param result result, only valid in the handler
 * @param message null terminated UTF-8 message
 * @return success or failure, ActsGetAPILastMessage is set to the result status
 */
ACTS_COMMON_API ActsStatus ActsAPIMcp_Result_SetError(ActsAPIMcp_Result* result, const char* message);

#endif // __ACTS_API_MCP_H__
