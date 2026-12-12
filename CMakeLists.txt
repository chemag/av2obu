# CMakeLists files in this project can
# refer to the root source directory of the project as ${MAIN_SOURCE_DIR} and
# to the root binary directory of the project as ${MAIN_BINARY_DIR}.
cmake_minimum_required(VERSION 3.10)

# https://cmake.org/cmake/help/v3.0/command/project.html
project(av2obu VERSION 0.1)

# std::make_ptr requires C++14
set(CMAKE_CXX_STANDARD 14)

# clang-tidy: run as "make tidy" (not part of the normal build)
#
# The checks come from .clang-tidy in the source root, not from a -checks
# argument here, so that an editor reading the same file reports the same
# findings. Without either, clang-tidy enables nothing and exits with
# "Error: no checks enabled", which is what this target used to do.
#
# Only the .cc files are listed. Headers are analysed as part of the
# translation units that include them, selected by HeaderFilterRegex;
# passing a header directly has no entry in the compilation database.
#
# The target is called "av2obu-tidy" so that it does not collide with other
# projects' tidy targets when av2obu is added as a subproject (target names
# are global in CMake). "make tidy" is kept as an alias only when av2obu is
# the top-level project. Sources are found from PROJECT_SOURCE_DIR (this
# project), not CMAKE_SOURCE_DIR (the top-level one). The compilation
# database is always written to the top-level CMAKE_BINARY_DIR.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
find_program(CLANG_TIDY_EXE NAMES clang-tidy)
if(CLANG_TIDY_EXE)
  file(GLOB_RECURSE ALL_CXX_SOURCES
    ${PROJECT_SOURCE_DIR}/src/*.cc
  )
  add_custom_target(av2obu-tidy
    COMMAND ${CLANG_TIDY_EXE}
      -p ${CMAKE_BINARY_DIR}
      -quiet
      ${ALL_CXX_SOURCES}
    COMMENT "Running clang-tidy on av2obu..."
    VERBATIM
  )
  if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
    add_custom_target(tidy DEPENDS av2obu-tidy)
  endif()
endif()
if(WIN32)
  # Designated initializers throughout project requires C++20 on windows
  set(CMAKE_CXX_STANDARD 20)
  if (CMAKE_CXX_COMPILER_ID MATCHES "MSVC")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /std:c++20")
  else()
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++20")
  endif()
else()
  set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++14")
endif()

# Set debug flags for both C and C++ with gcc and clang (MSVC keeps its own
# defaults)
if(NOT MSVC)
  set(COMMON_DEBUG_FLAGS "-g -O0 -Wall -Wextra -Wunused-parameter -Wshadow -Wformat -Wextra-semi -Wsign-conversion -Werror")
  # Only Clang (incl. AppleClang) has -Wextra-semi-stmt
  if (CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    set(COMMON_DEBUG_FLAGS "${COMMON_DEBUG_FLAGS} -Wextra-semi-stmt")
  endif()
  set(CMAKE_C_FLAGS_DEBUG "${COMMON_DEBUG_FLAGS}")
  set(CMAKE_CXX_FLAGS_DEBUG "${COMMON_DEBUG_FLAGS}")
endif()

# Ensure CMake honors normal variable values when calling option()
if(POLICY CMP0077)
  cmake_policy(SET CMP0077 NEW)
endif()

# Recurse into source code subdirectories.
add_subdirectory(src)
add_subdirectory(tools)
option(BUILD_AV2_TESTS "Build av2 gtests" ON)
if(BUILD_AV2_TESTS)
  enable_testing()
  add_subdirectory(test)
endif()

# install targets
include(GNUInstallDirs)
install(TARGETS av2obu
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
)
install(TARGETS av2obu-bin
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
install(DIRECTORY include/
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/av2obu
    FILES_MATCHING PATTERN "*.h"
)
