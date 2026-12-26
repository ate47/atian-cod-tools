# Modules of the common library, to only compile the parts you're working on.
#
#   cmake --preset linux -DACTS_MODULES="gsc;cw"
#
# ACTS_MODULES is "all" (default), "core" (no module) or a list of module names, the required modules are added
# automatically. The sources not owned by a module are always compiled.
#
#   acts_module(<name> SOURCES <regex>... [REQUIRES <module>...])
#
# The regexes match the start of a path relative to src/core/acts, the longest match gives the module of a file.

set(ACTS_MODULES "all" CACHE STRING "Modules to compile: all, core or a list of module names")

function(acts_module name)
    cmake_parse_arguments(MODULE "" "" "SOURCES;REQUIRES" ${ARGN})
    set_property(GLOBAL APPEND PROPERTY ACTS_MODULE_NAMES "${name}")
    set_property(GLOBAL PROPERTY "ACTS_MODULE_${name}_SOURCES" "${MODULE_SOURCES}")
    set_property(GLOBAL PROPERTY "ACTS_MODULE_${name}_REQUIRES" "${MODULE_REQUIRES}")
endfunction()

# remove from the list the sources of the modules which aren't enabled
function(acts_filter_modules sources_var)
    get_property(names GLOBAL PROPERTY ACTS_MODULE_NAMES)

    if(ACTS_MODULES STREQUAL "all")
        return()
    endif()

    set(pending ${ACTS_MODULES})
    list(REMOVE_ITEM pending "core")
    set(enabled "")
    while(pending)
        list(POP_FRONT pending name)
        if(NOT name IN_LIST names)
            message(FATAL_ERROR "Unknown ACTS module '${name}', available modules: ${names}")
        endif()
        if(NOT name IN_LIST enabled)
            list(APPEND enabled "${name}")
            get_property(requires GLOBAL PROPERTY "ACTS_MODULE_${name}_REQUIRES")
            list(APPEND pending ${requires})
        endif()
    endwhile()
    message(STATUS "ACTS modules: ${enabled}")

    set(result "")
    foreach(source IN LISTS ${sources_var})
        file(RELATIVE_PATH path "${CMAKE_SOURCE_DIR}/src/core/acts" "${source}")
        set(owner "")
        set(owner_length 0)
        foreach(name IN LISTS names)
            get_property(patterns GLOBAL PROPERTY "ACTS_MODULE_${name}_SOURCES")
            foreach(pattern IN LISTS patterns)
                if(path MATCHES "^(${pattern})")
                    string(LENGTH "${CMAKE_MATCH_0}" length)
                    if(length GREATER owner_length)
                        set(owner "${name}")
                        set(owner_length ${length})
                    endif()
                endif()
            endforeach()
        endforeach()
        if(owner STREQUAL "" OR owner IN_LIST enabled)
            list(APPEND result "${source}")
        endif()
    endforeach()
    set(${sources_var} "${result}" PARENT_SCOPE)
endfunction()

# the compiler and the decompiler are part of the base (the CLI uses the VM registry), they don't require any module
acts_module(gsc)
acts_module(gsc_obfuscator SOURCES "tools/gsc/obfuscator/" "tools/gsc/gsc_obfuscator" REQUIRES fastfile_common)
# the injector UI calls the games on Windows
acts_module(gsc_injector SOURCES "tools/gsc/injector/" "tools/gsc/gsc_injector" REQUIRES bo3 bo4 bo6 cw)
acts_module(fastfile_common SOURCES "tools/fastfile/")
acts_module(fastfile_linker SOURCES "tools/fastfile/linkers/" "tools/fastfile/compressors/"
    REQUIRES fastfile_common bo3 cw)
acts_module(fastfile_unlinker SOURCES "tools/fastfile/handlers/" "tools/fastfile/decompressors/"
    REQUIRES fastfile_common bo3 bo4 bo6 bo7 cw mw19 mw22 sp23)

acts_module(bo3 SOURCES "tools/bo3/")
acts_module(bo4 SOURCES "tools/bo4/" "mods/t8_")
acts_module(bo6 SOURCES "tools/bo6/")
acts_module(bo7 SOURCES "tools/bo7/")
acts_module(cw SOURCES "tools/cw/" "mods/t9_")
acts_module(mw19 SOURCES "tools/mw19/")
acts_module(mw22 SOURCES "tools/mw22/")
acts_module(sp23 SOURCES "tools/sp23/")
acts_module(cordycep SOURCES "tools/cordycep/" REQUIRES bo4 bo6 cw mw19 sp23)
