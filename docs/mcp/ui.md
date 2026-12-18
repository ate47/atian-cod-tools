---
title: UI tools
layout: default
parent: MCP Server
nav_order: 3
---

# UI tools
{: .no_toc }

Tools of the `ui` category, available on `http://127.0.0.1:22808/mcp/ui` and
`http://127.0.0.1:22808/mcp`. See [MCP Server]({% link mcp/index.md %}) to start the server.

{: .warning }
The UI tools are only available when the server is started **from the UI**, not with
`acts http_server`. Enable it in the [MCP Servers]({% link ui/mcp-servers.md %}) tool of the UI, it
is then started automatically with the UI.

These tools control the windows of the Qt UI (`acts-ui3`). They let a client open a tool, find its window and take a screenshot of it, for example to
illustrate this documentation.

1. TOC
{:toc}

## Tools and windows

### ui_list_tools

List the tools (widgets) the UI can open. No argument.

Returns an array of `{ id, name, menu, supportsFile, allowMultiple }`, for example
`{ "id": "Hash", "name": "Hash", "menu": "Utilities", "supportsFile": false, "allowMultiple": false }`.
The `id` is the one to use with `ui_open_tool`.

### ui_list_windows

List the open windows of the UI. No argument.

Returns an array of `{ id, title, class, width, height, active }`. The `id` is the one to use in the
`window` argument of the other tools, a title can also be used.

### ui_open_tool

Open a tool of the UI, and return its window.

| Argument | Type | Description |
|----------|------|-------------|
| `tool` (required) | string | Tool id, see `ui_list_tools` |
| `file` | string | Optional file to open with the tool |

### ui_resize_window

Resize a window of the UI, or the full application window if no window is given. Useful to get
screenshots with a consistent size.

| Argument | Type | Description |
|----------|------|-------------|
| `window` | integer or string | Window id or title, see `ui_list_windows`. If not set, the full application window |
| `width` (required) | integer | New width |
| `height` (required) | integer | New height |

### ui_close_window

Close a window of the UI.

| Argument | Type | Description |
|----------|------|-------------|
| `window` (required) | integer or string | Window id or title, see `ui_list_windows` |

## Screenshots

### ui_screenshot

Take a screenshot (png image) of a window of the UI, or of the full application window if no window is
given.

| Argument | Type | Description |
|----------|------|-------------|
| `window` | integer or string | Window id or title, see `ui_list_windows`. If not set, the full application window |
| `contentOnly` | boolean | Only the content of the window, without the title bar |
| `output` | string | Optional `.png` file to write, the directory must exist |

Returns the image, followed by a text with the title and the size of the window, and the path of the
file if `output` is used.

{: .warning }
`output` writes a file with your user rights. Only `.png` files in an existing directory are accepted.

## Example

The tools can be chained by the client to illustrate a page:

1. `ui_list_tools` to find the id of the tool, for example `Hash`.
2. `ui_open_tool` with `{ "tool": "Hash" }`.
3. `ui_resize_window` with `{ "window": "Hash", "width": 900, "height": 600 }`.
4. `ui_screenshot` with `{ "window": "Hash", "output": "docs/img/ui-hash.png" }`.

## Sources

The tools are in
[mcp_ui.cpp](https://github.com/ate47/atian-cod-tools/blob/main/src/core/acts-ui/mcp_ui.cpp), they
are registered with the [MCP SDK](https://github.com/ate47/atian-cod-tools/blob/main/include/acts_api/mcp.h)
(`ActsAPIMcp_RegisterTool`), which lets a module add tools to the MCP server at runtime and return
several contents (texts, images).
