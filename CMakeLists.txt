cmake_minimum_required(VERSION 3.20)

project(Chakai VERSION 0.3.0 LANGUAGES C)

include(GNUInstallDirs)

# Tests and examples default to ON only when Chakai is the top-level project, so a
# consumer that fetches Chakai builds just the library.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  set(CHAKAI_IS_TOP_LEVEL ON)
else()
  set(CHAKAI_IS_TOP_LEVEL OFF)
endif()

option(CHAKAI_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(CHAKAI_BUILD_TESTS "Build the Chakai tests" ${CHAKAI_IS_TOP_LEVEL})
option(CHAKAI_BUILD_EXAMPLES "Build the Chakai examples" ${CHAKAI_IS_TOP_LEVEL})

# --- version: include/chakai/chakai.h must agree with project(VERSION) ----------------
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/include/chakai/chakai.h" _chakai_ver_lines
     REGEX "^#define CHAKAI_VERSION_(MAJOR|MINOR|PATCH) [0-9]+")
foreach(_part MAJOR MINOR PATCH)
  set(_hdr_${_part} "")
  foreach(_line IN LISTS _chakai_ver_lines)
    if(_line MATCHES "^#define CHAKAI_VERSION_${_part} ([0-9]+)")
      set(_hdr_${_part} "${CMAKE_MATCH_1}")
    endif()
  endforeach()
endforeach()
if(NOT "${_hdr_MAJOR}.${_hdr_MINOR}.${_hdr_PATCH}" STREQUAL "${PROJECT_VERSION}")
  message(FATAL_ERROR
    "CHAKAI_VERSION_* in include/chakai/chakai.h (${_hdr_MAJOR}.${_hdr_MINOR}.${_hdr_PATCH}) "
    "does not match project(VERSION ${PROJECT_VERSION}) in CMakeLists.txt")
endif()

# --- dependencies (Kuchi, Irodori) fetched by git tag ----------------------------------
include(cmake/Dependencies.cmake)

# C17 where CMake knows it (3.21+); CMake 3.20 only knows up to C11.
if(CMAKE_VERSION VERSION_LESS 3.21)
  set(CHAKAI_C_STANDARD 11)
else()
  set(CHAKAI_C_STANDARD 17)
endif()

# Standard and warnings, applied per target and never leaked to consumers.
function(chakai_configure_target tgt)
  set_target_properties(${tgt} PROPERTIES
    C_STANDARD ${CHAKAI_C_STANDARD}
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS OFF)
  if(MSVC)
    target_compile_options(${tgt} PRIVATE /W4)
    target_compile_definitions(${tgt} PRIVATE _CRT_SECURE_NO_WARNINGS)
    if(CHAKAI_WARNINGS_AS_ERRORS)
      target_compile_options(${tgt} PRIVATE /WX)
    endif()
  else()
    target_compile_options(${tgt} PRIVATE -Wall -Wextra -Wpedantic)
    if(CHAKAI_WARNINGS_AS_ERRORS)
      target_compile_options(${tgt} PRIVATE -Werror)
    endif()
  endif()
endfunction()

# --- runtime objects --------------------------------------------------------------------
# The runtime sources are compiled once, as an OBJECT library. The real static library
# below wraps them; the unit tests link these same objects with tests/fakes/kuchi_fake.c
# instead of libkuchi. Headers always come from the fetched Kuchi target.
add_library(chakai_objs OBJECT
  src/chakai_runtime.c
  src/chakai_msg.c
  src/chakai_cmd.c
  src/chakai_tick.c
  src/chakai_view.c)
target_include_directories(chakai_objs
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    $<TARGET_PROPERTY:Kuchi::kuchi,INTERFACE_INCLUDE_DIRECTORIES>
    $<TARGET_PROPERTY:Irodori::irodori,INTERFACE_INCLUDE_DIRECTORIES>)
chakai_configure_target(chakai_objs)

# --- library ----------------------------------------------------------------------------
# chakai_clock.c (the real monotonic clock) is only here: the unit tests link a fake clock instead.
add_library(chakai STATIC $<TARGET_OBJECTS:chakai_objs> src/chakai_clock.c)
add_library(Chakai::chakai ALIAS chakai)
target_include_directories(chakai
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
# Irodori is a hard dependency (linked since M0, used by the view styling helpers since M1).
target_link_libraries(chakai PUBLIC Kuchi::kuchi Irodori::irodori)
chakai_configure_target(chakai)

# --- install ----------------------------------------------------------------------------
install(TARGETS chakai
  EXPORT ChakaiTargets
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(EXPORT ChakaiTargets
  NAMESPACE Chakai::
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/Chakai)

# --- examples ---------------------------------------------------------------------------
if(CHAKAI_BUILD_EXAMPLES)
  foreach(_demo counter static_menu)
    add_executable(${_demo} examples/${_demo}.c)
    target_link_libraries(${_demo} PRIVATE chakai)
    chakai_configure_target(${_demo})
  endforeach()
endif()

# --- tests ------------------------------------------------------------------------------
if(CHAKAI_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
