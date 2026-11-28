# Overlay of the vcpkg x64-windows triplet (same as the default one, with the toolset pinned).
#
# The project is compiled with the v143 toolset (see CMakePresets.json), the libraries installed by vcpkg have to use the
# same one: a static library compiled with a newer toolset (v145) can reference STL helpers (__std_*) that are missing
# in the C++ runtime import library of the v143 toolset (link error LNK2019).
set(VCPKG_TARGET_ARCHITECTURE x64)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE dynamic)
set(VCPKG_PROVIDED_FORTRAN ON)
set(VCPKG_PLATFORM_TOOLSET v143)
