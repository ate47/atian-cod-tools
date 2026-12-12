---
title: Dumper
layout: default
parent: Fast Files
nav_order: 1
---

# Dumper
{: .no_toc }

acts contains a fast file dumper, on the supported games, it allows extracting different kind of assets.

## Usage

The tool has the name `fastfile`. The syntax is
```pwsh
acts fastfile -r <handler> <path/to/file.ff>
```

- `<handler>` is the handler to use to read the data
- `<path/to/file.ff>` is the fastfile location

The option `-R` prints the handlers list

```pwsh
acts fastfile -R
```

For example, to dump all the GSC script from the fastfile `zm_zod_patch.ff` of a Black Ops 3 install, the command is:

```pwsh
acts -d fastfile -r gsc "O:\SteamLibrary\steamapps\common\Call of Duty Black Ops III\zone\zm_zod_patch.ff"
```

![output](https://github.com/user-attachments/assets/3d541be4-ca91-467c-89b8-0da699c68f01)

## Oodle formats

Some games after bo3 are using the [Oodle compression](https://www.radgametools.com/oodle.htm), acts will need you to copy inside your acts the `oo2core_X_win64.dll` file of your Call of Duty install (X the version) into the `bin/deps` directory of acts.

If you are using the [`game_dump`]({% link tools/exe-dumper.md %}) tool, the oodle dll will be added to deps by default.

## Patch files

Patch (`.fd` or `.fp`) files might be available with the fast file. To use get the latest version of the fastfile data, the patch should be loaded using the `-p` option.

Secondary patch (`.fc`) files might also be available to patch the fast file after the patch files. The secondary patch files can be loaded using the `-c` option. If patch files (`.fp` or `.fd`) are present, the `-p` option should also be added.

## Game dumpers

To use game dependant dumpers, you might need a dump of your exe. To create one you can use the [`game_dump` tool]({% link tools/exe-dumper.md %}) with the path of the game. For example with Black Ops 3

```pwsh
acts game_dump bo3 "O:\SteamLibrary\steamapps\common\Call of Duty Black Ops III\"
```

Then the game dumper can be used. For example, to dump the assets using the Black Ops 3 dump tool, the command is

```pwsh
acts fastfile -r bo3 "O:\SteamLibrary\steamapps\common\Call of Duty Black Ops III\zone\"
```

(some assets might not be available to dump)

## Filter

### Asset Types

To only dump certain asset types, the `-a [asset]` option can be used. Use a coma for multiple assets. for example to only dump the gsc and lua compiled files, the command is

```pwsh
acts fastfile -r bo7 "O:\SteamLibrary\steamapps\common\Call of Duty HQ\cod25\" -a "gscobj,luafile"
```

### File Names

To filter the file names different options are available

- `-w [regex]` : filter only the fastfiles matching this pattern\*
- `-W [regex]` : ignore the fastfiles matching this pattern\*
- `-I [path]` : path ignore

The patterns are done using [regular expressions](https://en.wikipedia.org/wiki/Regular_expression), not wildcards.

**Some use cases**

In mwii, the sp files are in the `sp22` directory and the mp files are at the root directory, the mp executable can't dump sp files so we need to ignore them. I suggest this command using `-I`

```pwsh
acts fastfile -r mwii "O:\SteamLibrary\steamapps\common\Call of Duty Modern Warfare II\" -I "O:\SteamLibrary\steamapps\common\Call of Duty Modern Warfare II\sp22"
```

In iw9 games, a lot of fastfiles are there for graphic data, they usually end with `_tr` or start with `ww_` / `techsets_`. I suggest this command using `-W`

```pwsh
acts fastfile -r bo7 "O:\SteamLibrary\steamapps\common\Call of Duty HQ\cod25\" -W "(((ww_|techsets_).*)|(.*_tr)).ff"
```

It might also be interesting to only dump the localized fastfiles, for French localized I suggest this command using `-w`

```pwsh
acts fastfile -r bo7 "O:\SteamLibrary\steamapps\common\Call of Duty HQ\cod25\" -w "fra_.+.ff"
```
