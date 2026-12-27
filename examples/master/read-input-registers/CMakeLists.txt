cmake_minimum_required(VERSION 3.16)

# 
project(read-input-registers)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# set(CMAKE_VERBOSE_MAKEFILE ON)

find_package(modbuspp CONFIG REQUIRED)

add_executable(${PROJECT_NAME} main.cpp)
target_link_libraries(${PROJECT_NAME} PUBLIC modbuspp::modbuspp)

install(TARGETS ${PROJECT_NAME} DESTINATION bin)
