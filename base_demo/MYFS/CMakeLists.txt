cmake_minimum_required(VERSION 3.11.0)
project(myfs)

include_directories(${PROJECT_SOURCE_DIR} ${FUSE_INCLUDE_DIR} ${PROJECT_SOURCE_DIR}/src/utils/)

set(EXECUTABLE_OUTPUT_PATH ${PROJECT_SOURCE_DIR}/release/)

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++17 -O3 -D_FILE_OFFSET_BITS=64")
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -fPIC -D_FILE_OFFSET_BITS=64")

set(CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake/Modules" ${CMAKE_MODULE_PATH})

find_package(FUSE REQUIRED)

add_subdirectory(src/utils)
add_subdirectory(src/client)
add_subdirectory(src/server)

