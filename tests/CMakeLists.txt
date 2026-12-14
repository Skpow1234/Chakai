# Unit tests (label "unit"): the runtime objects + tests/fakes/kuchi_fake.c, never libkuchi.
# Kuchi's *header* still comes from the fetched Kuchi target, so the fake cannot drift.
# Integration test (label "integration"): the real counter demo inside a pseudo-terminal.

set(CHAKAI_KUCHI_INCLUDE_DIRS $<TARGET_PROPERTY:Kuchi::kuchi,INTERFACE_INCLUDE_DIRECTORIES>)
set(CHAKAI_IRODORI_INCLUDE_DIRS $<TARGET_PROPERTY:Irodori::irodori,INTERFACE_INCLUDE_DIRECTORIES>)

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
    ${CHAKAI_KUCHI_INCLUDE_DIRS}
    ${CHAKAI_IRODORI_INCLUDE_DIRS})
  # Irodori is pure (no I/O), so the unit tests use the real library, never a fake.
  target_link_libraries(${suite} PRIVATE Irodori::irodori)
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
# M1
chakai_add_unit_test(test_tick)
chakai_add_unit_test(test_tick_timeout)
chakai_add_unit_test(test_tick_table)
chakai_add_unit_test(test_batch)
chakai_add_unit_test(test_color_level)
chakai_add_unit_test(test_view_style)

# M2: hardening
chakai_add_unit_test(test_msg_time)
chakai_add_unit_test(test_init_cmd)
chakai_add_unit_test(test_update_pure)
chakai_add_unit_test(test_counter_update)
chakai_add_unit_test(test_menu_update)

# v0.3.1: the controlling-terminal option (ChakaiOptions, chakai_run_ex)
chakai_add_unit_test(test_run_ex)

# The view allocation policy is enforced with an allocation-counting interposer: GNU ld's --wrap
# routes every malloc / calloc / realloc / free reference of the test executable (Chakai, Irodori,
# the fake and the test) through counters. GNU/Linux only.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
  chakai_add_unit_test(test_view_alloc)
  target_link_options(test_view_alloc PRIVATE
    -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc -Wl,--wrap=free)
endif()

# Source audit: the frame buffer is the only heap user in src/ (see tests/audit_alloc.cmake).
add_test(NAME audit.heap_use_is_confined_to_the_frame_buffer
         COMMAND ${CMAKE_COMMAND} -DROOT=${PROJECT_SOURCE_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/audit_alloc.cmake)
set_tests_properties(audit.heap_use_is_confined_to_the_frame_buffer PROPERTIES LABELS unit TIMEOUT 30)

# Compile-time checks of the update-only mutation rule: a conforming sample compiles, and three
# violations are rejected by the compiler (tests/lint/model_rules.c). gcc / clang only.
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
  set(_lint_incs "${PROJECT_SOURCE_DIR}/include;${CHAKAI_KUCHI_INCLUDE_DIRS};${CHAKAI_IRODORI_INCLUDE_DIRS}")
  function(chakai_add_lint_check name expect defs match)
    add_test(NAME lint.${name}
             COMMAND ${CMAKE_COMMAND} -DCC=${CMAKE_C_COMPILER} "-DINCS=${_lint_incs}"
                     -DSRC=${CMAKE_CURRENT_SOURCE_DIR}/lint/model_rules.c
                     -DEXPECT=${expect} "-DDEFS=${defs}" "-DMATCH=${match}"
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/compile_expect.cmake)
    set_tests_properties(lint.${name} PROPERTIES LABELS unit TIMEOUT 60)
  endfunction()
  chakai_add_lint_check(a_conforming_update_and_view_compile pass "" "")
  chakai_add_lint_check(a_view_that_writes_the_model_is_rejected fail VIEW_WRITES_MODEL "read-only")
  chakai_add_lint_check(a_view_taking_a_mutable_model_is_rejected fail VIEW_TAKES_MUTABLE_MODEL
                        "incompatible pointer type")
  chakai_add_lint_check(an_update_that_writes_the_message_is_rejected fail UPDATE_WRITES_MSG "read-only")
endif()

# The real clock: the one unit test that links src/chakai_clock.c (and so no fake).
add_executable(test_clock test_clock.c ${PROJECT_SOURCE_DIR}/src/chakai_clock.c)
target_include_directories(test_clock PRIVATE
  ${PROJECT_SOURCE_DIR}/include
  ${PROJECT_SOURCE_DIR}/src
  ${CMAKE_CURRENT_SOURCE_DIR}
  ${CHAKAI_KUCHI_INCLUDE_DIRS}
  ${CHAKAI_IRODORI_INCLUDE_DIRS})
chakai_configure_target(test_clock)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/test_clock.c)
file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/test_clock.c _clock_cases REGEX "^TEST\\(")
foreach(_line IN LISTS _clock_cases)
  string(REGEX REPLACE "^TEST\\(([A-Za-z0-9_]+)\\).*$" "\\1" _case "${_line}")
  add_test(NAME test_clock.${_case} COMMAND test_clock ${_case})
  set_tests_properties(test_clock.${_case} PROPERTIES LABELS unit TIMEOUT 30)
endforeach()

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

  # M1: the static_menu demo (and the styled output of the counter) in a pseudo-terminal.
  add_executable(test_demos_pty test_demos_pty.c)
  chakai_configure_target(test_demos_pty)
  if(CHAKAI_UTIL_LIBRARY)
    target_link_libraries(test_demos_pty PRIVATE ${CHAKAI_UTIL_LIBRARY})
  endif()
  add_dependencies(test_demos_pty counter static_menu)
  foreach(_scenario select_and_tick wrap_around enter_on_quit quit_q quit_esc quit_ctrl_c
                    no_color not_a_tty)
    add_test(NAME test_demos_pty.static_menu_${_scenario}
             COMMAND test_demos_pty $<TARGET_FILE:static_menu> ${_scenario})
    set_tests_properties(test_demos_pty.static_menu_${_scenario}
                         PROPERTIES LABELS integration TIMEOUT 60)
  endforeach()
  add_test(NAME test_demos_pty.counter_styled
           COMMAND test_demos_pty $<TARGET_FILE:counter> counter_styled)
  set_tests_properties(test_demos_pty.counter_styled PROPERTIES LABELS integration TIMEOUT 60)

  # v0.3.1: chakai_run_ex on the controlling terminal while stdin / stdout are pipes (`cmd | app`).
  add_executable(pipe_app pipe_app.c)
  target_link_libraries(pipe_app PRIVATE chakai)
  chakai_configure_target(pipe_app)
  add_executable(test_pipe_pty test_pipe_pty.c)
  chakai_configure_target(test_pipe_pty)
  if(CHAKAI_UTIL_LIBRARY)
    target_link_libraries(test_pipe_pty PRIVATE ${CHAKAI_UTIL_LIBRARY})
  endif()
  add_dependencies(test_pipe_pty pipe_app)
  foreach(_scenario ui_on_the_controlling_terminal default_mode_fails_on_pipes
                    no_controlling_terminal)
    add_test(NAME test_pipe_pty.${_scenario}
             COMMAND test_pipe_pty $<TARGET_FILE:pipe_app> ${_scenario})
    set_tests_properties(test_pipe_pty.${_scenario} PROPERTIES LABELS integration TIMEOUT 60)
  endforeach()
endif()

# M2: soak. soak_app is a long-running Chakai program; soak_pty drives it in a pseudo-terminal
# and samples its memory. A short run is part of the integration label; the full run is the
# separate label `soak` and is only registered when CHAKAI_SOAK_SECONDS is set (default 0 = off):
#   cmake -S . -B build -DCHAKAI_SOAK_SECONDS=1800 && ctest --test-dir build -L soak -V
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT CMAKE_CROSSCOMPILING AND TARGET counter)
  set(CHAKAI_SOAK_SHORT_SECONDS 20 CACHE STRING "Length in seconds of the soak run in the integration label (>= 10)")
  set(CHAKAI_SOAK_SECONDS 0 CACHE STRING "Length in seconds of the full soak run (label soak); 0 disables it (1800 = 30 minutes)")
  set(CHAKAI_SOAK_CSV_DIR "" CACHE PATH "If set, the full soak run writes its RSS curve to <dir>/chakai-soak.csv")

  add_executable(soak_app soak_app.c)
  target_link_libraries(soak_app PRIVATE chakai)
  chakai_configure_target(soak_app)

  add_executable(soak_pty soak_pty.c)
  chakai_configure_target(soak_pty)
  if(CHAKAI_UTIL_LIBRARY)
    target_link_libraries(soak_pty PRIVATE ${CHAKAI_UTIL_LIBRARY})
  endif()
  add_dependencies(soak_pty soak_app)

  add_test(NAME test_soak_pty.short
           COMMAND soak_pty $<TARGET_FILE:soak_app> ${CHAKAI_SOAK_SHORT_SECONDS})
  math(EXPR _soak_short_timeout "${CHAKAI_SOAK_SHORT_SECONDS} + 120")
  # ASan's use-after-return fake stack makes RSS creep by itself (seen: ~60 kB/s, gone with this
  # option), which would read as a leak; the soak measures the program, not the sanitizer.
  set_tests_properties(test_soak_pty.short PROPERTIES LABELS integration TIMEOUT ${_soak_short_timeout}
                       ENVIRONMENT "ASAN_OPTIONS=detect_stack_use_after_return=0")

  # Control run: the harness must notice a deliberate leak (4 KiB per 20 ms tick = ~200 kB/s).
  add_test(NAME test_soak_pty.detects_a_deliberate_leak
           COMMAND soak_pty $<TARGET_FILE:soak_app> 12 --leak-bytes 4096 --expect-leak)
  set_tests_properties(test_soak_pty.detects_a_deliberate_leak PROPERTIES LABELS integration TIMEOUT 120)

  if(CHAKAI_SOAK_SECONDS GREATER 0)
    set(_soak_args $<TARGET_FILE:soak_app> ${CHAKAI_SOAK_SECONDS})
    if(CHAKAI_SOAK_CSV_DIR)
      list(APPEND _soak_args --csv ${CHAKAI_SOAK_CSV_DIR}/chakai-soak.csv)
    endif()
    add_test(NAME test_soak_pty.full COMMAND soak_pty ${_soak_args})
    math(EXPR _soak_full_timeout "${CHAKAI_SOAK_SECONDS} + 300")
    set_tests_properties(test_soak_pty.full PROPERTIES LABELS soak TIMEOUT ${_soak_full_timeout}
                         ENVIRONMENT "ASAN_OPTIONS=detect_stack_use_after_return=0")
  endif()
endif()