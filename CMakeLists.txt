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

# modbuspp top-level CMakeLists.txt
cmake_minimum_required (VERSION 3.16)

project (MODBUSPP LANGUAGES C CXX)
set (PROJECT_DESCRIPTION "C++ library for Modbus masters, servers and routers")
set (PROJECT_DESCRIPTION_TEXT "\
  A C++ library to write Modbus masters (clients), servers (slaves) and routers,\n\
  over serial lines (RTU) or Ethernet (TCP). They can be configured with JSON\n\
  files. It includes its own patched copy of libmodbus."
)

# library for the Modbus protocol

string(TOLOWER ${PROJECT_NAME} PROJECT_NAME)

# OFF when another project includes this one with add_subdirectory()
set(MODBUSPP_IS_TOP_LEVEL OFF)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
  set(MODBUSPP_IS_TOP_LEVEL ON)
endif()

# Appends the cmake/modules path to MAKE_MODULE_PATH variable.
set(CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/dev/cmake" "${CMAKE_CURRENT_BINARY_DIR}" ${CMAKE_MODULE_PATH})

# Set a default build type if none was specified
set(default_build_type "Release")
 
if(MODBUSPP_IS_TOP_LEVEL AND NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  message(STATUS "Setting build type to '${default_build_type}' as none was specified.")
  set(CMAKE_BUILD_TYPE "${default_build_type}" CACHE
      STRING "Choose the type of build." FORCE)
  # Set the possible values of build type for cmake-gui
  set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS
    "Debug" "Release" "MinSizeRel" "RelWithDebInfo")
endif()

# In another project: the static library too, but no test and nothing to install
if(MODBUSPP_IS_TOP_LEVEL)
  option(MODBUSPP_WITH_STATIC "Enable building static libraries." OFF)
else()
  option(MODBUSPP_WITH_STATIC "Enable building static libraries." ON)
endif()
option(MODBUSPP_UNIT_TESTS "Enable building unit tests." ${MODBUSPP_IS_TOP_LEVEL})
option(MODBUSPP_INSTALL "Install the library and its development files." ${MODBUSPP_IS_TOP_LEVEL})

# Offer the user the choice of overriding the installation directories
set(INSTALL_LIB_DIR lib CACHE PATH "Installation directory for libraries")
set(INSTALL_BIN_DIR bin CACHE PATH "Installation directory for executables")
set(INSTALL_INCLUDE_DIR include CACHE PATH
  "Installation directory for header files")
set(INSTALL_CODELITE_DIR share/codelite CACHE PATH "Installation directory for codelite templates")
option(MODBUSPP_USE_EXTERNAL_JSON "Use an external JSON library" OFF)

set(DEF_INSTALL_CMAKE_DIR lib)
set(DEF_INSTALL_DOC_DIR share/doc)
set(DEF_INSTALL_DATA_DIR share)

set(INSTALL_CMAKE_DIR ${DEF_INSTALL_CMAKE_DIR} CACHE PATH
  "Installation directory for CMake files")
set(INSTALL_DOC_DIR ${DEF_INSTALL_DOC_DIR} CACHE PATH
  "Installation directory for documentation")
set(INSTALL_DATA_DIR ${DEF_INSTALL_DATA_DIR} CACHE PATH
  "Installation directory for data")

set (CMAKE_CXX_STANDARD 11)
set (CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_THREAD_PREFER_PTHREAD TRUE)
set(THREADS_PREFER_PTHREAD_FLAG TRUE)
find_package(Threads REQUIRED)

# libmodbus is built from its submodule and included in our library: the
# libmodbus of the system, if any, is not used
include(BundledLibmodbus)

# The JSON library is only made of headers
if(MODBUSPP_USE_EXTERNAL_JSON)
  find_package(nlohmann_json 3.2.0 REQUIRED)
  get_target_property(JSON_INCLUDE_DIRS nlohmann_json::nlohmann_json INTERFACE_INCLUDE_DIRECTORIES)
else()
  set(JSON_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/json/include")
  if(NOT EXISTS "${JSON_INCLUDE_DIRS}/nlohmann/json.hpp")
    find_package(Git REQUIRED)
    execute_process(
      COMMAND ${GIT_EXECUTABLE} submodule update --init --depth 1 3rdparty/json
      WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
      RESULT_VARIABLE ret)
    if(NOT ret EQUAL 0)
      message(FATAL_ERROR "Unable to fetch 3rdparty/json, try: git submodule update --init")
    endif()
  endif()
endif()

# Included as <modbuspp/version.h>, like once installed: the project that includes this
# one may have its own version.h or config.h
set(MODBUSPP_GENERATED_DIR "${LIBMODBUS_HEADERS_DIR}/modbuspp")

include (GitVersion)
GetGitVersion(MODBUSPP_VERSION)
set(MODBUSPP_VERSION
  ${MODBUSPP_VERSION_MAJOR}.${MODBUSPP_VERSION_MINOR}.${MODBUSPP_VERSION_PATCH})
configure_file( ${CMAKE_CURRENT_SOURCE_DIR}/version.h.in
                ${MODBUSPP_GENERATED_DIR}/version.h @ONLY)

include(CheckSymbolExists)
check_symbol_exists(TIOCSRS485 sys/ioctl.h MODBUSPP_HAVE_TIOCRS485)
check_symbol_exists(TIOCM_RTS sys/ioctl.h MODBUSPP_HAVE_TIOCM_RTS)
# Headers of Linux 5.10 or later
check_symbol_exists(GPIO_V2_GET_LINE_IOCTL linux/gpio.h MODBUSPP_HAVE_GPIO)

# Provided by our patch of libmodbus
set(MODBUSPP_HAVE_RTU_MULTI_SLAVES 1)

# After the checks above, which set its values
configure_file( ${CMAKE_CURRENT_SOURCE_DIR}/config.h.in
                ${MODBUSPP_GENERATED_DIR}/config.h @ONLY)

set (MODBUSPP_SRC_DIR ${PROJECT_SOURCE_DIR}/src)
set (MODBUSPP_INC_DIR ${PROJECT_SOURCE_DIR}/include)
set (MODBUSPP_LIB_DIR ${PROJECT_BINARY_DIR}/lib)
set (MODBUSPP_INSTALL_CMAKE_DIR "${INSTALL_CMAKE_DIR}/modbuspp/cmake")
set (MODBUSPP_INSTALL_DOC_DIR "${INSTALL_DOC_DIR}/modbuspp")
set (MODBUSPP_INSTALL_EXAMPLES_DIR "${MODBUSPP_INSTALL_DOC_DIR}/examples")
set (MODBUSPP_INSTALL_DATA_DIR "${INSTALL_DATA_DIR}/modbuspp")

message (STATUS "Building for ${CMAKE_SYSTEM_PROCESSOR} architecture.")

# uninstall target
if(MODBUSPP_IS_TOP_LEVEL)
  configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake_uninstall.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/cmake_uninstall.cmake"
    IMMEDIATE @ONLY)
  add_custom_target(uninstall
    COMMAND ${CMAKE_COMMAND} -P ${CMAKE_CURRENT_BINARY_DIR}/cmake_uninstall.cmake)
endif()

# Suppress GCC warnings
# See https://gcc.gnu.org/gcc-7/changes.html
# On ARM targets (arm*-*-*), a bug introduced in GCC 5 that affects conformance 
# to the procedure call standard (AAPCS) has been fixed. The bug affects some 
# C++ code where class objects are passed by value to functions and could result 
# in incorrect or inconsistent code being generated. This is an ABI change. 
# If the option -Wpsabi is enabled (on by default) the compiler will emit a 
# diagnostic note for code that might be affected. 
# <<< TODO >>> Fix this problem before compile with GCC 7 !
if (CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
  add_compile_options(-Wno-psabi)
endif()

if (MODBUSPP_INSTALL AND UNIX AND NOT APPLE)
  add_subdirectory (dev)
endif()
add_subdirectory (lib)
add_subdirectory (doc)

if (MODBUSPP_UNIT_TESTS)
  include(CTest)
  enable_testing()
  add_subdirectory (tests)
endif()

if (MODBUSPP_WITH_DOXYGEN_DOC)
  add_dependencies(modbuspp-shared doc)
endif()

if (NOT MODBUSPP_INSTALL)
  return()
endif()

# CMake Package ----------------------------------------------------------------

include(CMakePackageConfigHelpers)
configure_package_config_file(modbuspp-config.cmake.in
  "${PROJECT_BINARY_DIR}/modbuspp-config.cmake"
  INSTALL_DESTINATION "${MODBUSPP_INSTALL_CMAKE_DIR}"
  PATH_VARS INSTALL_INCLUDE_DIR INSTALL_LIB_DIR)
write_basic_package_version_file("${PROJECT_BINARY_DIR}/modbuspp-config-version.cmake"
  VERSION ${MODBUSPP_VERSION} COMPATIBILITY SameMajorVersion)

# Install the modbuspp-config.cmake and modbuspp-config-version.cmake
install(FILES
  "${PROJECT_BINARY_DIR}/modbuspp-config.cmake"
  "${PROJECT_BINARY_DIR}/modbuspp-config-version.cmake"
  DESTINATION "${MODBUSPP_INSTALL_CMAKE_DIR}" COMPONENT dev)

# Install the export set for use with the install-tree
install(EXPORT modbuspp NAMESPACE modbuspp::
  DESTINATION "${MODBUSPP_INSTALL_CMAKE_DIR}" COMPONENT dev)

## pkg-config ------------------------------------------------------------------
# These directories may be relative to the prefix, or absolute
foreach(p LIB BIN INCLUDE)
  get_filename_component(PKGCONFIG_${p}_DIR "${INSTALL_${p}_DIR}" ABSOLUTE
    BASE_DIR "${CMAKE_INSTALL_PREFIX}")
endforeach()
set(PKGCONFIG_LIBS "${CMAKE_THREAD_LIBS_INIT}")
if (WIN32)
  set(PKGCONFIG_LIBS_PRIVATE "-lws2_32")
endif()

configure_file (${CMAKE_CURRENT_SOURCE_DIR}/modbuspp.pc.in
  ${CMAKE_CURRENT_BINARY_DIR}/modbuspp.pc @ONLY)

install (FILES ${CMAKE_CURRENT_BINARY_DIR}/modbuspp.pc 
  DESTINATION "${INSTALL_LIB_DIR}/pkgconfig"
  COMPONENT dev)

# Install the modbuspp licence files
install(FILES
  "${PROJECT_SOURCE_DIR}/COPYING.LESSER"
  DESTINATION "${MODBUSPP_INSTALL_DATA_DIR}" COMPONENT lib)

install(FILES
  "${PROJECT_SOURCE_DIR}/README.md"
  DESTINATION "${MODBUSPP_INSTALL_DOC_DIR}" COMPONENT lib)

install ( DIRECTORY "${MODBUSPP_INC_DIR}/" 
          DESTINATION "${INSTALL_INCLUDE_DIR}" COMPONENT dev)
install ( FILES ${MODBUSPP_GENERATED_DIR}/config.h
          ${MODBUSPP_GENERATED_DIR}/version.h
          DESTINATION "${INSTALL_INCLUDE_DIR}/${PROJECT_NAME}" COMPONENT dev)
install ( FILES ${LIBMODBUS_PUBLIC_HEADERS}
          DESTINATION "${INSTALL_INCLUDE_DIR}/${PROJECT_NAME}/libmodbus" COMPONENT dev)

### Debian Packages generation -------------------------------------------------
set(CPACK_PACKAGE_NAME ${PROJECT_NAME})
set(CPACK_PACKAGE_VERSION "${MODBUSPP_VERSION_MAJOR}.${MODBUSPP_VERSION_MINOR}.${MODBUSPP_VERSION_PATCH}")
set(CPACK_PACKAGE_VERSION_MAJOR "${MODBUSPP_VERSION_MAJOR}")
set(CPACK_PACKAGE_VERSION_MINOR "${MODBUSPP_VERSION_MINOR}")
set(CPACK_PACKAGE_VERSION_PATCH "${MODBUSPP_VERSION_PATCH}")
set(CPACK_PACKAGE_CONTACT "Pascal JEAN <epsilonrt@epsilonrt.fr>")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "${PROJECT_NAME} - ${PROJECT_DESCRIPTION}")
set(CPACK_RESOURCE_FILE_LICENSE "${PROJECT_SOURCE_DIR}/COPYING.LESSER")

# Only the Debian packages are supported
if (NOT MODBUSPP_IS_TOP_LEVEL OR NOT UNIX OR APPLE)
  return()
endif()
set(CPACK_GENERATOR "DEB")

if (CPACK_GENERATOR STREQUAL "DEB")

  set(CPACK_DEB_PACKAGE_COMPONENT 1)
  set(CPACK_DEB_COMPONENT_INSTALL 1)
  set(CPACK_DEBIAN_PACKAGE_HOMEPAGE "https://github.com/epsilonrt/libmodbuspp")

  find_program(dpkg_query NAMES dpkg-query)
  find_program(dpkg_cmd NAMES dpkg)

  if (NOT CPACK_DEBIAN_PACKAGE_ARCHITECTURE)
    if (dpkg_cmd)
      execute_process(COMMAND ${dpkg_cmd} --print-architecture RESULT_VARIABLE ret OUTPUT_VARIABLE arch OUTPUT_STRIP_TRAILING_WHITESPACE)
      if (ret EQUAL 0)
        set(CPACK_DEBIAN_PACKAGE_ARCHITECTURE "${arch}")
      else (ret EQUAL 0)
        message(WARNING "Unable to get debian architecture !")
      endif (ret EQUAL 0)
    endif (dpkg_cmd)
  endif (NOT CPACK_DEBIAN_PACKAGE_ARCHITECTURE)

  
  message(STATUS "Debian architecture ${CPACK_DEBIAN_PACKAGE_ARCHITECTURE}")
  
  set(CPACK_DEBIAN_LIB_PACKAGE_NAME "libmodbuspp")
  set(CPACK_COMPONENT_LIB_DESCRIPTION "${CPACK_DEBIAN_LIB_PACKAGE_NAME} - ${PROJECT_DESCRIPTION} (library)\n${PROJECT_DESCRIPTION_TEXT}\n  This package provides the shared libriairie itself.")
  set(CPACK_DEBIAN_LIB_FILE_NAME "lib${PROJECT_NAME}_${CPACK_PACKAGE_VERSION}_${CPACK_DEBIAN_PACKAGE_ARCHITECTURE}.deb")
  set(CPACK_DEBIAN_LIB_PACKAGE_DEPENDS "libstdc++6")
  set(CPACK_DEBIAN_LIB_PACKAGE_SECTION "libs")

  set(CPACK_DEBIAN_DEV_PACKAGE_NAME "libmodbuspp-dev")
  set(CPACK_COMPONENT_DEV_DESCRIPTION "${CPACK_DEBIAN_LIB_PACKAGE_NAME} - ${PROJECT_DESCRIPTION} (development files)\n${PROJECT_DESCRIPTION_TEXT}\n  This package provides the development files.")
  set(CPACK_DEBIAN_DEV_FILE_NAME "lib${PROJECT_NAME}-dev_${CPACK_PACKAGE_VERSION}_${CPACK_DEBIAN_PACKAGE_ARCHITECTURE}.deb")
  set(CPACK_DEBIAN_DEV_PACKAGE_DEPENDS "${CPACK_DEBIAN_LIB_PACKAGE_NAME} (= ${CPACK_PACKAGE_VERSION}),pkg-config")
  set(CPACK_DEBIAN_DEV_PACKAGE_SECTION "libdevel")
  #set(CPACK_PACKAGE_DESCRIPTION_FILE "${MODBUSPP_SRC_DIR}/doc/README-deb.md")

  set(CPACK_DEBIAN_DOC_PACKAGE_NAME "libmodbuspp-doc")
  set(CPACK_COMPONENT_DOC_DESCRIPTION "${CPACK_DEBIAN_LIB_PACKAGE_NAME} - ${PROJECT_DESCRIPTION} (documentation)\n${PROJECT_DESCRIPTION_TEXT}\n  This package provides the API documentation.")
  set(CPACK_DEBIAN_DOC_FILE_NAME "lib${PROJECT_NAME}-doc_${CPACK_PACKAGE_VERSION}_${CPACK_DEBIAN_PACKAGE_ARCHITECTURE}.deb")
  #set(CPACK_DEBIAN_DOC_PACKAGE_DEPENDS "${CPACK_DEBIAN_DEV_PACKAGE_NAME} (= ${CPACK_PACKAGE_VERSION})")
  set(CPACK_DEBIAN_DOC_PACKAGE_SECTION "libdevel")
    
endif (CPACK_GENERATOR STREQUAL "DEB")

include(CPack)
