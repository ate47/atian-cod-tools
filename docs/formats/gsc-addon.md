---
title: ACTS GSC Addon
layout: default
parent: File Formats
nav_order: 4
---

# ACTS GSC Addon
{: .no_toc }

The acts GSC addon format is a format to expand the information stored by gsc files. It is compiled directly inside the gsc file.

These information can be used by a custom gsc linker to provide more features. (detours) The decompiler can also read these information.

## File structure

The header is first composed of these field:

- file magic `0x0d0a42494124` (64 bits integer)
- file version (8 bits integer)
- padding (24 bits integer)
- flags (32 bits integer)

It is located directly after the original GSC header, its location is then non static between GSC revisions.

Depending on the file version, the header can then have these fields:

### version `0x10`

- detours offset (32 bits integer)
- detours count (32 bits integer)
- checksum offset (32 bits integer)

## Information

### Detours table

The detours table can be obtained at the index described by detours offset and contains detours count detours.

A detour is defined by this structure

- hashed function namespace (64 bits integer)
- hashed function name (64 bits integer)
- hashed function script (64 bits integer)
- detour stub location in the gsc file (32 bits integer)
- detour stub size (32 bits integer)

> It can be used to implement function detours within a custom linker.

### Checksum offset 

Not to be confused with the checksum. The checksum offset is the address of the checksum data in the gsc script.

Depending on the game, it has a different meaning

- **MWIII and after**: Address of the string to set the checksum value, the string max size is at least 20 characters.
- **CW**: Address of the checksum emit opcode.

> If no checksum was provided during the compilation and the injector replace a particular script, its checksum should be replaced.
