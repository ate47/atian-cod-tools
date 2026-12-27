---
title: dev.lib.getting-started.title
layout: default
parent: dev.lib.index.title
grand_parent: dev.index.title
nav_order: 1
---

# {% t dev.lib.getting-started.title %} {#getting-started}
{: .no_toc }

1. TOC
{:toc}

## {% t dev.lib.getting-started.include-the-headers %} {#include-the-headers}

{% t dev.lib.getting-started.include-the-headers.1 %}

```c
#include <acts_api/version.h>
#include <acts_api/hash.h>
```

{% t dev.lib.getting-started.include-the-headers.2 %}

## {% t dev.lib.getting-started.link-the-library %} {#link-the-library}

### {% t dev.lib.getting-started.windows %} {#windows}

{% t dev.lib.getting-started.windows.1 %}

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

{% t dev.lib.getting-started.windows.2 %}

### {% t dev.lib.getting-started.linux %} {#linux}

{% t dev.lib.getting-started.linux.1 %}

```cmake
add_executable(myapp main.c)
target_include_directories(myapp PRIVATE "${ACTS_DIR}/include")
target_link_libraries(myapp PRIVATE "${ACTS_DIR}/bin/acts-common.so")
set_target_properties(myapp PROPERTIES BUILD_RPATH "${ACTS_DIR}/bin")
```

### {% t dev.lib.getting-started.static-library %} {#static-library}

{% t dev.lib.getting-started.static-library.1 %}

## {% t dev.lib.getting-started.check-the-version %} {#check-the-version}

{% t dev.lib.getting-started.check-the-version.1 %}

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

## {% t dev.lib.getting-started.status-messages-and-handles %} {#status-messages-and-handles}

{% t dev.lib.getting-started.status-messages-and-handles.1 %}

## {% t dev.lib.getting-started.examples %} {#examples}

{% t dev.lib.getting-started.examples.1 %}

{% t dev.lib.getting-started.examples.2 %}

{% t dev.lib.getting-started.examples.3 %}
