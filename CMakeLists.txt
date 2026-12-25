#
# Louhi - The Distributed Compute Layer
#
# Copyright (C) 2026 Tom Cully <mail@tomcully.com>
# Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
#

cmake_minimum_required(VERSION 3.24)

project(louhi VERSION 0.3.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# Executables at the top of the build tree: ./build/louhi_tests.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR})
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(LOUHI_BUILD_TESTING "Build louhi_tests (GoogleTest)" OFF)
option(LOUHI_BUILD_FUZZING "Build the libFuzzer targets in louhi/fuzz; needs a clang that ships libFuzzer" OFF)
option(LOUHI_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
# The stack's libraries (Dannan, Dagda, Lugh's and Lir's clients) are linked
# from their installed packages, or from install prefixes CMAKE_PREFIX_PATH
# names, never copied in (the maintainer, 2026-12-07). A sanitizer or fuzz
# build has to instrument every library in the process, and the packaged ones
# are not, so this builds them from their repositories at the same versions,
# until they ship sanitized packages. Only tools/ci.sh asan, tsan and fuzz set it.
option(LOUHI_INSTRUMENTED_DEPENDENCIES "Build the stack's libraries from source, for sanitizer and fuzz builds" OFF)

# Where an install puts things; before any target names its install paths.
include(GNUInstallDirs)

# 3.5 is the first with ML-KEM and ML-DSA, which Dannan's Suite needs.
find_package(OpenSSL 3.5 REQUIRED COMPONENTS Crypto SSL)
find_package(Threads REQUIRED)
# louhi-ctl's configuration and credentials files are YAML (the maintainer, 2026-11-20).
find_package(yaml-cpp 0.7 CONFIG REQUIRED)

# The versions, all on one Dannan: one process, one Dannan. Cache variables, so
# a build can name another; a build tree made before a pin moved keeps the old
# one until it is made afresh. An instrumented build takes the tags they name.
#
# Dannan, the network layer, found by minor: it keeps its ABI across a minor's
# patches.
set(LOUHI_DANNAN_VERSION "0.16.0" CACHE STRING "Dannan's version, the least patch of its minor")
# Dagda, the storage layer, where Louhi's records live (design, "Records"),
# found by minor. No release of it promises another's ABI, but its SONAME is the
# whole version, so a binary always loads the release it was built with. Off
# builds Louhi without the Dagda store, its records then kept in memory only.
option(LOUHI_BUILD_DAGDA "Build the store on Dagda's head spaces" ON)
set(LOUHI_DAGDA_VERSION "0.8.6" CACHE STRING "Dagda's version, the least patch of its minor")
# Lugh's client, for the Lugh plugin (sign-in to the API). Off builds Louhi
# without it, and louhi-node then serves no API: there is no anonymous mode
# (the maintainer, 2026-11-15).
option(LOUHI_BUILD_LUGH "Build the Lugh plugin and the API's sign-in" ON)
set(LOUHI_LUGH_VERSION "0.8.0" CACHE STRING "Lugh's version")
# Lir's client, for publishing Louhi's events (design, "Events"). Off by
# default, so a release carries no events: Lir's broker does not yet take the
# retained messages and wills they depend on (Lir 0.3.0). On builds and tests
# the events code (tools/ci.sh events).
option(LOUHI_BUILD_LIR "Build the events publisher on Lir's client (unreleased; see above)" OFF)
set(LOUHI_LIR_VERSION "0.2.1" CACHE STRING "Lir's version")

if(LOUHI_INSTRUMENTED_DEPENDENCIES)
  include(FetchContent)
  # Strings, not paths: a URL in a PATH cache entry would become a directory
  # under the source tree.
  set(LOUHI_DANNAN_REPOSITORY "${CMAKE_CURRENT_SOURCE_DIR}/../dannan" CACHE STRING "Dannan's repository, for instrumented builds")
  set(LOUHI_DAGDA_REPOSITORY "${CMAKE_CURRENT_SOURCE_DIR}/../dagda" CACHE STRING "Dagda's repository, for instrumented builds")
  set(LOUHI_LUGH_REPOSITORY "${CMAKE_CURRENT_SOURCE_DIR}/../lugh" CACHE STRING "Lugh's repository, for instrumented builds")
  set(LOUHI_LIR_REPOSITORY "${CMAKE_CURRENT_SOURCE_DIR}/../lir" CACHE STRING "Lir's repository, for instrumented builds")
  # OVERRIDE_FIND_PACKAGE: the others find Dannan with find_package, which this
  # makes answer with the one built here.
  FetchContent_Declare(dannan GIT_REPOSITORY "${LOUHI_DANNAN_REPOSITORY}" GIT_TAG "${LOUHI_DANNAN_VERSION}" OVERRIDE_FIND_PACKAGE)
  set(DANNAN_BUILD_TESTING OFF CACHE BOOL "" FORCE)
  set(DANNAN_BUILD_TOOLS OFF CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(dannan)
  if(LOUHI_BUILD_DAGDA)
    FetchContent_Declare(dagda GIT_REPOSITORY "${LOUHI_DAGDA_REPOSITORY}" GIT_TAG "${LOUHI_DAGDA_VERSION}" EXCLUDE_FROM_ALL)
    set(DAGDA_BUILD_TESTING OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(dagda)
  endif()
  if(LOUHI_BUILD_LUGH)
    FetchContent_Declare(lugh GIT_REPOSITORY "${LOUHI_LUGH_REPOSITORY}" GIT_TAG "${LOUHI_LUGH_VERSION}" EXCLUDE_FROM_ALL)
    set(LUGH_BUILD_NODE OFF CACHE BOOL "" FORCE)
    # Instrumented, g++ warns inside Asio; Lugh's own gate holds its warnings.
    set(LUGH_WARNINGS_AS_ERRORS OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(lugh)
  endif()
  if(LOUHI_BUILD_LIR)
    FetchContent_Declare(lir GIT_REPOSITORY "${LOUHI_LIR_REPOSITORY}" GIT_TAG "${LOUHI_LIR_VERSION}" EXCLUDE_FROM_ALL)
    set(LIR_BUILD_SERVER OFF CACHE BOOL "" FORCE)
    set(LIR_BUILD_TESTING OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(lir)
  endif()
else()
  find_package(dannan ${LOUHI_DANNAN_VERSION} CONFIG REQUIRED)
  if(LOUHI_BUILD_DAGDA)
    # Dagda's package answers only a request for its own exact version, so the
    # range is checked here.
    find_package(dagda CONFIG REQUIRED)
    string(REGEX MATCH "^[0-9]+\\.[0-9]+" louhi_dagda_minor "${LOUHI_DAGDA_VERSION}")
    string(REGEX MATCH "^[0-9]+\\.[0-9]+" louhi_dagda_found_minor "${dagda_VERSION}")
    if(dagda_VERSION VERSION_LESS LOUHI_DAGDA_VERSION OR NOT louhi_dagda_found_minor VERSION_EQUAL louhi_dagda_minor)
      message(FATAL_ERROR "Louhi needs Dagda ${LOUHI_DAGDA_VERSION} or a later patch of ${louhi_dagda_minor}; found ${dagda_VERSION} in ${dagda_DIR}")
    endif()
  endif()
  if(LOUHI_BUILD_LUGH)
    find_package(lugh ${LOUHI_LUGH_VERSION} CONFIG REQUIRED)
  endif()
  if(LOUHI_BUILD_LIR)
    find_package(lir ${LOUHI_LIR_VERSION} CONFIG REQUIRED)
  endif()
endif()

# Boost's types cross Dannan's interface, so Louhi takes the Boost Dannan's
# configuration found, the stack's own (dannan-boost1.92-dev). Asio, Beast and
# JSON are used from headers; libdannan carries Boost.JSON's compiled part.
find_package(Boost 1.92.0 EXACT CONFIG REQUIRED COMPONENTS headers)

add_library(louhi_warnings INTERFACE)
target_compile_options(louhi_warnings INTERFACE -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-sign-conversion)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  target_compile_options(louhi_warnings INTERFACE -Wthread-safety)
endif()
if(LOUHI_WARNINGS_AS_ERRORS)
  target_compile_options(louhi_warnings INTERFACE -Werror)
endif()

configure_file(louhi/include/louhi/version.h.in ${PROJECT_BINARY_DIR}/generated/louhi/version.h @ONLY)

add_subdirectory(louhi)

# One node of Louhi: a Dannan node hosting the agent. Its configuration file
# is found under the install's sysconfdir when none is named: /etc/louhi for
# the package, /usr/local/etc/louhi for a source install.
add_executable(louhi-node tools/louhi_node.cpp)
target_link_libraries(louhi-node PRIVATE louhi louhi_warnings)
target_compile_definitions(louhi-node PRIVATE LOUHI_DEFAULT_CONFIG="${CMAKE_INSTALL_FULL_SYSCONFDIR}/louhi/config.yaml"
                                              LOUHI_DEFAULT_DASHBOARD="${CMAKE_INSTALL_FULL_DATADIR}/louhi/dashboard")
install(TARGETS louhi-node RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES docs/man/louhi-node.1 DESTINATION ${CMAKE_INSTALL_MANDIR}/man1)

# The API from a terminal; it signs in through Lugh, so it needs the plugin.
if(LOUHI_BUILD_LUGH)
  add_executable(louhi-ctl tools/louhi_ctl.cpp)
  target_link_libraries(louhi-ctl PRIVATE louhi louhi_warnings)
  install(TARGETS louhi-ctl RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
  install(FILES docs/man/louhi-ctl.1 DESTINATION ${CMAKE_INSTALL_MANDIR}/man1)
endif()

# The example configuration the README documents, and the node's unit. The
# generated files name the same install directories as the binaries, so they
# agree on every prefix. An existing configuration is never overwritten: it
# is the site's. The Debian package ships it as a conffile instead.
configure_file(config/config.yaml.in config.yaml @ONLY)
install(CODE "
  set(louhi_config \"\$ENV{DESTDIR}${CMAKE_INSTALL_FULL_SYSCONFDIR}/louhi/config.yaml\")
  if(EXISTS \"\${louhi_config}\")
    message(STATUS \"Keeping existing configuration: \${louhi_config}\")
  else()
    # file(INSTALL) applies DESTDIR itself.
    file(INSTALL \"${CMAKE_CURRENT_BINARY_DIR}/config.yaml\" DESTINATION \"${CMAKE_INSTALL_FULL_SYSCONFDIR}/louhi\")
  endif()")
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  configure_file(packaging/louhi.service.in louhi.service @ONLY)
  # systemd reads units from <prefix>/lib/systemd/system, never lib64 or a multiarch libdir.
  install(FILES ${CMAKE_CURRENT_BINARY_DIR}/louhi.service DESTINATION lib/systemd/system)
endif()

if(LOUHI_BUILD_TESTING)
  find_package(GTest 1.14 CONFIG REQUIRED)
  add_subdirectory(louhi/test)
endif()

if(LOUHI_BUILD_FUZZING)
  add_subdirectory(louhi/fuzz)
endif()
