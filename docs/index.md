---
title: Home
layout: home
nav_order: 1
---

# Atian Tools
{: .fs-9 }

Toolkit to handle different tasks, mainly linked with Call of Duty.
{: .fs-6 .fw-300 }

[Download latest release](https://github.com/ate47/atian-cod-tools/releases/latest){: .btn .btn-primary .fs-5 .mb-4 .mb-md-0 .mr-2 }
[Dev build](https://github.com/ate47/atian-cod-tools/releases/tag/latest_build){: .btn .fs-5 .mb-4 .mb-md-0 }

---

## Downloads

| Channel | Link | Notes |
|---------|------|-------|
| Release | [Latest release](https://github.com/ate47/atian-cod-tools/releases/latest) | Recommended |
| Dev | [Latest dev build](https://github.com/ate47/atian-cod-tools/releases/tag/latest_build) | Might be unstable |

## Documentation

| Section | Content |
|---------|---------|
| [Tools]({% link tools/index.md %}) | Hashes, executable and XAsset dumpers, the hash UI |
| [UI]({% link ui/index.md %}) | Screenshots and description of each tool of the UI |
| [GSC]({% link gsc/index.md %}) | Syntax, compiler, decompiler and VM differences |
| [Fast Files]({% link fastfiles/index.md %}) | Dump and link fast files |
| [File Formats]({% link formats/index.md %}) | ACEF, CDB, WNI, GSC addon and debug files |
| [MCP Server]({% link mcp/index.md %}) | Let an AI client use the ACTS tools (hashes, GSC VM, decompiler, dumps) |
| [Data]({% link data/index.md %}) | Lists generated from the data files: runtime errors of Black Ops 4, Cold War and Black Ops 6 |
| [Developer]({% link dev/index.md %}) | [Build from source]({% link dev/compile.md %}), dictionary, hash algorithms, runtime errors |

## Credits

- [Serious's t8-compiler](https://github.com/shiversoftdev/t7-compiler) for some opcodes for Black Ops 4, it sped up the process of understanding the internal game functions. Also for the childthread operator syntax.
- [JariKCoding's CoDLuaDecompiler](https://github.com/JariKCoding/CoDLuaDecompiler) to understand the Lua HK scripting format.
- [Jake-NotTheMuss's hksc](https://github.com/Jake-NotTheMuss/hksc), modified to support BO4 Lua compilation for the fast file linker.
