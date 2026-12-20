cmake_minimum_required(VERSION 3.20)
project(mathanim_downstream LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(mathanim REQUIRED)

# 形态 A：静态库
add_executable(down_static main.cpp)
target_link_libraries(down_static PRIVATE mathanim::mathanim_static)

# 形态 B：动态库
add_executable(down_shared main.cpp)
target_link_libraries(down_shared PRIVATE mathanim::mathanim_shared)
