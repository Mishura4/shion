##############################
#    MSYS2 toolchain base    #
##############################

set(CMAKE_SYSTEM_NAME Windows)
find_package(Msys REQUIRED)

if ("$ENV{MSYS_DIR}" STREQUAL "")
	message(FATAL_ERROR "MSYS2 not found. Please ensure MSYS2 is installed.")
endif ()
