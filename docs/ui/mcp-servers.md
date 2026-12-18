---
title: MCP Servers
layout: default
parent: UI
nav_order: 7
---

# MCP Servers
{: .no_toc }

Menu: `Utilities/MCP Servers`

![MCP Servers window]({{ '/img/ui-tools/mcp-servers.png' | relative_url }})

Start and configure the [MCP server]({% link mcp/index.md %}) embedded in the UI, so an AI client can use
the ACTS tools.

- **Enable http server**: start the http server.
- **Enable MCP tools**: serve the MCP tools on the server.
- **Host** and **Port**: address the server listens on (default `127.0.0.1:22808`). The status line under
  them shows if the server is running and the URL of the MCP server.
- **Endpoint / Tool** list: each endpoint (`/mcp`, `/mcp/common`, `/mcp/gsc`, ...) with its URL and its
  number of tools. Expand an endpoint to see its tools and their description.
- The text area below shows the URL and the tools of the selected endpoint.
- **Restart http server**: apply a new host or port.
- **Copy endpoint URL**: copy the URL of the selected endpoint, to use it in the client configuration.

When the server is started from the UI, the [UI tools]({% link mcp/ui.md %}) are also available, they
let a client open the tools of the UI and take screenshots of them.
