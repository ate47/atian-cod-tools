---
title: Getting started
layout: default
parent: Library
grand_parent: Developer
nav_order: 1
---

# Getting started
{: .no_toc }

1. TOC
{:toc}

## Include the headers

Add the `include` directory of the package to the include paths and include the headers you need with the
`acts_api/` prefix:

```c
#include <acts_api/version.h>
#include <acts_api/hash.h>
```

Every header includes `api.h`, which defines the status codes, the handles and the export macros.
Don't include `internal.h` and `internal_ui.h`, they are used by the ACTS executables and aren't ABI safe.

## Link the library

### Windows

Link with `lib/acts-common.lib` and put `bin/acts-common.dll` (and the files it needs) next to your
executable. With CMake:

```cmake
set(ACTS_DIR "C:/path/to/acts")

add_executable(myapp main.c)
target_include_directories(myapp PRIVATE "${ACTS_DIR}/include")
target_link_libraries(myapp PRIVATE "${ACTS_DIR}/lib/acts-common.lib")

# copy the binaries next to the executable
add_custom_command(TARGET myapp POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${ACTS_DIR}/bin" "$<TARGET_FILE_DIR:myapp>"
)
```

Use `lib/acts-common-ui.lib` for the UI library, only if you use the UI API (`api_ui.h`).

### Linux

The package has no `lib/` directory, link directly with the shared object of `bin/`:

```cmake
add_executable(myapp main.c)
target_include_directories(myapp PRIVATE "${ACTS_DIR}/include")
target_link_libraries(myapp PRIVATE "${ACTS_DIR}/bin/acts-common.so")
set_target_properties(myapp PROPERTIES BUILD_RPATH "${ACTS_DIR}/bin")
```

### Static library

When ACTS is built with the `STATIC_ACTS` CMake option (see [Build from source]({% link dev/compile.md %})),
define `ACTS_COMMON_STATIC` before including the headers, otherwise they declare the functions as imported
from the DLL.

## Check the version

The headers and the library have to come from the same build, the API isn't stable between the builds.
Always validate the version before using the other functions:

```c
#include <stdio.h>
#include <acts_api/version.h>

int main(int argc, const char* argv[]) {
    printf("ACTS %s\n", ActsAPIVersion_GetVersion());

    // compare the version of the headers with the version of the linked library
    if (ACTS_NOT_OK(ActsAPIVersion_ValidateVersion())) {
        fprintf(stderr, "%s\n", ActsGetAPILastMessage());
        return 1; // do not use the library after a version mismatch
    }
    return 0;
}
```

## Status, messages and handles

- The functions returning an `ActsStatus` return `ACTS_STATUS_OK` on success. Use `ACTS_OK(status)` and
  `ACTS_NOT_OK(status)` to test it.
- When a function fails, `ActsGetAPILastMessage()` returns the error message of the current thread.
- Objects (GSC VM, compiler context, server, ...) are `ActsHandle`. A handle returned as
  `INVALID_ACTS_HANDLE_VALUE` is an error, test it with `IS_ACTS_HANDLE_VALID(handle)`, and release it with
  `ActsAPICloseHandle(handle)`.

## Examples

The `examples` directory of the package contains a small program for several modules, each file starts
by validating the version:

| File | Content |
|------|---------|
| `api.c` | Version information and version check |
| `logs.c` | Logging and log levels |
| `config.c` | Configuration values |
| `hash.c` | Hash functions and hash index |
| `gsc_compiler.c` | GSC compiler |
| `main.c` | Calls all the examples |

The sources are available in the
[repository](https://github.com/ate47/atian-cod-tools/tree/main/examples).
