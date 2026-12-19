---
title: Extending ACTS
layout: default
parent: Library
grand_parent: Developer
nav_order: 3
---

# Extending ACTS
{: .no_toc }

A module (a DLL or a plugin) using the library can add its own tools to ACTS at runtime.

1. TOC
{:toc}

## Example plugin

[atian-cod-tools-plugin-example](https://github.com/ate47/atian-cod-tools-plugin-example) is an example
plugin using the library, it can be used as a starting point for a new plugin.

A plugin is a DLL, to use it, add it in the `bin/plugins/` directory of ACTS.

## Register a CLI tool

`tool.h` registers a tool in the CLI, it works like the `ADD_TOOL` macro used inside ACTS (see
`acts --help` to list the tools).

```c
#include <stdio.h>
#include <acts_api/tool.h>

static int my_tool(int argc, const char* argv[]) {
    // argv[0] is the executable, argv[1] the tool name, the parameters start at argv[2]
    if (argc < 3) {
        return ActsAPITool_BAD_USAGE; // prints "acts my_tool [name]"
    }
    printf("hello %s\n", argv[2]);
    return ActsAPITool_OK;
}

void register_tools(void) {
    // name, category, parameters, description, handler
    ActsAPITool_RegisterActsTool("my_tool", "dev", " [name]", "my custom tool", my_tool);
}
```

A category can be added (and hidden from the help) with `ActsAPITool_RegisterActsCategory`.

## Register an MCP tool

`mcp.h` adds a tool to the [MCP server]({% link mcp/index.md %}). The tool is available on the `/mcp` and
`/mcp/{category}` endpoints, and can return several contents (texts, images).

```c
#include <acts_api/mcp.h>

static ActsStatus my_handler(const char* arguments, ActsAPIMcp_Result* result, void* ud) {
    // arguments is the "arguments" object of the call as a JSON string (null if none)
    return ActsAPIMcp_Result_AddText(result, "hello");
}

void register_mcp(void) {
    ActsAPIMcp_ToolDef def = {0};
    def.structSize = sizeof(def);
    def.name = "my_tool";                       // only [a-zA-Z0-9_]
    def.category = "my_category";
    def.description = "Say hello";              // sent to the model
    def.inputSchema = NULL;                     // JSON schema of the arguments, if any
    def.handler = my_handler;

    ActsHandle tool = ActsAPIMcp_RegisterTool(&def);
    if (!IS_ACTS_HANDLE_VALID(tool)) {
        // ActsGetAPILastMessage() contains the reason (invalid definition, name already used)
    }
    // ActsAPICloseHandle(tool) unregisters the tool
}
```

Use `ActsAPIMcp_Result_AddImage` to return an image and `ActsAPIMcp_Result_SetError` to report an error
the model can read. The handler is called from the thread driving the server, make sure it can run
there (the Qt main thread for the UI).

Remember to document the tool in [mcp/]({% link mcp/index.md %}), see the
[UI tools]({% link mcp/ui.md %}) for an example of tools registered with this API.
