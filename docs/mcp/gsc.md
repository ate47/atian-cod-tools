---
title: GSC tools
layout: default
parent: MCP Server
nav_order: 2
---

# GSC tools
{: .no_toc }

Tools of the `gsc` category, available on `http://127.0.0.1:22808/mcp/gsc` and
`http://127.0.0.1:22808/mcp`. See [MCP Server]({% link mcp/index.md %}) to start the server and the
[GSC section]({% link gsc/index.md %}) for the language.

1. TOC
{:toc}

Common arguments:

- `vm`: the `internalName` of a VM, from `list_gsc_vm`.
- `platform`: a platform id, from `list_gsc_platforms`. A VM only defines some of them.
- `path`: a compiled GSC/CSC file, or a directory searched recursively. The VM is read from the magic
  of each file.

{: .note }
The opcodes edited by `set_gsc_vm_opcodes` and `remove_gsc_vm_opcodes` are kept in memory by the
running server, they are used by the other tools (decompiler, comparison, ...) until the server is
stopped. Use `dump_gsc_vm_opcodes` to save them.

## VM information

### list_gsc_vm

List the GSC VM and their platforms. No argument. Returns an array of
`{ internalName, name, platforms[] }`.

### list_gsc_platforms

List the platform ids usable in the `platform` arguments. No argument. Returns an array of
`{ id, name }`.

### get_gsc_vm_info

Get all the information about a VM: names, magic, flags, platforms, hash opcodes, global variables,
operator functions and datatypes. Use `get_gsc_vm_opcodes` for the opcode values.

| Argument | Type | Description |
|----------|------|-------------|
| `vm` (required) | string | VM internalName |

## Opcodes

### list_gsc_opcode_names

List the opcode names usable in the other opcode tools.

| Argument | Type | Description |
|----------|------|-------------|
| `filter` | string | Case insensitive substring |

### get_gsc_vm_opcodes

Get the opcodes defined by a VM for a platform. Returns an array of `{ opcode, values[] }`.

| Argument | Type | Description |
|----------|------|-------------|
| `vm` (required) | string | VM internalName |
| `platform` (required) | string | Platform id |

### dump_gsc_vm_opcodes

Dump the opcodes of a VM for a platform in the actsop csv format
(`VM,PLATFORM,OPCODE,VALUES`, values in hex, the values not used are in the `Undefined` line). The
csv is returned, or written into `output` if it is set.

| Argument | Type | Description |
|----------|------|-------------|
| `vm` (required) | string | VM internalName |
| `platform` (required) | string | Platform id |
| `output` | string | File to write the dump into |
| `dumpType` | `csv` or `cpp` | `csv` (default), or `cpp` for one `vminfo->RegisterOpCode(PLATFORM_X, OPCODE_Y, 0x.., ...);` line per opcode (the format of the opcode registries, without the `Undefined` pool) |
| `compact` | boolean | csv only: only list the unused values below the highest used one |

{: .note }
Some clients can show this tool without arguments in their tool list, the arguments above are
still accepted.

### set_gsc_vm_opcodes

Add or replace opcode values in a VM for a platform. A value already used is replaced.

| Argument | Type | Description |
|----------|------|-------------|
| `vm` (required) | string | VM internalName |
| `platform` (required) | string | Platform id |
| `opcodes` (required) | array | Entries `{ opcode, values[] }`, `opcode` is a name from `list_gsc_opcode_names` and `values` integers (0-65535) |

### remove_gsc_vm_opcodes

Remove opcode values from a VM for a platform.

| Argument | Type | Description |
|----------|------|-------------|
| `vm` (required) | string | VM internalName |
| `platform` (required) | string | Platform id |
| `values` (required) | integer[] | Opcode values to remove (0-65535) |

### translate_gsc_opcodes

Translate the opcodes of a VM to another by comparing the compiled scripts
(`.gscc`/`.cscc`/`.gscbin`/`.cscbin`) of two directories: the same scripts compiled for the old and
the new VM, with similar code segments. The VM are read from the magic of the files.

| Argument | Type | Description |
|----------|------|-------------|
| `old` (required) | string | Directory of the compiled scripts of the old VM |
| `new` (required) | string | Directory of the compiled scripts of the new VM |
| `platform` | string | Platform of the old VM opcodes (`pc` by default) |
| `export` | boolean | Also compare the functions of the scripts with a different code segment (experimental) |
| `apply` | string | Platform of the new VM to register the mappings without conflicts into (like `set_gsc_vm_opcodes`) |

Returns `{ oldVm, newVm, oldScripts, newScripts, mappings, conflicts, unmapped, applied? }`:

- `mappings`: entries `{ opcode, values[] }`, the old opcode name and its new values.
- `conflicts`: opcodes with several values in a byte VM, or sharing a value with another opcode.
- `unmapped`: opcodes of the old VM without any new value.

This is the first step to port the opcodes to a new VM revision, the remaining ones can be found
with `compare_gsc_function`.

## Scripts

### get_gsc_script_data

Read the header data of the compiled GSC/CSC files of a path.

| Argument | Type | Description |
|----------|------|-------------|
| `path` (required) | string | Compiled file or directory |

Returns an array of `{ path, success, error?, vm, magic, fileSize, name, checksum, ... }` with the
count and offset of the includes, exports, imports, strings, devStrings, globalVariables,
animTreesSingle, animTreesDouble and tokens, plus `cseg` and `exportList` (the functions: name,
namespace, fileNamespace, checksum, address, size, paramCount, flags). Names are strings, or
`type_hash` when unknown.

### search_gsc_scripts

Search the compiled GSC/CSC files of a path. The filters are optional and combined with AND. The
names must be exact, they are hashed with the hash of the VM of each script.

| Argument | Type | Description |
|----------|------|-------------|
| `path` (required) | string | Compiled file or directory |
| `script` | string | Exact script name |
| `function` | string | Exact function name (an export of the script) |
| `namespace` | string | Exact namespace name, can also be the file namespace |
| `counts` | object | `{ includes\|exports\|imports\|strings\|devStrings\|globalVariables\|animTreesSingle\|animTreesDouble\|tokens: { min?, max? } }` |

Returns `{ matches: [ { path, vm, name, counts, exports? } ], scanned, failed }`, `exports` being the
matching functions.

## Decompiler

### decompile_gsc_file

Decompile or disassemble the compiled GSC/CSC files of a path with the current VM opcodes (see the
[decompiler]({% link gsc/decompiler.md %})).

| Argument | Type | Description |
|----------|------|-------------|
| `path` (required) | string | Compiled file or directory |
| `platform` | string | Platform id (`pc` by default). A platform not defined by the VM of a file is reported as an error of the file |
| `mode` | string | `decompile` (default), `asm`, `both` or `status` (only the files with errors, without the output) |
| `exports` | array | Restrict the output to some functions, entries `{ function, namespace?, script? }` with exact names (`script` requires `namespace`) |
| `maxErrors` | integer | Stop the loop over the files once this number of errors is reached |
| `useInternalNames` | boolean | Print the opcode names of `list_gsc_opcode_names`/`set_gsc_vm_opcodes` in the asm |
| `summary` | boolean | Group the errors by message (`{ message, count, scripts[], functions[] }` samples) instead of listing the files |
| `outputFile` | string | Write the full json result into a file and only return the totals |
| `header` | boolean | Add the header of the script |
| `hideOpcodeValues` | boolean | Hide the opcode values in the asm |

Returns `{ files: [ { path, success, error?, errors[], output } ], processed, totalFiles, totalErrors,
stoppedEarly }`. Each error is `{ message, function, namespace, script }` (missing opcodes, ...).

{: .important }
For a big dump, use `summary` and `outputFile` to keep the answer small.

### compare_gsc_function

Disassemble the same function in two dumps with the internal opcode names and without the opcode
values, and return only the differences. The script is found by its name in each directory.

| Argument | Type | Description |
|----------|------|-------------|
| `old` (required) | string | Directory (or file) of the old dump |
| `new` (required) | string | Directory (or file) of the new dump |
| `function` (required) | string | Function name |
| `namespace` (required) | string | Namespace name |
| `script` (required) | string | Exact script name |
| `platform` | string | Platform of the old dump (`pc` by default) |
| `newPlatform` | string | Platform of the new dump (same as `platform` by default) |
| `full` | boolean | Add both complete listings |

Returns `{ oldFile, newFile, oldLines, newLines, equalLines, identical, hunks }`, with the hunks
`{ before, old[], new[], after, sameSize }` where `before`/`after` are the matching lines around a
difference. A hunk with the same number of lines on both sides, where the new line is an unknown
opcode, gives the candidate opcode of that unknown value.

## Example: port the opcodes to a new VM revision

1. `list_gsc_vm` to find the VM, then `translate_gsc_opcodes` with the dumps of the old and new
   scripts and `apply` set to the platform.
2. `decompile_gsc_file` with `mode` `status`, `summary` and `outputFile` to list the missing opcodes.
3. `compare_gsc_function` on a function using a missing opcode to find the candidate, then
   `set_gsc_vm_opcodes` to register it. Repeat from step 2.
4. `dump_gsc_vm_opcodes` with `dumpType` `cpp` to get the lines to add to the opcode registry.
