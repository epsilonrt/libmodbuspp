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
set(tests test-api test-tcp-loopback test-tcp-clients test-router)
if(UNIX)
  # They need pseudo-terminals
  list(APPEND tests test-rtu-multi-slaves test-rtu-silence test-rtu-shared-line test-rtu-recovery)
endif()

foreach(test ${tests})
  add_executable(${test} ${test}/main.cpp)
  target_link_libraries(${test} PRIVATE modbuspp::modbuspp)
  add_test(NAME ${test} COMMAND ${test})
  set_tests_properties(${test} PROPERTIES TIMEOUT 60)
endforeach()
if(WIN32)
  # This test also opens sockets itself
  target_link_libraries(test-tcp-clients PRIVATE ws2_32)
  # Windows looks for the DLL in the directory of the program
  set_target_properties(${tests} modbuspp-shared PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
endif()

# Tests with a slave on /dev/ttyUSB0 -------------------------------------------
if(MODBUSPP_HARDWARE_TESTS)
  find_package(PkgConfig REQUIRED)
  pkg_check_modules(UNITTESTPP REQUIRED IMPORTED_TARGET UnitTest++>=2.0.0)
  foreach(test unit-test-device unit-test-server)
    add_executable(${test} ${test}/main.cpp)
    target_link_libraries(${test} PRIVATE modbuspp::modbuspp PkgConfig::UNITTESTPP)
    add_test(NAME ${test} COMMAND ${test})
  endforeach()
endif()
