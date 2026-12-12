---
title: Executable Dumper
layout: default
parent: Tools
nav_order: 2
---

# Executable Dumper
{: .no_toc }

For now this is an experimental feature allowing to dump a packed executable. The generated dump is enough for an usage with the Fastfile handlers.

## Dumper

This tool allows to dump a packed executable.

### Using the UI

![Using the UI](https://github.com/user-attachments/assets/cc40e38c-b6d6-4b38-a497-ea151578b64e)

An optional check `Rebuild import table` is available, it might be required with protected game like Black Ops Cold War or after.

### Using the CLI

```pwsh
acts exe_dump 'P:/SteamLibrary/steamapps/common/Call of Duty HQ/cod.exe' --rebuildIAT
```
An optional param `--rebuildIAT` is available to rebuild import table, it might be required with protected game like Black Ops Cold War or after.

## Game Dumper

For now only available in the cli, it allows to dump a game and the required dll giving its path.

```pwsh
acts game_dump bo7 "P:\SteamLibrary\steamapps\common\Call of Duty HQ\cod25\"
```
