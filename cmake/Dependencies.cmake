# cmake/Dependencies.cmake
# Upstream dependencies, fetched by git tag. Override a tag with
# -DKUCHI_TAG=... / -DIRODORI_TAG=..., or use a local checkout with
# -DFETCHCONTENT_SOURCE_DIR_KUCHI=... / -DFETCHCONTENT_SOURCE_DIR_IRODORI=...
include(FetchContent)

set(KUCHI_TAG "v0.1.0" CACHE STRING "Kuchi git tag to fetch (use a vX.Y.Z tag once released)")
FetchContent_Declare(kuchi
  GIT_REPOSITORY https://github.com/Skpow1234/Kuchi.git
  GIT_TAG        ${KUCHI_TAG})
FetchContent_MakeAvailable(kuchi)   # provides Kuchi::kuchi

set(IRODORI_TAG "v0.1.0" CACHE STRING "Irodori git tag to fetch (use a vX.Y.Z tag once released)")
FetchContent_Declare(irodori
  GIT_REPOSITORY https://github.com/Skpow1234/Irodori.git
  GIT_TAG        ${IRODORI_TAG})
FetchContent_MakeAvailable(irodori) # provides Irodori::irodori
