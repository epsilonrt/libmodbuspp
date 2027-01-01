# Copyright © 2018-2026 Pascal JEAN, All rights reserved.
# This file is part of the libmodbuspp Project.
#
# The libmodbuspp Project is free software: you can redistribute it and/or modify
# it under the terms of the GNU Lesser General Public License as published by
# the Free Software Foundation; either version 2.1 of the License, or
# (at your option) any later version.
#
# The libmodbuspp Project is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU Lesser General Public License for more details.
#
# You should have received a copy of the GNU Lesser General Public License
# along with the libmodbuspp Project.  If not, see <http://www.gnu.org/licenses/>.

# modbuspp tests CMakeLists.txt
cmake_minimum_required(VERSION 3.16)

# Tests without any hardware ---------------------------------------------------
set(tests test-api test-byte-order test-data test-json test-serial-settings test-tcp-loopback
  test-tcp-clients test-server-safety test-server-events test-router test-trace test-open-error test-tcp-late-response)
if(UNIX)
  # They need pseudo-terminals
  list(APPEND tests test-rtu-silence test-rtu-shared-line test-rtu-recovery test-rtu-broadcast
    test-rtu-late-response test-rtu-rts test-server-poll)
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  # They replace functions of the C library to simulate a driver
  list(APPEND tests test-rtu-rs485 test-rtu-rts-gpio)
endif()

foreach(test ${tests})
  add_executable(${test} ${test}/main.cpp)
  target_link_libraries(${test} PRIVATE modbuspp::modbuspp)
  add_test(NAME ${test} COMMAND ${test})
  set_tests_properties(${test} PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77)
endforeach()
# All the JSON files of the project, separated by commas
file(GLOB_RECURSE json_files "${PROJECT_SOURCE_DIR}/examples/master/*.json"
  "${PROJECT_SOURCE_DIR}/examples/server/*.json" "${PROJECT_SOURCE_DIR}/examples/router/*.json"
  "${PROJECT_SOURCE_DIR}/doc/modbuspp_json*.md")
string(REPLACE ";" "," json_files "${json_files}")
add_test(NAME test-json-files COMMAND test-json "${json_files}")
set_tests_properties(test-json-files PROPERTIES TIMEOUT 60
  WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/CMakeFiles")
if(WIN32)
  # These tests also open sockets themselves
  target_link_libraries(test-tcp-clients PRIVATE ws2_32)
  target_link_libraries(test-server-safety PRIVATE ws2_32)
  target_link_libraries(test-tcp-late-response PRIVATE ws2_32)
  # Windows looks for the DLL in the directory of the program
  set_target_properties(${tests} modbuspp-shared PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin")
endif()

# A program that also uses the original libmodbus, without our patches ----------
if(MODBUSPP_WITH_STATIC)
  set(original "${PROJECT_SOURCE_DIR}/3rdparty/libmodbus/src")
  set(original_include "${CMAKE_CURRENT_BINARY_DIR}/original")
  configure_file("${original}/modbus-version.h.in" "${original_include}/modbus-version.h" @ONLY)
  # Object library: every function is linked, so a name in common is an error. With a
  # static library, the linker could silently use one of them for both.
  add_library(modbus-original OBJECT test-two-libmodbus/original.c "${original}/modbus.c"
    "${original}/modbus-data.c" "${original}/modbus-rtu.c" "${original}/modbus-tcp.c")
  target_include_directories(modbus-original PRIVATE
    "${original_include}" "${PROJECT_BINARY_DIR}/libmodbus/config" "${original}")
  target_compile_definitions(modbus-original PRIVATE ${_lm_definitions})
  if(WIN32)
    # DLLBUILD: without it, the headers expect the functions in a DLL
    target_compile_definitions(modbus-original PRIVATE DLLBUILD _CRT_SECURE_NO_WARNINGS
      _CRT_NONSTDC_NO_DEPRECATE _WINSOCK_DEPRECATED_NO_WARNINGS)
  else()
    target_compile_definitions(modbus-original PRIVATE _GNU_SOURCE)
  endif()
  add_executable(test-two-libmodbus test-two-libmodbus/main.cpp $<TARGET_OBJECTS:modbus-original>)
  target_link_libraries(test-two-libmodbus PRIVATE modbuspp::modbuspp-static)
  if(WIN32)
    target_link_libraries(test-two-libmodbus PRIVATE ws2_32)
  endif()
  add_test(NAME test-two-libmodbus COMMAND test-two-libmodbus)
  set_tests_properties(test-two-libmodbus PROPERTIES TIMEOUT 60)
endif()

# RTU master and server at both ends of a serial line --------------------------
# Pseudo-terminals, or the two ports of MODBUSPP_TEST_PORTS: see serial-line.h
set(line_tests unit-test-device unit-test-server test-rtu-multi-slaves)
foreach(test ${line_tests})
  add_executable(${test} ${test}/main.cpp)
  target_link_libraries(${test} PRIVATE modbuspp::modbuspp)
  add_test(NAME ${test} COMMAND ${test})
endforeach()

# The programs of the examples, against a simulated master or slave
set(examples master/read-coils master/read-holding-data master/read-input-registers
  master/report-slave-id master/rw-holding-json master/write-holding-data
  router/router-json router/router-simple server/callback-server-json server/clock-server
  server/clock-server-json server/simple-server-json)
foreach(example ${examples})
  get_filename_component(name ${example} NAME)
  add_executable(${name} "${PROJECT_SOURCE_DIR}/examples/${example}/main.cpp")
  target_link_libraries(${name} PRIVATE modbuspp::modbuspp)
  list(APPEND example_names ${name})
endforeach()
set_target_properties(${example_names} PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin")
add_executable(test-examples test-examples/main.cpp)
target_link_libraries(test-examples PRIVATE modbuspp::modbuspp)
add_dependencies(test-examples ${example_names})
foreach(mode tcp rtu)
  add_test(NAME test-examples-${mode} COMMAND test-examples ${mode}
    $<TARGET_FILE_DIR:read-coils> "${PROJECT_SOURCE_DIR}/examples")
  list(APPEND line_tests test-examples-${mode})
endforeach()

# One at a time: they use the same serial ports, or the same TCP port
set_tests_properties(${line_tests} PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77
  RESOURCE_LOCK serial-line)
if(WIN32)
  set_target_properties(unit-test-device unit-test-server test-rtu-multi-slaves test-examples PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin")
endif()
