#Authors: Hongzhi Chen, Yunjian Zhao


include_directories(${PROJECT_SOURCE_DIR})

add_library(util-objs OBJECT log.c)
add_library(myfs-util STATIC $<TARGET_OBJECTS:util-objs>)
