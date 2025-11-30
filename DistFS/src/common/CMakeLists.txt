# Common utilities library

include_directories(${PROJECT_SOURCE_DIR}/include)

add_library(dfs_common_objs OBJECT dfs_logger.c)
add_library(dfs_common STATIC $<TARGET_OBJECTS:dfs_common_objs>)

