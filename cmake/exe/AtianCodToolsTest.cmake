# AtianCodToolsTest
if (BUILD_TESTS)
    create_bootstrap_exe(AtianCodToolsTest "test-acts" "test" "common")
    target_compile_definitions(AtianCodToolsTest PRIVATE ACTS_BOOTSTRAP_TOOL_NO_TITLE ACTS_BOOTSTRAP_TOOL_DEBUG_DATA)
endif()