##############################
# MSYS2 LLVM Clang toolchain #
##############################

include("${CMAKE_CURRENT_LIST_DIR}/msys2-base.cmake")

set(MSYS_ENV_PATH "$ENV{MSYS_DIR}/ucrt64")
set(CMAKE_SYSROOT "${MSYS_ENV_PATH}")

list(APPEND CMAKE_PREFIX_PATH "${MSYS_ENV_PATH}")
list(APPEND CMAKE_PROGRAM_PATH "${MSYS_ENV_PATH}/bin")

set(CMAKE_C_COMPILER clang)
set(CMAKE_CXX_COMPILER clang++)
set(CMAKE_RC_COMPILER windres)

################
# Common Flags #
################

set(CMAKE_C_FLAGS_INIT
        "-static"
        CACHE
        INTERNAL "Default C compiler flags.")
set(CMAKE_CXX_FLAGS_INIT
        "-static -freflection"
        CACHE
        INTERNAL "Default C++ compiler flags.")
