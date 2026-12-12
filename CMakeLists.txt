cmake_minimum_required(VERSION 3.20)
project(AtianCodTools LANGUAGES CXX C)

# Define build options
option(CI_BUILD "CI build define" OFF)
option(GPL_BUILD "GPL build define" OFF)
option(PRERELEASE_BUILD "Prerelease build define" OFF)
option(STATIC_ACTS "acts-common is compiled as a static library" OFF)
option(ALL_PLATFORM_ACTS "Compile cross platform modules only" OFF)

if(NOT WIN32)
    # only the cross platform modules can be compiled outside Windows
    # the static dependencies are linked into the shared library
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
    # the executables find the shared libraries next to them once packaged
    set(CMAKE_BUILD_RPATH_USE_ORIGIN ON)
    set(ALL_PLATFORM_ACTS ON CACHE BOOL "Compile cross platform modules only" FORCE)
endif()
option(BUILD_TESTS "Build tests" OFF)


set(ALL_PLATFORM_SAFE_SCRIPTS
    ACTSLibrary.cmake
    ACTSSharedLibrary.cmake
    ACTSVM.cmake
    AtianCodTools.cmake
    AtianCodToolsCLI.cmake
    casclib.cmake
    hashlibrary.cmake
    hksc.cmake
    libps4debug.cmake
    libtomcrypt.cmake
    libtommath.cmake
    minizip.cmake
    mstch.cmake
    vcpkg-deps.cmake
    t89_generate_errors.cmake
)

# Read version information from the version file
file(STRINGS "${CMAKE_SOURCE_DIR}/release/version" _VER_LINES)
list(GET _VER_LINES 0 VERSION)
list(GET _VER_LINES 1 VERSION_ID)

set(ACTS_REPOSITORY "$ENV{ACTS_REPOSITORY}")
if(NOT ACTS_REPOSITORY)
    set(ACTS_REPOSITORY "ate47/atian-cod-tools")
endif()

set(RELEASE_VERSION_FILE "https://github.com/${ACTS_REPOSITORY}/releases/latest/download/version")
set(RELEASE_ZIP_FILE "https://github.com/${ACTS_REPOSITORY}/releases/latest/download/acts.zip")
set(RELEASE_PROJECT_URL "https://github.com/${ACTS_REPOSITORY}")
set(RELEASE_PROJECT "${ACTS_REPOSITORY}")


if(CI_BUILD)
    set(ACTSAVI_DEV "")
    set(ACTSAVI_LDEV "")
else()
    set(ACTSAVI_DEV "dev-")
    set(ACTSAVI_LDEV "L\"dev-\"")
endif()

if(GPL_BUILD)
    set(ACTSAVI_GPL "-gpl")
    set(ACTSAVI_LGPL "L\"-gpl\"")
else()
    set(ACTSAVI_GPL "")
    set(ACTSAVI_LGPL "")
endif()

if(PRERELEASE_BUILD)
    set(ACTSAVI_PRER "-pre")
    set(ACTSAVI_LPRER "L\"-pre\"")
else()
    set(ACTSAVI_PRER "")
    set(ACTSAVI_LPRER "")
endif()

set(ACTS_VERSION_STRING
    "${ACTSAVI_DEV}${VERSION}${ACTSAVI_GPL}${ACTSAVI_PRER}"
)

message(STATUS "Building data for acts ${ACTS_VERSION_STRING} (0x${VERSION_ID}) gpl:${GPL_BUILD} ci:${CI_BUILD}")

if(MSVC)
    set(ACTS_NOWARN /W0)
else()
    set(ACTS_NOWARN -w)
endif()

macro(configure_acts_file in out)
    message(STATUS "Configure file ${in} -> ${out}")
    configure_file(${in} ${out} ${ARGN})
endmacro()


# Generate version information
configure_acts_file(
    "${CMAKE_SOURCE_DIR}/cmake/updater_endpoint.hpp.in"
    "${CMAKE_SOURCE_DIR}/src/core/shared/core/updater_endpoint.hpp"
)
configure_acts_file(
    "${CMAKE_SOURCE_DIR}/cmake/actsinfo.hpp.in"
    "${CMAKE_SOURCE_DIR}/src/core/shared/core/actsinfo.hpp"
)
configure_acts_file(
    "${CMAKE_SOURCE_DIR}/cmake/version_info.h.in"
    "${CMAKE_SOURCE_DIR}/include/acts_api/version_info.h"
)
configure_acts_file(
    "${CMAKE_SOURCE_DIR}/cmake/xsk_version.hpp.in"
    "${CMAKE_SOURCE_DIR}/deps/gsc-tool/include/xsk/version.hpp"
)
# Generate acts data
configure_acts_file(
    "${CMAKE_SOURCE_DIR}/cmake/AtianCodTools.runsettings"
    "${CMAKE_BINARY_DIR}/AtianCodTools.runsettings"
    COPYONLY
)

set(EXCLUDED_FORMAT_FILE
    "${CMAKE_SOURCE_DIR}/src/core/shared/core/updater_endpoint.hpp"
    "${CMAKE_SOURCE_DIR}/src/core/shared/core/actsinfo.hpp"
    "${CMAKE_SOURCE_DIR}/include/acts_api/version_info.h"
)

# Load solution projects
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

macro(append_common_defs target)
    set(target_type "${ARGV1}")

    if ("${target_type}" STREQUAL "")
        set(target_type "CXX")
    endif()
    message(STATUS "Load common def ${target} (${target_type})")

    target_compile_definitions(${target} PRIVATE
        $<$<CONFIG:Debug>:DEBUG>
        $<$<CONFIG:Release>:NDEBUG>
        $<$<BOOL:${CI_BUILD}>:CI_BUILD>
        $<$<BOOL:${GPL_BUILD}>:GPL_BUILD>
        $<$<BOOL:${PRERELEASE_BUILD}>:PRERELEASE_BUILD>
    )
    set_target_properties(${target} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/build/bin"
        ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/build/bin"
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/build/bin"
        OBJECT_OUTPUT_DIRECTORY  "${CMAKE_SOURCE_DIR}/build/obj"
    )
    if ("${target_type}" STREQUAL "CXX")
        set_target_properties(${target} PROPERTIES
            CXX_STANDARD 20
            CXX_STANDARD_REQUIRED ON
        )
        if (MSVC)
            target_compile_options(${target} PRIVATE "/source-charset:windows-1252" /Zi)
            target_link_options(${target} PRIVATE /DEBUG)
        else()
            # the sources bytes are passed unchanged (same as /source-charset:windows-1252 with the default execution charset)
            target_compile_options(${target} PRIVATE -fPIC)
        endif()
    elseif ("${target_type}" STREQUAL "QT")
        set_target_properties(${target} PROPERTIES
            CXX_STANDARD 20
            CXX_STANDARD_REQUIRED ON
        )
        qt_import_plugins("${target_type}")
        if (MSVC)
            target_compile_options(${target} PRIVATE /Zi)
            target_link_options(${target} PRIVATE /DEBUG)
        endif()
    elseif("${target_type}" STREQUAL "C")
        set_target_properties(${target} PROPERTIES 
            LINKER_LANGUAGE C
        )
        if (MSVC)
            target_compile_options(${target} PRIVATE /Zi)
            target_link_options(${target} PRIVATE /DEBUG)
        endif()
    endif()

endmacro()

macro(install_common_defs target nsp)
    message(STATUS "Install common def ${nsp}${target}")
    install(
        TARGETS "${target}"
        EXPORT "${target}Targets"
        RUNTIME DESTINATION bin
        LIBRARY DESTINATION lib
        ARCHIVE DESTINATION lib
    )

    install(
        EXPORT "${target}Targets"
        FILE "${target}Targets.cmake"
        NAMESPACE ${nsp}
        DESTINATION "lib/cmake/${target}"
    )

    install(
        FILES "${CMAKE_SOURCE_DIR}/cmake/install/${target}Config.cmake"
        DESTINATION "lib/cmake/${target}"
    )
endmacro()



macro(load_dir_recurse id)
    file(GLOB DEP_SCRIPTS "${CMAKE_SOURCE_DIR}/cmake/${id}/*.cmake")

    foreach(script ${DEP_SCRIPTS})
        if(ALL_PLATFORM_ACTS)
            get_filename_component(script_name "${script}" NAME)

            if(NOT script_name IN_LIST ALL_PLATFORM_SAFE_SCRIPTS)
                message(STATUS "Skipping ${script} (not all platform)")
                continue()
            endif()
        endif()

        message(STATUS "Loading ${script}")
        include(${script})
    endforeach()
endmacro()

macro(add_format_excluded path)
    list(APPEND EXCLUDED_FORMAT_FILE "${path}")
endmacro()

load_dir_recurse(deps)
if (GPL_BUILD)
    load_dir_recurse(deps-gpl)
endif()
load_dir_recurse(tools)
load_dir_recurse(core)

if (NOT STATIC_ACTS)
    # we do link the dll/exe only if the lib is not included
    load_dir_recurse(dll)
    load_dir_recurse(exe)
endif()

include(cmake/format.cmake)