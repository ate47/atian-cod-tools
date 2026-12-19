# vcpkg triplet used by the default presets: the libraries are linked statically (acts-common.dll doesn't need any
# third party DLL), except OpenCL which stays dynamic. The CRT stays dynamic (VC++ redistributable), so the heap is
# shared with the host process. Qt isn't installed by vcpkg, it stays dynamic.
#
# The toolset is pinned like in the x64-windows overlay, see x64-windows.cmake.
set(VCPKG_TARGET_ARCHITECTURE x64)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE static)
set(VCPKG_PROVIDED_FORTRAN ON)
set(VCPKG_PLATFORM_TOOLSET v143)

if(PORT STREQUAL "opencl")
    set(VCPKG_LIBRARY_LINKAGE dynamic)
endif()
