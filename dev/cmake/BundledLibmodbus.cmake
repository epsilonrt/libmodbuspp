# Copyright © 2018-2026 Pascal JEAN, All rights reserved.
# This file is part of the libmodbuspp Project.
#
# SPDX-License-Identifier: LGPL-2.1-or-later
#
# BundledLibmodbus.cmake
# Copies the sources of the libmodbus submodule to the build directory, applies
# our patches and builds them, without autotools.
#
# Output:
#   modbus-bundled           object library
#   LIBMODBUS_VERSION        version of libmodbus
#   LIBMODBUS_HEADERS_DIR    include directory, for <modbuspp/libmodbus/modbus.h>

include(CheckCSourceCompiles)
include(CheckSymbolExists)

find_package(Git REQUIRED)

set(_lm_submodule "${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/libmodbus")
set(_lm_work "${CMAKE_CURRENT_BINARY_DIR}/libmodbus")
set(LIBMODBUS_HEADERS_DIR "${CMAKE_CURRENT_BINARY_DIR}/include")

# ---- Copy and patch the sources ----------------------------------------------
if(NOT EXISTS "${_lm_submodule}/configure.ac")
  message(STATUS "Fetching the libmodbus submodule")
  execute_process(
    COMMAND ${GIT_EXECUTABLE} submodule update --init 3rdparty/libmodbus
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    RESULT_VARIABLE _lm_result)
  if(NOT _lm_result EQUAL 0)
    message(FATAL_ERROR "Unable to fetch 3rdparty/libmodbus, try: git submodule update --init")
  endif()
endif()

file(GLOB _lm_patches "${CMAKE_CURRENT_SOURCE_DIR}/patches/libmodbus/*.patch")
list(SORT _lm_patches)
if(NOT _lm_patches)
  message(FATAL_ERROR "No patch found in patches/libmodbus")
endif()

# Always restart from the original files, in a directory used only for that
set(_lm_tmp "${_lm_work}/patched")
file(REMOVE_RECURSE "${_lm_tmp}")
file(GLOB _lm_files "${_lm_submodule}/src/*.c" "${_lm_submodule}/src/*.h"
  "${_lm_submodule}/src/modbus-version.h.in")
file(COPY ${_lm_files} DESTINATION "${_lm_tmp}/src")

# Its own repository: otherwise git finds the one of libmodbuspp and silently
# skips the files
set(_lm_git ${CMAKE_COMMAND} -E env --unset=GIT_DIR --unset=GIT_WORK_TREE ${GIT_EXECUTABLE})
execute_process(COMMAND ${_lm_git} init -q
  WORKING_DIRECTORY "${_lm_tmp}" RESULT_VARIABLE _lm_result)
if(NOT _lm_result EQUAL 0)
  message(FATAL_ERROR "Unable to run git init in ${_lm_tmp}")
endif()

foreach(_lm_patch ${_lm_patches})
  get_filename_component(_lm_name "${_lm_patch}" NAME)
  message(STATUS "Applying ${_lm_name} to libmodbus")
  # --ignore-whitespace accepts the Windows line ends
  execute_process(
    COMMAND ${_lm_git} apply --ignore-whitespace --whitespace=nowarn "${_lm_patch}"
    WORKING_DIRECTORY "${_lm_tmp}"
    RESULT_VARIABLE _lm_result
    ERROR_VARIABLE _lm_error)
  if(NOT _lm_result EQUAL 0)
    message(FATAL_ERROR
      "${_lm_name} does not apply to this version of libmodbus:\n${_lm_error}"
      "Restore the version recorded by libmodbuspp with: git submodule update")
  endif()
endforeach()

# Never build a library without its RTU address list, whatever git reports
file(STRINGS "${_lm_tmp}/src/modbus-rtu.h" _lm_found REGEX "modbus_rtu_set_accepted_slaves")
if(NOT _lm_found)
  message(FATAL_ERROR "The patches were not applied to libmodbus")
endif()

# ---- Version -----------------------------------------------------------------
file(STRINGS "${_lm_submodule}/configure.ac" _lm_ac REGEX "^m4_define\\(\\[libmodbus_version_")
foreach(_lm_part major minor micro)
  string(TOUPPER ${_lm_part} _lm_upper)
  if(NOT "${_lm_ac}" MATCHES "libmodbus_version_${_lm_part}\\], *\\[([0-9]+)\\]")
    message(FATAL_ERROR "Unable to find the version of libmodbus")
  endif()
  set(LIBMODBUS_VERSION_${_lm_upper} ${CMAKE_MATCH_1})
endforeach()
set(LIBMODBUS_VERSION
  ${LIBMODBUS_VERSION_MAJOR}.${LIBMODBUS_VERSION_MINOR}.${LIBMODBUS_VERSION_MICRO})
message(STATUS "Bundled libmodbus ${LIBMODBUS_VERSION}")

# ---- System checks, those of configure.ac used by the sources ----------------
set(_lm_saved_definitions ${CMAKE_REQUIRED_DEFINITIONS})
if(NOT WIN32)
  list(APPEND CMAKE_REQUIRED_DEFINITIONS -D_GNU_SOURCE)
  check_symbol_exists(accept4 "sys/types.h;sys/socket.h" HAVE_ACCEPT4)
  check_symbol_exists(gai_strerror "sys/types.h;sys/socket.h;netdb.h" HAVE_GAI_STRERROR)
  check_symbol_exists(TIOCSRS485 sys/ioctl.h HAVE_DECL_TIOCSRS485)
  check_symbol_exists(TIOCM_RTS sys/ioctl.h HAVE_DECL_TIOCM_RTS)
  check_c_source_compiles("#include <asm/termbits.h>
    int main(void) { struct termios2 t; return sizeof(t) == 0; }" HAVE_STRUCT_TERMIOS2)
  check_symbol_exists(strlcpy string.h HAVE_STRLCPY)
  set(HAVE_NETINET_IN_H 1)
  check_c_source_compiles("#include <sys/types.h>
    #include <netinet/in.h>
    #include <netinet/ip.h>
    int main(void) { return 0; }" HAVE_NETINET_IP_H)
endif()
set(CMAKE_REQUIRED_DEFINITIONS ${_lm_saved_definitions})

# Given on the command line: some sources use these macros before config.h
set(_lm_definitions)
foreach(_lm_var HAVE_ACCEPT4 HAVE_GAI_STRERROR HAVE_NETINET_IN_H HAVE_NETINET_IP_H
    HAVE_STRLCPY HAVE_STRUCT_TERMIOS2)
  if(${_lm_var})
    list(APPEND _lm_definitions ${_lm_var}=1)
  endif()
endforeach()
# These ones are always defined, to 0 or 1
foreach(_lm_var HAVE_DECL_TIOCSRS485 HAVE_DECL_TIOCM_RTS)
  if(${_lm_var})
    list(APPEND _lm_definitions ${_lm_var}=1)
  else()
    list(APPEND _lm_definitions ${_lm_var}=0)
  endif()
endforeach()
file(WRITE "${_lm_work}/config/config.h.in"
  "/* The macros are given on the command line, see BundledLibmodbus.cmake */\n")
configure_file("${_lm_work}/config/config.h.in" "${_lm_work}/config/config.h" COPYONLY)
configure_file("${_lm_tmp}/src/modbus-version.h.in" "${_lm_tmp}/src/modbus-version.h" @ONLY)

# Only write the files that change, to avoid useless rebuilds
file(GLOB _lm_files RELATIVE "${_lm_tmp}/src" "${_lm_tmp}/src/*.c" "${_lm_tmp}/src/*.h")
foreach(_lm_file ${_lm_files})
  if(_lm_file MATCHES "\\.c$")
    # Renames the functions, see this file
    file(READ "${_lm_tmp}/src/${_lm_file}" _lm_source)
    file(WRITE "${_lm_tmp}/src/${_lm_file}" "#include \"modbuspp-prefix.h\"\n${_lm_source}")
  endif()
  configure_file("${_lm_tmp}/src/${_lm_file}" "${_lm_work}/src/${_lm_file}" COPYONLY)
endforeach()
set(LIBMODBUS_PUBLIC_HEADERS)
foreach(_lm_file modbus.h modbus-rtu.h modbus-tcp.h modbus-version.h)
  configure_file("${_lm_tmp}/src/${_lm_file}"
    "${LIBMODBUS_HEADERS_DIR}/modbuspp/libmodbus/${_lm_file}" COPYONLY)
  list(APPEND LIBMODBUS_PUBLIC_HEADERS "${LIBMODBUS_HEADERS_DIR}/modbuspp/libmodbus/${_lm_file}")
endforeach()

# ---- Library -----------------------------------------------------------------
add_library(modbus-bundled OBJECT
  "${_lm_work}/src/modbus.c"
  "${_lm_work}/src/modbus-data.c"
  "${_lm_work}/src/modbus-rtu.c"
  "${_lm_work}/src/modbus-tcp.c")
# Hidden: the modbus_* functions of libmodbuspp must neither replace those of the
# libmodbus of the system, nor be replaced by them
set_target_properties(modbus-bundled PROPERTIES
  C_STANDARD 99
  C_EXTENSIONS ON
  C_VISIBILITY_PRESET hidden
  POSITION_INDEPENDENT_CODE ON)
target_include_directories(modbus-bundled BEFORE PRIVATE
  "${_lm_work}/config" "${_lm_work}/src" "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_definitions(modbus-bundled PRIVATE MODBUS_STATIC ${_lm_definitions})
if(WIN32)
  target_compile_definitions(modbus-bundled PRIVATE
    _CRT_SECURE_NO_WARNINGS _CRT_NONSTDC_NO_DEPRECATE _WINSOCK_DEPRECATED_NO_WARNINGS)
else()
  target_compile_definitions(modbus-bundled PRIVATE _GNU_SOURCE)
endif()
