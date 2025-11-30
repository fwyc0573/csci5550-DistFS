cmake_minimum_required(VERSION 3.11.0)
project(DistFS)

# Output binaries to release folder
set(EXECUTABLE_OUTPUT_PATH ${PROJECT_SOURCE_DIR}/release/)

# C++ and C flags
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++17 -O3 -D_FILE_OFFSET_BITS=64")
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -fPIC -D_FILE_OFFSET_BITS=64")

# Custom CMake modules path
set(CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake" ${CMAKE_MODULE_PATH})

# Find FUSE library
find_package(Fuse2 REQUIRED)

# Include paths (after finding FUSE)
include_directories(
    ${PROJECT_SOURCE_DIR}/include
    ${FUSE_INCLUDE_DIR}
)

# Add subdirectories
add_subdirectory(src/common)
add_subdirectory(src/fuse_client)
add_subdirectory(src/storage_node)

