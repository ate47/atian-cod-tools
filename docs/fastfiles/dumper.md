---
title: fastfiles.dumper.title
layout: default
parent: fastfiles.index.title
nav_order: 1
---

# {% t fastfiles.dumper.title %} {#dumper}
{: .no_toc }

{% t fastfiles.dumper.dumper.1 %}

## {% t fastfiles.dumper.usage %} {#usage}

{% t fastfiles.dumper.usage.1 %}
```pwsh
acts fastfile -r <handler> <path/to/file.ff>
```

{% t fastfiles.dumper.usage.2 %}

{% t fastfiles.dumper.usage.3 %}

```pwsh
acts fastfile -R
```

{% t fastfiles.dumper.usage.4 %}

```pwsh
acts -d fastfile -r gsc "O:\SteamLibrary\steamapps\common\Call of Duty Black Ops III\zone\zm_zod_patch.ff"
```

{% t fastfiles.dumper.usage.5 %}

## {% t fastfiles.dumper.oodle-formats %} {#oodle-formats}

{% t fastfiles.dumper.oodle-formats.1 %}

{% t fastfiles.dumper.oodle-formats.2 %}

## {% t fastfiles.dumper.patch-files %} {#patch-files}

{% t fastfiles.dumper.patch-files.1 %}

{% t fastfiles.dumper.patch-files.2 %}

## {% t fastfiles.dumper.game-dumpers %} {#game-dumpers}

{% t fastfiles.dumper.game-dumpers.1 %}

```pwsh
acts game_dump bo3 "O:\SteamLibrary\steamapps\common\Call of Duty Black Ops III\"
```

{% t fastfiles.dumper.game-dumpers.2 %}

```pwsh
acts fastfile -r bo3 "O:\SteamLibrary\steamapps\common\Call of Duty Black Ops III\zone\"
```

{% t fastfiles.dumper.game-dumpers.3 %}

## {% t fastfiles.dumper.filter %} {#filter}

### {% t fastfiles.dumper.asset-types %} {#asset-types}

{% t fastfiles.dumper.asset-types.1 %}

```pwsh
acts fastfile -r bo7 "O:\SteamLibrary\steamapps\common\Call of Duty HQ\cod25\" -a "gscobj,luafile"
```

### {% t fastfiles.dumper.file-names %} {#file-names}

{% t fastfiles.dumper.file-names.1 %}

{% t fastfiles.dumper.file-names.2 %}

{% t fastfiles.dumper.file-names.3 %}

{% t fastfiles.dumper.file-names.4 %}

{% t fastfiles.dumper.file-names.5 %}

```pwsh
acts fastfile -r mwii "O:\SteamLibrary\steamapps\common\Call of Duty Modern Warfare II\" -I "O:\SteamLibrary\steamapps\common\Call of Duty Modern Warfare II\sp22"
```

{% t fastfiles.dumper.file-names.6 %}

```pwsh
acts fastfile -r bo7 "O:\SteamLibrary\steamapps\common\Call of Duty HQ\cod25\" -W "(((ww_|techsets_).*)|(.*_tr)).ff"
```

{% t fastfiles.dumper.file-names.7 %}

```pwsh
acts fastfile -r bo7 "O:\SteamLibrary\steamapps\common\Call of Duty HQ\cod25\" -w "fra_.+.ff"
```
