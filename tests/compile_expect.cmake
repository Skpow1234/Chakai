# Compile one source file with -fsyntax-only and check the outcome.
#
#   cmake -DCC=<compiler> -DSRC=<file> -DINCS="<dir>;<dir>" [-DDEFS=<NAME>] \
#         -DEXPECT=pass|fail [-DMATCH=<regex of the expected diagnostic>] -P compile_expect.cmake
#
# EXPECT=fail passes only if the compiler rejects the file AND its diagnostic matches MATCH, so a
# missing header or a typo cannot make a "rejected" check pass by accident.
if(NOT CC OR NOT SRC OR NOT EXPECT)
  message(FATAL_ERROR "compile_expect.cmake: CC, SRC and EXPECT are required")
endif()

set(_flags -std=c17 -fsyntax-only -Wall -Wextra -Wpedantic -Werror=incompatible-pointer-types)
foreach(_inc IN LISTS INCS)
  list(APPEND _flags "-I${_inc}")
endforeach()
if(DEFS)
  list(APPEND _flags "-D${DEFS}")
endif()

execute_process(
  COMMAND ${CC} ${_flags} ${SRC}
  RESULT_VARIABLE _rc
  OUTPUT_VARIABLE _out
  ERROR_VARIABLE _err)
set(_diag "${_out}${_err}")

if(EXPECT STREQUAL "pass")
  if(NOT _rc EQUAL 0)
    message(FATAL_ERROR "expected ${SRC} to compile, but it failed:\n${_diag}")
  endif()
elseif(EXPECT STREQUAL "fail")
  if(_rc EQUAL 0)
    message(FATAL_ERROR "expected the compiler to reject ${SRC} with -D${DEFS}, but it compiled")
  endif()
  if(MATCH AND NOT _diag MATCHES "${MATCH}")
    message(FATAL_ERROR "${SRC} was rejected, but not for the expected reason (${MATCH}):\n${_diag}")
  endif()
else()
  message(FATAL_ERROR "EXPECT must be pass or fail")
endif()
