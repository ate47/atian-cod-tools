# TestMemapiExe, the process used by the memapi tests (src/core/acts/tests/memapi), only built with BUILD_TESTS
if (BUILD_TESTS)
    file(GLOB_RECURSE TEST_MEMAPI_EXE_SOURCES
        CONFIGURE_DEPENDS
        "${CMAKE_SOURCE_DIR}/src/exe/test-memapi-exe/*.hpp"
        "${CMAKE_SOURCE_DIR}/src/exe/test-memapi-exe/*.h"
        "${CMAKE_SOURCE_DIR}/src/exe/test-memapi-exe/*.cpp"
    )
    add_executable(TestMemapiExe ${TEST_MEMAPI_EXE_SOURCES})
    source_group(
        TREE "${CMAKE_SOURCE_DIR}/src/exe/test-memapi-exe"
        FILES ${TEST_MEMAPI_EXE_SOURCES}
    )
    set_target_properties(TestMemapiExe PROPERTIES
        OUTPUT_NAME "test-memapi-exe"
        FOLDER "Tests"
    )
    append_common_defs(TestMemapiExe)

    # the tests start the executable from the directory of the acts executable
    if (TARGET AtianCodTools)
        add_dependencies(AtianCodTools TestMemapiExe)
    endif()
endif()
