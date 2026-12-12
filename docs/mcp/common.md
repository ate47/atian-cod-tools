---
title: Common tools
layout: default
parent: MCP Server
nav_order: 1
---

# Common tools
{: .no_toc }

Tools of the `common` category, available on `http://127.0.0.1:22808/mcp/common` and
`http://127.0.0.1:22808/mcp`. See [MCP Server]({% link mcp/index.md %}) to start the server.

1. TOC
{:toc}

## Hashes

### hash_lookup

Lookup hashes in the hash database (see the [hash tool]({% link tools/hash.md %})).

| Argument | Type | Description |
|----------|------|-------------|
| `hash` (required) | string or string[] | Hash or array of hashes (`hash_xxx` pattern) |

Returns, for each hash, the string, `unknown hash` or `bad format`. The answer is an array if the
input is an array.

## Executable dumps

These tools run the executable to dump it, the result can then be used by ACTS (see the
[executable dumper]({% link tools/exe-dumper.md %})). The default output is
`deps/<exe name>_dump.exe` in the ACTS directory.

### list_game_dumps

List the games supported by `dump_game`. No argument.

Returns an array of `{ id, exe, dlls, rebuildIAT }`: the game id, the exe (relative to the game
directory), the dlls copied next to the dump and if the import table needs to be rebuilt.

### dump_game

Dump the exe of a game so it can be used by ACTS. The exe is started to be dumped and the required
dlls are copied next to the dump.

| Argument | Type | Description |
|----------|------|-------------|
| `id` (required) | string | Game id, see `list_game_dumps` |
| `path` (required) | string | Game directory |
| `output` | string | Output file |

Returns `{ installedDlls[], output }`.

### dump_exe

Dump an exe protected by an anti-cheat/packer: the exe is started under a debugger and its unpacked
image is written into `output`. To dump a game, prefer `dump_game`.

{: .warning }
This tool runs the exe.

| Argument | Type | Description |
|----------|------|-------------|
| `exe` (required) | string | Path of the exe to dump |
| `output` | string | Output file |
| `rebuildIAT` | boolean | Rebuild the import table, required for the games where the anti-cheat mixes it |

Returns `{ output }`.

### dump_process

Dump the main module of a running process by its pid.

| Argument | Type | Description |
|----------|------|-------------|
| `pid` (required) | integer | Process id |
| `output` | string | Output file |
| `rebuildIAT` | boolean | Rebuild the import table |

Returns `{ output }`.

## Development

`blank_tool` (no argument) and `blank_tool_args` (`value`: string, required) are placeholders used to
test the server, they do nothing. They aren't available in the CI builds.
