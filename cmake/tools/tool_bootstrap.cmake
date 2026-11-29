# add a target to create a bootstrap exe
# target: target to create
# output: output name
# tool:   tool to bootstrap
# res:    resource configuration
macro(create_bootstrap_exe target output tool res)
    message(STATUS "Create bootstrap target ${target} for tool '${tool}' (res=${res}) -> ${output}")
    
    file(GLOB_RECURSE ACTS_BOOTSTRAP_SOURCES
        "${CMAKE_SOURCE_DIR}/resources/${res}/*"
        "${CMAKE_SOURCE_DIR}/src/exe/tool-bootstrap/*.hpp"
        "${CMAKE_SOURCE_DIR}/src/exe/tool-bootstrap/*.h"
        "${CMAKE_SOURCE_DIR}/src/exe/tool-bootstrap/*.cpp"
    )

    add_executable(${target} ${ACTS_BOOTSTRAP_SOURCES})
    source_group(
        TREE "${CMAKE_SOURCE_DIR}"
        FILES ${ACTS_BOOTSTRAP_SOURCES}
    )
    set_target_properties(${target} PROPERTIES
        OUTPUT_NAME ${output}
        FOLDER "Executables"
    )

    target_include_directories(${target} PRIVATE
        "${CMAKE_SOURCE_DIR}/src/exe/tool-bootstrap"
        "${CMAKE_SOURCE_DIR}/include"
    )

    target_link_libraries(${target} PRIVATE AtianCodTools)
    add_dependencies(${target} AtianCodTools)
    append_common_defs(${target})

    target_compile_definitions(${target} PRIVATE
        ACTS_BOOTSTRAP_TOOL="${tool}"
    )
endmacro()
