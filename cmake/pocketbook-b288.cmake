# CMake toolchain file for the PocketBook B288 platform (Touch HD 3 / 632).
# Usage: cmake -DCMAKE_TOOLCHAIN_FILE=cmake/pocketbook-b288.cmake -DPB_SDK=/path/to/SDK-B288 ..
# PB_SDK may also be given through the environment.

if(NOT PB_SDK)
  if(DEFINED ENV{PB_SDK})
    set(PB_SDK "$ENV{PB_SDK}")
  else()
    set(PB_SDK "$ENV{HOME}/pocketbook-sdk/sdk-6.5/SDK-B288")
  endif()
endif()
set(PB_SDK "${PB_SDK}" CACHE PATH "Path to the PocketBook SDK-B288 folder")
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES PB_SDK)

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR armv7a)

set(PB_TRIPLET arm-obreey-linux-gnueabi)
set(PB_SYSROOT "${PB_SDK}/usr/${PB_TRIPLET}/sysroot")

# The SDK's own compiler (clang). Its host binary needs libtinfo5, so the
# device build runs inside the container from docker/Containerfile.
set(CMAKE_C_COMPILER   "${PB_SDK}/usr/bin/${PB_TRIPLET}-clang")
set(CMAKE_CXX_COMPILER "${PB_SDK}/usr/bin/${PB_TRIPLET}-clang++")
set(CMAKE_STRIP        "${PB_SDK}/usr/bin/${PB_TRIPLET}-strip")
set(CMAKE_SYSROOT "${PB_SYSROOT}")

set(PB_ARCH_FLAGS "-march=armv7-a -mtune=cortex-a8 -mfpu=neon -mfloat-abi=softfp -fsigned-char")
set(CMAKE_C_FLAGS_INIT   "${PB_ARCH_FLAGS}")
set(CMAKE_CXX_FLAGS_INIT "${PB_ARCH_FLAGS}")

set(CMAKE_FIND_ROOT_PATH "${PB_SYSROOT}")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

set(PB_DEVICE ON)
