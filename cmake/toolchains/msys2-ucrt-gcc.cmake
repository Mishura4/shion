##############################
# MSYS2 UCRT64 GNU toolchain #
##############################

include("${CMAKE_CURRENT_LIST_DIR}/msys2-base.cmake")

set(MSYS_ENV_PATH "$ENV{MSYS_DIR}/ucrt64")
set(CMAKE_SYSROOT "${MSYS_ENV_PATH}")

list(APPEND CMAKE_PREFIX_PATH "${MSYS_ENV_PATH}")
list(APPEND CMAKE_PROGRAM_PATH "${MSYS_ENV_PATH}/bin")

set(CMAKE_C_COMPILER "gcc.exe")
set(CMAKE_CXX_COMPILER "g++.exe")
set(CMAKE_RC_COMPILER "windres.exe")

set(CMAKE_CXX_STANDARD_LIBRARY "libstdc++")

################
# Common Flags #
################

set(CMAKE_CXX_FLAGS_INIT
        ""
#        "-lstdc++exp -fmodules"
        CACHE
        INTERNAL "Default C++ compiler flags."
)
