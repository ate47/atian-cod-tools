---
title: Build from source
layout: default
parent: Developer
nav_order: 1
permalink: /dev/compile
---

# Build from source
{: .no_toc }

How to compile acts on Windows and Linux, and what changes with the GPL-3 build.
{: .fs-6 .fw-300 }

<details open markdown="block">
  <summary>Table of contents</summary>
  {: .text-delta }
- TOC
{:toc}
</details>

---

## Overview

acts uses [CMake](https://cmake.org/) as its build system and [vcpkg](https://github.com/microsoft/vcpkg)
(manifest mode) for its dependencies. Everything is configured through the presets in
`CMakePresets.json`.

| Platform | What is built | Preset |
|----------|---------------|--------|
| Windows  | Everything (CLI, Qt UI, game DLLs) | `default` |
| Linux    | Shared library, common library and CLI only | `linux` |

## Get the sources

The repository uses submodules, clone it recursively:

```sh
git clone --recursive https://github.com/ate47/atian-cod-tools.git
cd atian-cod-tools
# or, if you already cloned it
git submodule update --init --recursive
```

## Partial builds

While working on one part of acts, you can compile only some modules with `-DACTS_MODULES`, for example
`"-DACTS_MODULES=fastfile_linker;bo4"`, or `core` for none of them. The GSC compiler and decompiler are always
built and the required modules are added automatically. The module list is in
[`AGENTS.md`](https://github.com/ate47/atian-cod-tools/blob/main/AGENTS.md#partial-builds).

The default is `all`. Partial builds are meant for the CLI and are checked on Linux only.

## Windows

### Requirements

- Visual Studio with the *Desktop development with C++* workload (MSVC v143 toolset)
- [CMake](https://cmake.org/download/)
- [Qt 6](https://www.qt.io/download-open-source), only for the UI. Skip it with `-DNO_QT_BUILD=ON`
- LLVM `clang-format`, only to run the format targets
- Java, only to develop the GSC grammar (ANTLR)

### Configure

```pwsh
.\vcpkg\bootstrap-vcpkg.bat
cmake -S . -B build --preset default
```

This creates the Visual Studio solution in `build/` (`AtianCodTools.slnx`).

### Compile

```pwsh
cmake --build build --config Release
```

The binaries are written in `build/bin/Release/`. You can also open the solution in Visual Studio.

### Tests

The `default` preset enables `BUILD_TESTS`. After building, run:

```pwsh
build\bin\Release\acts.exe test
build\bin\Release\acts.exe test "[gsc]"
```

### Visual Studio

The IDE can be used to build and debug acts: open `build/AtianCodTools.slnx` and select the
`acts` project as the startup project.

To discover and run the tests in the Test Explorer, install the
[Catch2 Test Adapter](https://marketplace.visualstudio.com/items?itemName=JohnnyHendriks.ext01)
extension (*Extensions > Manage Extensions*). The configuration step generates
`build/AtianCodTools.runsettings`, select it in *Test > Configure Run Settings > Select Solution
Wide runsettings File*. It tells the adapter to run the tests of `acts-common` through the
`test-acts.exe` helper. The tests are only available when `BUILD_TESTS` is on.

### Package

```pwsh
scripts\package.ps1 -deployQt
```

The archive is created in `build/package/acts.zip` with the licenses.

{: .important }
The licenses must always be distributed with acts.

## Linux

Only the cross-platform parts are built: the shared library, `acts-common` and the CLI. The game
process tools, the Qt UI, the game DLLs and the hooks are Windows only.

```sh
sudo apt install build-essential python3 pkg-config ninja-build cmake
./vcpkg/bootstrap-vcpkg.sh
cmake --preset linux            # or linux-tests to build the tests
cmake --build build
build/bin/acts --help
```

The package is created with `scripts/package.ps1` (PowerShell 7) and named `acts-linux.zip`.

## CMake options

| Option | Default | Description |
|--------|---------|-------------|
| `CI_BUILD` | `OFF` | CI/dev build define |
| `GPL_BUILD` | `OFF` | [GPL-3 build](#gpl-3-build) |
| `BUILD_TESTS` | `OFF` (`ON` in the presets) | Build the Catch2 tests |
| `STATIC_ACTS` | `OFF` | Build `acts-common` as a static library instead of a DLL |
| `ALL_PLATFORM_ACTS` | `OFF` | Only build the cross-platform modules (forced on Linux) |
| `NO_QT_BUILD` | `OFF` | Do not build the Qt UI |
| `PRERELEASE_BUILD` | `OFF` | Prerelease build define |

## Formatting

The code is formatted with clang-format.

```sh
cmake --build build --target format        # format the project
cmake --build build --target check-format  # check only (used by the CI)
```

## GPL-3 build

acts can be distributed under the [MIT](https://github.com/ate47/atian-cod-tools/blob/main/licenses/mit.md)
or the [GPL-3](https://github.com/ate47/atian-cod-tools/blob/main/licenses/gpl3.md) license. The
default build is **MIT and contains no GPL code**.

Some features depend on [xensik/gsc-tool](https://github.com/xensik/gsc-tool) (GPL-3), for example
the `scriptfile` support of the recent Call of Duty games (marked `gpl*` in the README). They are
only compiled with `GPL_BUILD`, which adds the targets from `cmake/deps-gpl/` and the `GPL_BUILD`
define, and appends `-gpl` to the version string.

```pwsh
cmake -S . -B build --preset gpl       # or ci-gpl for the CI configuration
cmake --build build --config Release
```

{: .warning }
The result of a GPL build can only be distributed under the GPL-3 license. Use this build only when
working on GPL code, and never include GPL code in the default build.

## Release

### Custom release

After a compilation, `scripts/package.ps1` creates an acts package, see [Package](#package).

### Deploy a release

When code is pushed to the repository, GitHub Actions compiles it and publishes the result in the
[releases](https://github.com/ate47/atian-cod-tools/releases). The `latest_build` tag contains the
latest build.

To release a new version, call `scripts/setversion.ps1` with the version:

```pwsh
scripts/setversion.ps1 3.2.1
```

It updates the version file. The file `release/RELEASE.MD` contains the release note. The workflow
`.github/workflows/build.yml` can then be triggered with a release build.

## Contribute

See [CONTRIBUTING.md](https://github.com/ate47/atian-cod-tools/blob/main/.github/CONTRIBUTING.md)
to add a feature.

## Continuous integration

The GitHub workflow uses the `ci` (or `ci-gpl`) presets, checks the format, runs the tests and
packages the result. Use the same presets locally to reproduce a CI failure.
