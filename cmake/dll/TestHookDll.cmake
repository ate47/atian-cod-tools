# TestHookDll, the DLL used by the hook tests (src/core/acts/tests/hook), only built with BUILD_TESTS
if (BUILD_TESTS)
    file(GLOB_RECURSE TEST_HOOK_DLL_SOURCES
        CONFIGURE_DEPENDS
        "${CMAKE_SOURCE_DIR}/src/dll/test-hook-dll/*.hpp"
        "${CMAKE_SOURCE_DIR}/src/dll/test-hook-dll/*.h"
        "${CMAKE_SOURCE_DIR}/src/dll/test-hook-dll/*.cpp"
    )
    add_library(TestHookDll SHARED)
    target_sources(TestHookDll PRIVATE ${TEST_HOOK_DLL_SOURCES})
    source_group(
        TREE "${CMAKE_SOURCE_DIR}/src/dll/test-hook-dll"
        FILES ${TEST_HOOK_DLL_SOURCES}
    )
    set_target_properties(TestHookDll PROPERTIES
        OUTPUT_NAME "test-hook-dll"
        FOLDER "Tests"
    )
    append_common_defs(TestHookDll)

    # the tests load the DLL from the directory of the executable
    if (TARGET AtianCodTools)
        add_dependencies(AtianCodTools TestHookDll)
    endif()
endif()
