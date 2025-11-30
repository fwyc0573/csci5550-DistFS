# FUSE client build configuration

include_directories(${PROJECT_SOURCE_DIR}/include)

add_executable(distfs-fuse dfs_fuse_main.cpp)
target_link_libraries(distfs-fuse ${FUSE_LIBRARIES} dfs_common)

