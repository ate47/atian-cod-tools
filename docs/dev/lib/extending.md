---
title: dev.lib.extending.title
layout: default
parent: dev.lib.index.title
grand_parent: dev.index.title
nav_order: 3
---

# {% t dev.lib.extending.title %} {#extending-acts}
{: .no_toc }

{% t dev.lib.extending.extending-acts.1 %}

1. TOC
{:toc}

## {% t dev.lib.extending.example-plugin %} {#example-plugin}

{% t dev.lib.extending.example-plugin.1 %}

{% t dev.lib.extending.example-plugin.2 %}

## {% t dev.lib.extending.register-a-cli-tool %} {#register-a-cli-tool}

{% t dev.lib.extending.register-a-cli-tool.1 %}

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

{% t dev.lib.extending.register-a-cli-tool.2 %}

## {% t dev.lib.extending.register-an-mcp-tool %} {#register-an-mcp-tool}

{% t dev.lib.extending.register-an-mcp-tool.1 %}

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

{% t dev.lib.extending.register-an-mcp-tool.2 %}

{% t dev.lib.extending.register-an-mcp-tool.3 %}
