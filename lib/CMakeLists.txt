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

# libmodbuspp CMakeLists.txt
cmake_minimum_required(VERSION 3.16)

# set packaging dir
if(NOT CPACK_PACKAGE_DIRECTORY)
  set(CPACK_PACKAGE_DIRECTORY ${PROJECT_BINARY_DIR}/packages)
endif()

  
file(GLOB_RECURSE src_modbuspp  ${MODBUSPP_SRC_DIR}/*.cpp)
set (libsrc ${src_modbuspp})

# this is the "object library" target: compiles the sources only once
add_library(modbuspp-objects OBJECT ${libsrc})
target_include_directories(modbuspp-objects BEFORE PRIVATE
  ${MODBUSPP_GENERATED_DIR}
  ${LIBMODBUS_HEADERS_DIR}
  ${MODBUSPP_INC_DIR}
  ${MODBUSPP_SRC_DIR}
  ${JSON_INCLUDE_DIRS}
)
target_link_libraries(modbuspp-objects PRIVATE Threads::Threads)
if(WIN32)
  target_compile_definitions(modbuspp-objects PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
endif()

# shared libraries need PIC
set_property(TARGET modbuspp-objects PROPERTY POSITION_INDEPENDENT_CODE 1)

# shared and static libraries built from the same object files, with libmodbus
set(modbuspp_targets modbuspp-shared)
add_library(modbuspp-shared SHARED
  $<TARGET_OBJECTS:modbuspp-objects> $<TARGET_OBJECTS:modbus-bundled>)
set_target_properties(modbuspp-shared PROPERTIES 
  OUTPUT_NAME modbuspp 
  EXPORT_NAME modbuspp
  VERSION ${MODBUSPP_VERSION} 
  SOVERSION ${MODBUSPP_VERSION_MAJOR}
  WINDOWS_EXPORT_ALL_SYMBOLS ON
  )
add_library(modbuspp::modbuspp ALIAS modbuspp-shared)

if(MODBUSPP_WITH_STATIC)
  list(APPEND modbuspp_targets modbuspp-static)
  add_library(modbuspp-static STATIC
    $<TARGET_OBJECTS:modbuspp-objects> $<TARGET_OBJECTS:modbus-bundled>)
  set_target_properties(modbuspp-static PROPERTIES OUTPUT_NAME modbuspp)
  if(MSVC)
    # modbuspp.lib is the import library of the DLL
    set_target_properties(modbuspp-static PROPERTIES OUTPUT_NAME modbuspp-static)
  endif()
  add_library(modbuspp::modbuspp-static ALIAS modbuspp-static)
endif(MODBUSPP_WITH_STATIC)

foreach(target ${modbuspp_targets})
  target_include_directories(${target} INTERFACE
    $<BUILD_INTERFACE:${MODBUSPP_INC_DIR}>
    $<BUILD_INTERFACE:${LIBMODBUS_HEADERS_DIR}>
    $<INSTALL_INTERFACE:${INSTALL_INCLUDE_DIR}>)
  target_link_libraries(${target} PUBLIC Threads::Threads)
  if(WIN32)
    target_link_libraries(${target} PRIVATE ws2_32)
  endif()
endforeach()

if(NOT MODBUSPP_INSTALL)
  return()
endif()

install (TARGETS modbuspp-shared
  # IMPORTANT: Add the modbuspp library to the "export-set"
  EXPORT modbuspp
  LIBRARY DESTINATION "${INSTALL_LIB_DIR}" COMPONENT lib
  RUNTIME DESTINATION "${INSTALL_BIN_DIR}" COMPONENT lib
  ARCHIVE DESTINATION "${INSTALL_LIB_DIR}" COMPONENT dev
  )

if(MODBUSPP_WITH_STATIC)
  install (TARGETS modbuspp-static 
    EXPORT modbuspp
    ARCHIVE DESTINATION "${INSTALL_LIB_DIR}" COMPONENT dev
  )
endif(MODBUSPP_WITH_STATIC)
