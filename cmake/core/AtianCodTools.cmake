# AtianCodTools
file(GLOB_RECURSE ACTS_SOURCES
    CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/src/core/acts/*.cpp"
    "${CMAKE_SOURCE_DIR}/src/core/acts/*.h"
    "${CMAKE_SOURCE_DIR}/src/core/acts/*.hpp"
)
if (NOT WIN32)
    # needs OpenCL, imgui and glfw
    list(FILTER ACTS_SOURCES EXCLUDE REGEX ".*/src/core/acts/tools/(nui/.*|tools_nui\\..*|hashes/hash_gpu\\.cpp)")
    # tools using a game process (memapi is Windows only), ImGui or the Windows UI
    list(FILTER ACTS_SOURCES EXCLUDE REGEX ".*/src/core/acts/tools/(cordycep|ps4)/.*|cw/(poolt9|pool_cod2020)\\.cpp")
    list(FILTER ACTS_SOURCES EXCLUDE REGEX ".*/src/core/acts/tools/(bo3/(bo3|bo3_gsc)|bo4/(vm_debug|bo4_dvars|lui|weapons|ps4dumpscript|exe_mapper_bo4)|console_ui|tools_ui)\\.cpp")
endif()
if (NOT WIN32)
    # these tests need the Windows helpers (test-hook-dll, test-memapi-exe)
    list(FILTER ACTS_SOURCES EXCLUDE REGEX ".*/src/core/acts/tests/(hook|memapi)/.*")
endif()
if (NOT BUILD_TESTS)
    # the tests are only compiled with BUILD_TESTS
    list(FILTER ACTS_SOURCES EXCLUDE REGEX ".*/src/core/acts/tests/.*")
endif()
include("${CMAKE_SOURCE_DIR}/cmake/modules.cmake")
acts_filter_modules(ACTS_SOURCES)
file(GLOB_RECURSE ACTS_INCLUDE_SOURCES
    "${CMAKE_SOURCE_DIR}/include/*.h"
    "${CMAKE_SOURCE_DIR}/include/*.hpp"
)
file(GLOB ACTS_ROOT_SOURCES
    "${CMAKE_SOURCE_DIR}/*.md"
    "${CMAKE_SOURCE_DIR}/CMakeLists.txt"
    "${CMAKE_SOURCE_DIR}/.gitignore"
)
file(GLOB_RECURSE ACTS_ROOT_SOURCES_REC
    "${CMAKE_SOURCE_DIR}/.github/**"
    "${CMAKE_SOURCE_DIR}/cmake/**"
)
message(STATUS "ACTS marker globs done")
if(STATIC_ACTS)
    add_library(AtianCodTools STATIC)
    set_target_properties(AtianCodTools PROPERTIES
        OUTPUT_NAME "acts-common-static"
        FOLDER "Core"
    )
else()
    add_library(AtianCodTools SHARED)
    set_target_properties(AtianCodTools PROPERTIES
        OUTPUT_NAME "acts-common"
        FOLDER "Core"
    )
endif()

message(STATUS "ACTS marker add_library done")
target_sources(AtianCodTools PRIVATE ${ACTS_SOURCES} ${ACTS_INCLUDE_SOURCES} ${ACTS_ROOT_SOURCES} ${ACTS_ROOT_SOURCES_REC})
message(STATUS "ACTS marker target_sources done")
source_group(
    TREE "${CMAKE_SOURCE_DIR}/src/core/acts"
    PREFIX acts
    FILES ${ACTS_SOURCES}
)
message(STATUS "ACTS marker source_group acts done")
source_group(
    TREE "${CMAKE_SOURCE_DIR}/include"
    PREFIX include
    FILES ${ACTS_INCLUDE_SOURCES}
)
message(STATUS "ACTS marker source_group include done")
source_group(
    TREE "${CMAKE_SOURCE_DIR}"
    PREFIX "root"
    FILES ${ACTS_ROOT_SOURCES} ${ACTS_ROOT_SOURCES_REC}
)
message(STATUS "ACTS marker source_group root done")
target_precompile_headers(AtianCodTools PRIVATE "${CMAKE_SOURCE_DIR}/src/core/acts/includes.hpp")
message(STATUS "ACTS marker pch done")
append_common_defs(AtianCodTools)

add_custom_target(AtianCodToolsCopyConfig ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory 
        ${CMAKE_SOURCE_DIR}/config/data
        $<TARGET_FILE_DIR:AtianCodTools>/data
    COMMENT "Copy config data to $<TARGET_FILE_DIR:AtianCodTools>..."
)

set_target_properties(AtianCodToolsCopyConfig PROPERTIES
    FOLDER "Core"
)

target_include_directories(AtianCodTools PRIVATE
    "${CMAKE_SOURCE_DIR}/src/core/acts"
    "${CMAKE_SOURCE_DIR}/src/core/shared"
    "${CMAKE_SOURCE_DIR}/src/core/lib"
    "${CMAKE_SOURCE_DIR}/src/core/vm"
    "${CMAKE_SOURCE_DIR}/deps/zlib/contrib/minizip"
    "${CMAKE_SOURCE_DIR}/deps/ps4debug/libdebug/cpp/include/"
    "${CMAKE_SOURCE_DIR}/deps/ps4debug/kdebugger/include/"
    "${CMAKE_SOURCE_DIR}/deps/ps4debug/ps4-ksdk/include/"
    "${CMAKE_SOURCE_DIR}/deps/curl/include/"
    "${CMAKE_SOURCE_DIR}/deps/casclib/src/"
    "${CMAKE_SOURCE_DIR}/deps/salsa20/Source/"
    "${CMAKE_SOURCE_DIR}/deps/dbflib/src/lib/"
    "${CMAKE_SOURCE_DIR}/deps/json-rpc-cxx/include/"
    "${CMAKE_SOURCE_DIR}/deps/rapidcsv/src/"
    "${CMAKE_SOURCE_DIR}/deps/hw_break/HwBpLib/inc/"
    "${CMAKE_SOURCE_DIR}/deps/thread-pool/include/"
    "${CMAKE_SOURCE_DIR}/deps/stb/"
    "${CMAKE_SOURCE_DIR}/deps/miniz-cpp/"
    "${CMAKE_SOURCE_DIR}/deps/hash-library/"
    "${CMAKE_SOURCE_DIR}/deps/hksc/etc/"
    "${CMAKE_SOURCE_DIR}/deps/hksc/src/"
    "${CMAKE_SOURCE_DIR}/deps/crc_cpp/include/"
    "${CMAKE_SOURCE_DIR}/deps/libtomcrypt/src/headers/"
    "${CMAKE_SOURCE_DIR}/deps/mstch/include"
    "${CMAKE_SOURCE_DIR}/include"
)

target_link_libraries(AtianCodTools PRIVATE
    antlr4-runtime
    ACTSSharedLibrary
    ACTSLibrary
    ACTSVM
    zlib
    minizip
    libps4debug
    asmjit::asmjit
    casclib
    lz4
    zstd
    $<$<BOOL:${WIN32}>:detours>
    $<IF:$<BOOL:${WIN32}>,libcurl,CURL::libcurl>
    $<$<BOOL:${WIN32}>:glfw>
    $<$<BOOL:${WIN32}>:OpenGL32>
    $<$<BOOL:${WIN32}>:GLU32>
    $<$<BOOL:${WIN32}>:imgui>
    $<$<BOOL:${WIN32}>:Crypt32.lib>
    hashlibrary
    xxhash
    hksc
    libtomcrypt
    mstch
    magic_enum::magic_enum
    nlohmann_json::nlohmann_json
    libuv::uv
    llhttp::llhttp_static
    RapidJSON
    tomlplusplus::tomlplusplus
    $<$<BOOL:${WIN32}>:OpenCL::OpenCL>
)

add_dependencies(AtianCodTools
    AtianCodToolsCopyConfig
    ACTSSharedLibrary
    ACTSLibrary
    ACTSVM
    minizip
    libps4debug
    casclib
    hashlibrary
    xxhash
    hksc
    libtomcrypt
)
target_compile_definitions(AtianCodTools PRIVATE 
    ANTLR4CPP_STATIC
    CASCLIB_NO_AUTO_LINK_LIBRARY
    ACTS_COMMON_DLL
    LTM_DESC
)

if (BUILD_TESTS)
    # catch2 without main, the tests are run with the 'test' tool
    target_link_libraries(AtianCodTools PRIVATE Catch2::Catch2)
endif()

if (GPL_BUILD)
    target_link_libraries(AtianCodTools PRIVATE
        xsk-arc
        xsk-gsc
    )
    add_dependencies(AtianCodTools
        xsk-arc
        xsk-gsc
    )
    target_include_directories(AtianCodTools PRIVATE
        "${CMAKE_SOURCE_DIR}/deps/gsc-tool/include"
    )
endif()

install(
    DIRECTORY ${CMAKE_SOURCE_DIR}/include/
    DESTINATION include
)
target_include_directories(AtianCodTools
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)
install_common_defs(AtianCodTools ACTS::)
if(NOT MSVC)
    # miniz-cpp (submodule) uses std::uint64_t for a callback taking an unsigned long long, same ABI
    set_source_files_properties(
        "${CMAKE_SOURCE_DIR}/src/core/acts/tools/unzip.cpp"
        "${CMAKE_SOURCE_DIR}/src/core/acts/tools/bo3/bo3_gsc.cpp"
        "${CMAKE_SOURCE_DIR}/src/core/acts/tools/gsc/gsc_decompiler.cpp"
        "${CMAKE_SOURCE_DIR}/src/core/acts/tools/gsc/gsc.cpp"
        "${CMAKE_SOURCE_DIR}/src/core/acts/tools/hashes/hash_index.cpp"
        PROPERTIES COMPILE_OPTIONS "-fpermissive"
    )
endif()
