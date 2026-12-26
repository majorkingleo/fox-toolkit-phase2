# Toolchain file for cross-compiling FOXTerm to Windows with MinGW-w64.
#
# The sysroot layout differs between distributions: Fedora installs the MinGW
# headers and libraries under /usr/x86_64-w64-mingw32/sys-root/mingw/, while
# Arch/Ubuntu use /usr/x86_64-w64-mingw32/.  Both are detected here;
# MINGW_SYSROOT overrides the guess.
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

set(MINGW_TOOLCHAIN_PREFIX "x86_64-w64-mingw32" CACHE STRING "Cross compiler prefix")
set(CMAKE_C_COMPILER   "${MINGW_TOOLCHAIN_PREFIX}-gcc")
set(CMAKE_CXX_COMPILER "${MINGW_TOOLCHAIN_PREFIX}-g++")
set(CMAKE_RC_COMPILER  "${MINGW_TOOLCHAIN_PREFIX}-windres")
set(CMAKE_AR           "${MINGW_TOOLCHAIN_PREFIX}-ar")
set(CMAKE_RANLIB       "${MINGW_TOOLCHAIN_PREFIX}-ranlib")
set(CMAKE_STRIP        "${MINGW_TOOLCHAIN_PREFIX}-strip")

if(NOT MINGW_SYSROOT)
  set(MINGW_SYSROOT "/usr/${MINGW_TOOLCHAIN_PREFIX}" CACHE PATH "MinGW sysroot")
  if(EXISTS "/usr/${MINGW_TOOLCHAIN_PREFIX}/sys-root/mingw")
    set(MINGW_SYSROOT "/usr/${MINGW_TOOLCHAIN_PREFIX}/sys-root/mingw"
        CACHE PATH "MinGW sysroot" FORCE)
  endif()
endif()

set(CMAKE_FIND_ROOT_PATH "${MINGW_SYSROOT}")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
set(CMAKE_CROSSCOMPILING_EMULATOR "")

# FOX's fxpty_win32.cpp uses the pseudo-console API, which mingw-w64 declares
# only at NTDDI_VERSION >= 0x0A000006 (Windows 10).
set(CMAKE_CXX_FLAGS_INIT "-DNTDDI_VERSION=0x0A000006")
set(CMAKE_C_FLAGS_INIT "-DNTDDI_VERSION=0x0A000006")
