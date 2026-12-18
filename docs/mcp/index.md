---
title: MCP Server
layout: default
nav_order: 7
has_children: true
permalink: /mcp/
---

# MCP Server
{: .no_toc }

ACTS embeds a [Model Context Protocol](https://modelcontextprotocol.io/) (MCP) server, it lets an AI
client (Claude Code, VS Code, ...) call ACTS tools directly: hash lookup, GSC decompilation, GSC VM
opcodes edition, executable dumping, ...

1. TOC
{:toc}

## Start the server

### Using the UI

The server can be started from the UI, in the [MCP Servers]({% link ui/mcp-servers.md %}) tool. If the
server is enabled there, it is started automatically with the UI. This is required to use the
[UI tools]({% link mcp/ui.md %}), which are not available with `acts http_server`.

### Using the CLI

Run the `http_server` tool in a console and keep it opened while the client is using it:

```pwsh
acts http_server
```

The server only listens on the local machine by default, it creates these MCP endpoints:

| Endpoint | Tools |
|----------|-------|
| `http://127.0.0.1:22808/mcp` | All the tools |
| `http://127.0.0.1:22808/mcp/{category}` | Only the tools of a category |

The categories are:

| Category | Endpoint | Content |
|----------|----------|---------|
| [common]({% link mcp/common.md %}) | `http://127.0.0.1:22808/mcp/common` | Hash lookup, executable and game dumps |
| [gsc]({% link mcp/gsc.md %}) | `http://127.0.0.1:22808/mcp/gsc` | GSC VM, opcodes, scripts and decompiler |
| [ui]({% link mcp/ui.md %}) | `http://127.0.0.1:22808/mcp/ui` | Qt UI windows and screenshots (server started from the UI) |

Use a category endpoint to give a client only the tools it needs, a smaller tool list is easier for
the model to use.

Opening `http://127.0.0.1:22808/` in a browser (GET) prints the server information with the endpoints
and the list of the tools with their schemas.

### Options

```text
acts http_server (options)
```

| Option | Description |
|--------|-------------|
| `--host [host]`, `-H` | Server host (default `127.0.0.1`) |
| `--port [port]`, `-p` | Server port (default `22808`) |
| `--no-mcp` | Disable the MCP server |
| `--help`, `-h` | Show the help |

{: .warning }
The tools can read and write files and run executables (`dump_exe`, `dump_game`) with your
user rights. Keep the default local host and don't expose the server to a network you don't trust.

{: .note }
The server uses the Streamable HTTP transport (JSON answers over `POST`), the notification stream
(`GET`) isn't supported. The state of the server (for example the opcodes edited with the
[GSC tools]({% link mcp/gsc.md %})) is kept in memory until the `http_server` process is stopped.

## Add the server to a client

### Claude Code

With the server running, add it with the `claude` command line:

```sh
# all the tools
claude mcp add --transport http acts http://127.0.0.1:22808/mcp

# only a category, with its own name
claude mcp add --transport http acts-gsc http://127.0.0.1:22808/mcp/gsc
claude mcp add --transport http acts-common http://127.0.0.1:22808/mcp/common
```

Use `--scope project` to write the server in a `.mcp.json` file shared with the repository or
`--scope user` to use it in all your projects (the default is `local`, only for you in the current
project). Then check the server:

```sh
claude mcp list
```

Inside Claude Code, `/mcp` shows the status of the servers. The tools are named
`mcp__acts__<tool>` (`mcp__acts-gsc__<tool>` for a category server named `acts-gsc`).

The same configuration as a `.mcp.json` file:

```json
{
  "mcpServers": {
    "acts": {
      "type": "http",
      "url": "http://127.0.0.1:22808/mcp"
    }
  }
}
```

### Other clients

Any client supporting the HTTP MCP transport can use the endpoint URL. For example, in VS Code
(`.vscode/mcp.json`):

```json
{
  "servers": {
    "acts": {
      "type": "http",
      "url": "http://127.0.0.1:22808/mcp"
    }
  }
}
```

If the client only supports `stdio` servers, use a HTTP bridge such as `mcp-remote`:

```sh
npx mcp-remote http://127.0.0.1:22808/mcp
```

## Tools

The list of the tools is also available with `acts mcp_tools`.

- [Common tools]({% link mcp/common.md %})
- [GSC tools]({% link mcp/gsc.md %})
- [UI tools]({% link mcp/ui.md %})

## Sources

The tools are registered with `ADD_MCP_TOOL` in
[mcp_tool.hpp](https://github.com/ate47/atian-cod-tools/blob/main/src/core/acts/tools/mcp/mcp_tool.hpp),
the server is in
[http.cpp](https://github.com/ate47/atian-cod-tools/blob/main/src/core/acts/tools/http/http.cpp).
