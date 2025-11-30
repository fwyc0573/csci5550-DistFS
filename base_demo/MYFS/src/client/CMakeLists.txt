#Authors: Hongzhi Chen, Yunjian Zhao

include_directories(${PROJECT_SOURCE_DIR})

add_executable(myfs-client client.cpp)
add_executable(read read.cpp)
target_link_libraries(myfs-client ${FUSE_LIBRARIES} myfs-util)