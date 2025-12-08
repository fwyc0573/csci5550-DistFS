# FindFuse2.cmake - Locate FUSE 2.x library
#
# Sets:
#   FUSE_INCLUDE_DIR - Header location
#   FUSE_LIBRARIES   - Libraries to link
#   FUSE_FOUND       - True if found

# Lab environment FUSE path (fallback)
set(FUSE_ROOT /home/csci5550/fuse-2.9.2)

if (FUSE_INCLUDE_DIR)
    set(FUSE_FIND_QUIETLY TRUE)
endif()

# Find header - prefer system paths, fallback to lab environment
find_path(FUSE_INCLUDE_DIR
    NAMES fuse.h
    HINTS
        /usr/include/fuse
        /usr/include
        /usr/local/include/fuse
        /usr/local/include
        ${FUSE_ROOT}/include
    PATH_SUFFIXES fuse
)

# Find library - prefer system paths, fallback to lab environment
find_library(FUSE_LIBRARIES
    NAMES fuse
    HINTS
        /usr/lib/x86_64-linux-gnu
        /usr/lib
        /usr/local/lib
        ${FUSE_ROOT}/lib
)

message(STATUS "FUSE include: ${FUSE_INCLUDE_DIR}")
message(STATUS "FUSE library: ${FUSE_LIBRARIES}")

include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(Fuse2 DEFAULT_MSG
    FUSE_INCLUDE_DIR FUSE_LIBRARIES)

mark_as_advanced(FUSE_INCLUDE_DIR FUSE_LIBRARIES)

