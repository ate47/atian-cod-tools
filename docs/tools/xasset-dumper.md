---
title: XAsset Dumper
layout: default
parent: Tools
nav_order: 3
---

# XAsset Dumper
{: .no_toc }

## XAssets dump

For IW games, acts will load the assets from [Cordycep](https://github.com/Scobalula/Cordycep).

The command to dump the pools is `dp [poolname]`, not all the pools are available for a dump.

For example, to dump all the ddl from bo4, start bo4 and then in the terminal run

```pwsh
acts dp ddl
```

It'll dump all the ddl files from the game memory.

For some assets, it is required to be in the corresponding mode or map. When using Cordycep, the corresponding fastfile should be loaded.

## XAsset type names

Most of the names can be found in [ate47/t8-atian-menu](https://github.com/ate47/t8-atian-menu/tree/master/docs/notes).

To find the names, the tool `exe_pool_dumper` can be used, it requires an exe dump.

To fetch the params, the tool without any param can be used.

```pwsh
acts exe_pool_dumper
```

For example to dump the pool names of cw, the command is

```pwsh
acts exe_pool_dumper cw.exe "zone" ""
```

It'll create the file `pools.hpp`.
