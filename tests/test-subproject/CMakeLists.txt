# Project of a user of libmodbuspp, which includes its sources
cmake_minimum_required(VERSION 3.16)
project(test-subproject VERSION 9.8.7 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Windows looks for the DLL in the directory of the program
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin")

# Names that libmodbuspp also uses: they must not collide
add_custom_target(uninstall)
add_custom_target(doc)
file(WRITE "${PROJECT_BINARY_DIR}/version.h" "#define USER_VERSION_H 1\n")
file(WRITE "${PROJECT_BINARY_DIR}/config.h" "#define USER_CONFIG_H 1\n")

# EXCLUDE_FROM_ALL: only builds what the programs use, and installs nothing
add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../.." modbuspp EXCLUDE_FROM_ALL)

enable_testing()
foreach(lib modbuspp modbuspp-static)
  add_executable(use-${lib} main.cpp)
  target_include_directories(use-${lib} PRIVATE "${PROJECT_BINARY_DIR}")
  target_link_libraries(use-${lib} PRIVATE modbuspp::${lib})
  add_test(NAME use-${lib} COMMAND use-${lib})
endforeach()

# The settings of this project must not have changed
if(NOT CMAKE_PROJECT_NAME STREQUAL "test-subproject" OR NOT PROJECT_NAME STREQUAL "test-subproject"
    OR NOT CMAKE_CXX_STANDARD EQUAL 17 OR DEFINED CPACK_GENERATOR)
  message(FATAL_ERROR "libmodbuspp changed the settings of the project")
endif()

install(TARGETS use-modbuspp-static RUNTIME DESTINATION bin)
