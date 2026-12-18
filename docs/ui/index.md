---
title: UI
layout: default
nav_order: 8
has_children: true
permalink: /ui/
---

# UI
{: .no_toc }

The ACTS UI (`acts-ui3`) is a Qt application with a main area where each tool opens in its own window.
The tools are available in the menu bar, and a file can be opened with a tool when its extension is
supported (for example a `.dll` with the [DLL Injector]({% link ui/dll-injector.md %})).

![Atian Tools UI]({{ '/img/ui-main.png' | relative_url }})

| Tool | Menu | Description |
|------|------|-------------|
| [Hash]({% link ui/hash.md %}) | Utilities | Hash a string with the game hash functions |
| [DLL Injector]({% link ui/dll-injector.md %}) | Utilities | Inject a DLL when a game starts |
| [Executable Dumper]({% link ui/exe-dumper.md %}) | Utilities | Dump a running executable |
| [GSC Injector]({% link ui/gsc-injector.md %}) | GSC | Decompile and inject a compiled GSC script |
| [BO4/CW Errors]({% link ui/t89-errors.md %}) | Games/Black Ops 4 | Encode and decode error codes |
| [PS4 Tool]({% link ui/bo6-ps4.md %}) | Games/Black Ops 6 | Send commands and scripts to a PS4 |
| [MCP Servers]({% link ui/mcp-servers.md %}) | Utilities | Start the MCP server used by AI clients |

{: .note }
The screenshots of this section can be generated with the [UI MCP tools]({% link mcp/ui.md %}).
