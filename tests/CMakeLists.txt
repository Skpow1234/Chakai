# Unit tests (label "unit"): the runtime objects + tests/fakes/kuchi_fake.c, never libkuchi.
# Kuchi's *header* still comes from the fetched Kuchi target, so the fake cannot drift.
# Integration test (label "integration"): the real counter demo inside a pseudo-terminal.

set(CHAKAI_KUCHI_INCLUDE_DIRS $<TARGET_PROPERTY:Kuchi::kuchi,INTERFACE_INCLUDE_DIRECTORIES>)

# Registers every TEST(name) of tests/<suite>.c as its own CTest test "<suite>.<name>".
function(chakai_add_unit_test suite)
  add_executable(${suite}
    ${suite}.c
    fakes/kuchi_fake.c
    $<TARGET_OBJECTS:chakai_objs>)
  target_include_directories(${suite} PRIVATE
    ${PROJECT_SOURCE_DIR}/include
    ${PROJECT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/fakes
    ${CHAKAI_KUCHI_INCLUDE_DIRS})
  target_compile_definitions(${suite} PRIVATE
    CHAKAI_EXPECT_MAJOR=${PROJECT_VERSION_MAJOR}
    CHAKAI_EXPECT_MINOR=${PROJECT_VERSION_MINOR}
    CHAKAI_EXPECT_PATCH=${PROJECT_VERSION_PATCH})
  chakai_configure_target(${suite})

  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/${suite}.c)
  file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/${suite}.c _cases REGEX "^TEST\\(")
  foreach(_line IN LISTS _cases)
    string(REGEX REPLACE "^TEST\\(([A-Za-z0-9_]+)\\).*$" "\\1" _case "${_line}")
    add_test(NAME ${suite}.${_case} COMMAND ${suite} ${_case})
    set_tests_properties(${suite}.${_case} PROPERTIES LABELS unit TIMEOUT 30)
  endforeach()
endfunction()

chakai_add_unit_test(test_loop)
chakai_add_unit_test(test_args)
chakai_add_unit_test(test_term)
chakai_add_unit_test(test_key)
chakai_add_unit_test(test_resize)
chakai_add_unit_test(test_quit)
chakai_add_unit_test(test_cmd)
chakai_add_unit_test(test_timeout)
chakai_add_unit_test(test_msg)
chakai_add_unit_test(test_view)
chakai_add_unit_test(test_status)

# POSIX pseudo-terminal integration test. Linux only for now; the Windows console
# backend has no automated tty test (see docs/development.md).
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT CMAKE_CROSSCOMPILING AND TARGET counter)
  add_executable(test_counter_pty test_counter_pty.c)
  chakai_configure_target(test_counter_pty)
  find_library(CHAKAI_UTIL_LIBRARY util) # openpty(): separate libutil on glibc < 2.34
  if(CHAKAI_UTIL_LIBRARY)
    target_link_libraries(test_counter_pty PRIVATE ${CHAKAI_UTIL_LIBRARY})
  endif()
  add_dependencies(test_counter_pty counter)
  foreach(_scenario keys_and_resize quit_esc quit_ctrl_c not_a_tty)
    add_test(NAME test_counter_pty.${_scenario}
             COMMAND test_counter_pty $<TARGET_FILE:counter> ${_scenario})
    set_tests_properties(test_counter_pty.${_scenario} PROPERTIES LABELS integration TIMEOUT 60)
  endforeach()
endif()
