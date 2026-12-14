# Source audit for the view allocation policy (docs/contract.md, "View allocation policy"):
# the only heap use in src/ and include/ is the frame buffer in src/chakai_view.c, with exactly
# one growth site (realloc) and one release site (free). Anything else fails this test, so a new
# allocation has to be a conscious change of the policy (update this script and the docs).
#
#   cmake -DROOT=<repo root> -P audit_alloc.cmake
if(NOT ROOT)
  message(FATAL_ERROR "audit_alloc.cmake: ROOT is required")
endif()

set(_pattern "(^|[^A-Za-z0-9_])(malloc|calloc|realloc|free|strdup|strndup|posix_memalign|aligned_alloc)[ \t]*\\(")
file(GLOB _files "${ROOT}/src/*.c" "${ROOT}/src/*.h" "${ROOT}/include/chakai/*.h")
if(NOT _files)
  message(FATAL_ERROR "no sources found under ${ROOT}")
endif()

set(_problems "")
set(_view_realloc 0)
set(_view_free 0)
foreach(_f IN LISTS _files)
  get_filename_component(_name "${_f}" NAME)
  file(STRINGS "${_f}" _lines)
  foreach(_line IN LISTS _lines)
    string(STRIP "${_line}" _s)
    if(_s MATCHES "^(/\\*|\\*|//)")
      continue() # a comment line
    endif()
    if(_line MATCHES "${_pattern}")
      set(_call "${CMAKE_MATCH_2}")
      if(_name STREQUAL "chakai_view.c" AND _call STREQUAL "realloc")
        math(EXPR _view_realloc "${_view_realloc} + 1")
      elseif(_name STREQUAL "chakai_view.c" AND _call STREQUAL "free")
        math(EXPR _view_free "${_view_free} + 1")
      else()
        string(APPEND _problems "  ${_name}: ${_call}( -> ${_s}\n")
      endif()
    endif()
  endforeach()
endforeach()

if(NOT _view_realloc EQUAL 1)
  string(APPEND _problems "  chakai_view.c: expected exactly 1 realloc site, found ${_view_realloc}\n")
endif()
if(NOT _view_free EQUAL 1)
  string(APPEND _problems "  chakai_view.c: expected exactly 1 free site, found ${_view_free}\n")
endif()
if(_problems)
  message(FATAL_ERROR "heap use outside the audited frame buffer:\n${_problems}")
endif()
message(STATUS "audit ok: the frame buffer is the only heap user (1 realloc, 1 free)")
