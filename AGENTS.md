# Guidelines for this project

This directory is a multi-project repository containing C++ utilities for Windows, built with CMake. The project is called atian-cod-tools (ACTS).

The architecture is:

- Shared library (`src/core/shared/`): common static library functionality shared by the projects. Use it for common functionality.
  - Common ACTS library (`src/core/acts/`): library containing the UI and CLI utilities. It is
    normally built as a DLL; the `STATIC_ACTS` CMake option can build it statically.
    - ACTS CLI executable (`src/exe/cli/`): loads the common library and CLI tools.
  - Common UI DLL (`src/core/acts-ui/`): dynamic library containing the UI widgets and UI code.
    - ACTS UI executable (`src/exe/ui3/`): loads the common UI library and UI tools.
- BO3 DLL (`src/dll/bo3-dll/`): dynamic library loaded by Call of Duty: Black Ops III.
- BO4 DLL (`src/dll/shield-plugin/`): dynamic library loaded by Call of Duty: Black Ops 4.
- BOCW DLL (`src/dll/bocw-dll/`): dynamic library loaded by Call of Duty: Black Ops Cold War.

The `build/` directory contains generated CMake build files and artifacts. Do not edit files in
`build/` manually. CMake also generates version-related headers in the source tree; do not edit
those generated files manually either. Make source or CMake changes in the repository instead.

## Format

The code is formatted using clang-format. The CMake targets `format` and `check-format` can be used to format and validate the whole project.

Use `cmake --build build --target format` to format the project and `cmake --build build --target check-format` to check formatting without changing files.

## Conventions

Do not use the `auto` keyword. Use explicit types for local variables and declarations. The only
exceptions are structured bindings for tuples and iterators, where `auto` may be used when it
improves clarity.

Always use braces for control-flow statements, including single-statement bodies. Do not write
inline statements without braces for `if`, `else`, loops, or similar constructs.

## Setup and Build

This repository has multiple submodules, it is suggested to run `git submodule update --init --recursive`,
The dependencies are managed by vcpkg, run `.\vcpkg\bootstrap-vcpkg.bat` (or `./vcpkg/bootstrap-vcpkg.sh` for linux )
The rest of the repository is managed by cmake, to create the base project, use `cmake -S . -B build --preset default`.
By default the preset use the generated build system or Visual Studio to build the required configuration. CMake options
and setup behavior are defined by the root `CMakeLists.txt` and `scripts/setup.ps1`.

This project uses QT, it should be installed by the user, otherwise the cmake option `NO_QT_BUILD`,
can be used to turn off the QT parts.

The project is intended to be build on a Github CI using the `ci` cmake preset, it defines
`CI_BUILD` for explicitly configuring a ci/dev build codes.

The project is MIT-licensed by default and must not contain GPL code in the normal build. The
`gpl` or `ci-gpl` cmake presets define `GPL_BUILD` for explicitly configuring a GPL build. Use this define
only when GPL code is intentionally being developed; be careful not to introduce GPL code into the
default MIT-licensed project..

The `include/` directory contains the C SDK headers for the common and common UI DLLs. Headers
whose names end with `_ui` belong to the common UI DLL; the other headers belong to the common DLL.
The common UI DLL may depend on the common DLL, but the common DLL must not depend on the common UI
DLL.

SDK rules (`include/acts_api/`):

- Every struct passed to or from the SDK starts with a `size_t structSize` field (see `http_server.h`), the
  caller sets it to `sizeof(struct)` and the implementation rejects a null or zero `structSize`
  (`ActsAPISetLastMessage("Invalid structSize for options")`).
- Functions with many parameters take an options struct (`ActsAPI<Module>_<Function>Option`) instead of a
  long parameter list.
- Don't return a pointer to a global list to enumerate data, use a callback (handler + `void* ud`) called for
  each element, with a return value to stop the iteration (see `ActsAPIHash_GetHashIndexes`).

## Linux

Only the cross platform parts are built outside Windows (`ALL_PLATFORM_ACTS` is forced on): the shared library, the
common library (`acts-common`) and the CLI. The tools using a game process (memapi), ImGui/NUI or the Windows UI are not
compiled, and hooks (detours) are not supported. The Qt UI and the game DLLs are Windows only.

Install `build-essential python3 pkg-config` (vcpkg needs them), then:

```text
cmake --preset linux           # or linux-tests to build the tests
cmake --build build
build/bin/acts --help
```

Linux specific rules: the MSVC-isms (`__int64`, `__fastcall`, `_ReturnAddress`, ...) are mapped in
`includes_shared.hpp`, the platform code is in `platform/platform_linux.cpp`, use `hook::memory::ToPtr` to convert
function pointers or lambdas to `void*`, and declare the `operator<<` of a type in the namespace of the type.

## Partial builds

To compile faster, only build the modules you're working on with the `ACTS_MODULES` CMake option (default `all`).
It takes `core` (no module) or a `;` separated list of module names, the required modules are added automatically:

```text
cmake --preset linux-tests -DACTS_MODULES=core
cmake --preset linux-tests "-DACTS_MODULES=fastfile_linker;bo4"
cmake --preset linux-tests -DACTS_MODULES=all
```

The value is kept in the CMake cache, set it back to `all` to build everything. Changing it keeps the objects
already compiled. The GSC compiler and decompiler and the sources outside these folders are always built.

| Module | Sources (in `src/core/acts/`) | Requires |
|--------|-------------------------------|----------|
| `gsc` | always built (`tools/gsc/`) | |
| `gsc_obfuscator` | `tools/gsc/obfuscator/`, `tools/gsc/gsc_obfuscator*` | `fastfile_common` |
| `gsc_injector` | `tools/gsc/injector/`, `tools/gsc/gsc_injector*` | `bo3`, `bo4`, `bo6`, `cw` |
| `fastfile_common` | `tools/fastfile/` (without the folders below) | |
| `fastfile_linker` | `tools/fastfile/linkers/`, `compressors/` | `fastfile_common`, `bo3`, `cw` |
| `fastfile_unlinker` | `tools/fastfile/handlers/`, `decompressors/` | `fastfile_common`, `bo3`, `bo4`, `bo6`, `bo7`, `cw`, `mw19`, `mw22`, `sp23` |
| `bo3`, `bo6`, `bo7`, `mw19`, `mw22`, `sp23` | `tools/<module>/` | |
| `bo4` | `tools/bo4/`, `mods/t8_*` | |
| `cw` | `tools/cw/`, `mods/t9_*` | |
| `cordycep` | `tools/cordycep/` | `bo4`, `bo6`, `cw`, `mw19`, `sp23` |

The modules are declared in `cmake/modules.cmake`. When adding a dependency between modules, add it to this file and
to this table, and check that the module still links alone.

Partial builds are meant for the CLI: they are checked on Linux only, and the Qt UI needs all the modules (use
`NO_QT_BUILD=ON`).

## ACTS CLI

The command-line executable uses this structure:

```text
acts.exe (global options) tool (tool parameters)
```

Global options must appear before the tool name. Common options include:

- `--log [l]`: set the log level. `l` can be `p` (trace with source path), `t` (trace), `d`
  (debug), `i` (info), `w` (warning), or `e` (error).
- `--debug-data`: enable debug data collection so that, when the project crashes, it dumps a
  stack trace and register values.

For the complete list of global options, run `acts.exe --help`.

## Shared Library

### Logging

For logging, different levels are available (Error, Warning, Info, Debug, and Trace), each with a
macro. The parameters use the same format syntax as `std::format(fmt, ...)`; the level
configuration is set by the project. `core/logs.hpp` is automatically added in
`includes_shared.hpp`, included by all projects.

```cpp
LOG_ERROR("Error message {}", 42);
LOG_WARNING("Warning {}:{}", "foo", "bar");
LOG_INFO("Info");
LOG_DEBUG("Debug");
LOG_TRACE("Trace");
```

### Byte Buffers

To read buffers, the `core::bytebuffer` module provides different functions.

- `core/bytebuffer.hpp`: read buffers (`void*`, `size_t`)
- `core/bytebuffer_file.hpp`: read file streams (`std::ifstream`)

### Compression

The module `utils/compress_utils.hpp` provides functions for working with compressed buffers.
It supports lz4, zlib, deflate, gzip, zstd and oodle.

```cpp
// Compress data, destSize is updated to the new size, return success
bool Compress(CompressionAlgorithm alg, void* dest, size_t* destSize, const void* src, size_t srcSize);
// Decompress data, return the decompressed size or error if < 0
int Decompress2(CompressionAlgorithm alg, void* dest, size_t destSize, const void* src, size_t srcSize);
```

### Process and Memory

The shared library contains utilities for hooking and modifying memory in the current process. They are in the `hook` directory.

- `error.hpp`: error handling
- `library.hpp`: functions to manipulate HMODULEs
- `memory.hpp` and `process.hpp`: functions to manipulate processes and memory
- `module_mapper.hpp`: functions to load an executable or DLL in memory and use its functions
- `scan_container.hpp`: utilities to cache scans for a library

The `utils/memapi.hpp` module provides functions for controlling the memory of other processes.

### Other Utilities

- `cli/cli_options.hpp`: utility to create CLI options
- `core/config.hpp`: JSON configuration functions
- `core/memory_allocator.hpp`: basic memory allocator
- `utils/utils.hpp`: common functions to read and write files and handle strings
- `utils/data_utils.hpp`: functions to render data
- `utils/hash_mini.hpp`: hash functions used by Call of Duty

## Common DLL

The `tools/` directory contains the CLI utilities used by ACTS CLI. A tool is defined as:

```cpp
int my_tool(int argc, const char* argv[]) {
    // Require one tool-specific argument. argv[0] is the executable name,
    // argv[1] is the tool name, and tool-specific arguments start at argv[2].
    if (tool::NotEnoughParam(argc, 1)) {
        // BAD_USAGE requests the tool usage, for example: "acts my_tool [name]"
        return tool::BAD_USAGE;
    }
    LOG_INFO("hello {}", argv[2]);
    return tool::OK; // tool::OK, tool::BAD_USAGE, or tool::BASIC_ERROR
}

// tool name, category, params, description, handler
ADD_TOOL(my_tool, "dev", " [name]", "my custom tool", my_tool);
```

## Common UI DLL

The UI uses Qt 6 and an MDI area with widgets acting as UI tools. An option bar can be used to open
the widgets. The widgets are registered in the `widgets/` directory using this macro:

```cpp
// widget type, name, menu path (null for no menu option), file extensions, allowDupe,
// needsInitialization
ADD_UI_TOOL(MyToolWidget, "My Tool", "Dev/My Tool", nullptr, false, false);
```

To open a file, a widget needs to have a method with this signature:
```cpp
void LoadFile(const QString& path);
```

To persist the state of a widget (fields, checkboxes, ...), declare the values with `UI_CONFIG_VAL` (`config_ui.hpp`)
and link them to the widgets with `Bind`. The value is loaded from the config, the widget is updated when the value
changes and the config is saved when the widget is edited by the user:

```cpp
// name, path, defaultValue, description (supported types: bool, integers, floating points, QString)
UI_CONFIG_VAL(cfgUiMyToolPath, "ui.mytool.path", QString(""), "my tool path");
UI_CONFIG_VAL(cfgUiMyToolFlag, "ui.mytool.flag", true, "my tool flag");

cfgUiMyToolPath.Bind(pathEdit); // QLineEdit, QComboBox (QString), QCheckBox (bool), QSpinBox, QDoubleSpinBox
cfgUiMyToolFlag.Bind(flagCheck);
bool flag{ cfgUiMyToolFlag.Get() }; // or cfgUiMyToolFlag.Set(value)
```

Use the `ui.<tool>.<name>` paths, a path must always be declared with the same type. For dynamic values (for example
one entry per item of a list), use the config SDK (`acts_api/config.h`: `ActsAPIConfig_GetBool`,
`ActsAPIConfig_SetBool`, `ActsAPIConfig_SaveConfig`, ...) with a computed path, see `HashIndexWidget`.

## Tests

The unit tests use Catch2 and are compiled inside the common DLL, they are only built when the `BUILD_TESTS`
CMake option is on (the default presets use it, the `ci` presets don't). The sources are in
`src/core/acts/tests/` (the directory is removed from the sources when the option is off, so the test files
don't need any `#ifdef`), they are registered with `TEST_CASE` and run with the `test` tool, the parameters
after the tool name are the Catch2 ones:

```text
acts test                 # all the tests
acts test "[lib]"         # tests by tag ([lib], [gsc], [ast], [hook], [memapi], ...)
acts test --list-tests    # list the tests
```

- Name the test files `*_test.cpp`, the object files of a target can't share the same name as another source.
- Tag the test cases with the area (`[lib]`, `[gsc]`, ...) and the module (`[hook]`, `[ast]`, ...). Use
  `[!mayfail]` for a test of a known bug, and remove the tag when the bug is fixed.
- The asserts of Catch2 aren't thread safe, don't use them in callbacks called by other threads.
- Don't put a raw string literal containing quotes or backslashes inside a Catch2 macro (MSVC fails to
  stringify it), use a variable.
- The tests which need a process or a library use dedicated helpers built only with `BUILD_TESTS`:
  `src/dll/test-hook-dll` (hook tests) and `src/exe/test-memapi-exe` (memapi tests). The package script removes
  the `test-*` binaries, so keep this prefix for new helpers.

## Repository Rules

- Make source changes under `src/`, `include/`, `cmake/`, or `deps/` as appropriate.
- Do not manually edit generated files under `build/`.
- Do not commit build outputs, intermediate files, or generated Visual Studio project files.
- Prefer existing shared utilities over adding duplicate implementations.
- Keep changes focused on the requested feature or fix.

## Contribution Rules

The general rules are in `.github/CONTRIBUTING.md`, the change should be discussed in an issue before
working on it.

### Branch naming

Name the branches after the GitHub issue they resolve:

```text
GH-<issue number>-<short-description>
```

- `GH` is in upper case, the description is short, in English, in lower case and uses `-` between words.
- Examples: `GH-100-better-hash`, `GH-98-db-merge`, `GH-73-linux-support`.
- Use one branch per issue, don't mix unrelated changes.
- Create the branch from the branch you want to change (usually `main`).

### Commits

Commit messages are in English and use the form `<type>: <description>` or `<type>(<scope>): <description>`,
for example `feat: add cdb merge command` or `fix(gsc): ignore the string header`. The usual types are
`feat`, `fix`, `refactor`, `test`, `docs`, `ci`, `build` and `release`. Squash the intermediate commits if
necessary.

### Pull requests

- Target the branch the work branch was created from.
- Fill in `.github/PULL_REQUEST_TEMPLATE.md`, with the number of the resolved issue.
- Format the code and run the tests before opening it (see Validation).
- One pull request per element, don't fix or change multiple unlinked things.

## Validation

After making C++ changes:

1. Build the affected configuration.
2. Run the `check-format` target.
3. Run the tests related to the change (see the Tests section) with a `BUILD_TESTS` build.
## Documentation

The `docs/` directory contains the public documentation website (Jekyll, GitHub Pages, theme
`just-the-docs`). Pages are Markdown files with a front matter (`title`, `nav_order`, ...), the
entry point is `docs/index.md` and the build guide is `docs/dev/compile.md`. See `docs/AGENTS.md` for
the structure, the page conventions and how to preview the site.

When the build process changes, update the documentation in the same change. This includes:
CMake options and presets (`CMakeLists.txt`, `CMakePresets.json`), the required tools or
dependencies (vcpkg, submodules, Qt, compilers), the supported platforms, the `GPL_BUILD`
behavior, and the packaging scripts. Also update `docs/` when adding a user-facing feature or tool.

When an MCP tool (`ADD_MCP_TOOL`) is added, renamed or updated (arguments, behavior, returned value),
reference it in the documentation: update the page of its category in `docs/mcp/` (`common.md`,
`gsc.md`, ...), or add a page for a new category and link it from `docs/mcp/index.md`.
