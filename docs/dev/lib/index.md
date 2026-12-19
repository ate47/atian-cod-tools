---
title: Library
layout: default
parent: Developer
nav_order: 3
has_children: true
permalink: /dev/lib/
---

# Library
{: .no_toc }

Every build of ACTS (the release, the dev build and the Linux build) contains the libraries and the headers
used by the tools. They can be used to reuse the existing resources (hashes, GSC VM, compiler,
decompiler, compression, ...) in another project, without compiling ACTS.

1. TOC
{:toc}

## Package content

The zip (`acts.zip`, `acts-dev.zip` or `acts-linux.zip`, see the
[releases](https://github.com/ate47/atian-cod-tools/releases/latest)) contains an `acts` directory:

```text
acts/
  bin/
    acts-common.dll       common library (CLI tools, hashes, GSC, ...)
    acts-common-ui.dll    common UI library (Qt widgets)
    ...                   executables, Qt and other dependencies, data and package_index
  lib/
    acts-common.lib       import library of acts-common.dll
    acts-common-ui.lib    import library of acts-common-ui.dll
  include/
    acts_api/*.h          C headers of the API
  examples/               C examples of the API
  licenses/
```

| Directory | Content |
|-----------|---------|
| `bin/` | The binaries, the library has to be next to (or findable from) your executable at runtime. Also contains the `data` and `package_index` directories used by the libraries (hash index, GSC string index) |
| `lib/` | The import libraries to link with on Windows |
| `include/` | The headers of the API, see [Headers]({% link dev/lib/headers.md %}) |
| `examples/` | Small C programs using the API (version check, logs, config, hash, GSC compiler) |

{: .note }
On Linux, the package only contains the shared objects (`.so`) in `bin/`, the `lib/` directory is empty,
link directly with the shared object.

The dev package (`acts-dev.zip`) also contains the `.pdb` files of the binaries.

## Common library and UI library

The project has two libraries:

- `acts-common`: the common library. It contains the CLI tools and the API described in
  [Headers]({% link dev/lib/headers.md %}). It doesn't depend on the UI library.
- `acts-common-ui`: the common UI library. It contains the Qt widgets, it depends on the common library.
  Its headers end with `_ui` (`api_ui.h`, `internal_ui.h`).

The API is a **C API**: the functions are `extern "C"`, so it can be used from C, C++ and any language
able to call a C library.

## Pages

- [Getting started]({% link dev/lib/getting-started.md %}): include the headers, link the library and check the version.
- [Headers]({% link dev/lib/headers.md %}): content of each header of `include/acts_api/`.
- [Extending ACTS]({% link dev/lib/extending.md %}): register a tool or an MCP tool from your own module.

The headers are in
[include/acts_api](https://github.com/ate47/atian-cod-tools/tree/main/include/acts_api), the examples in
[examples](https://github.com/ate47/atian-cod-tools/tree/main/examples).
