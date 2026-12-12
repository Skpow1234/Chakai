# Chakai - Local development

How to build, test and run Chakai locally. The commands assume the project
has a `CMakeLists.txt` (planned; see [architecture.md](architecture.md) for the layout).

## Quick start (this repo only)

Clone only this repo. Dependencies are fetched automatically by git tag.

```powershell
git clone https://github.com/Skpow1234/Chakai.git
cd Chakai
```

Native Windows (gcc / MinGW):

```powershell
cmake -S . -B build-win -G "MinGW Makefiles"
cmake --build build-win
ctest --test-dir build-win -L unit --output-on-failure
```

Native Windows (MSVC, from "Developer PowerShell for VS"):

```powershell
cmake -S . -B build-msvc
cmake --build build-msvc --config Debug
ctest --test-dir build-msvc -C Debug -L unit --output-on-failure
```

Linux with Podman (gcc):

```powershell
podman build -t chakai-dev -f Containerfile .
podman run --rm -it -v "${PWD}:/work/Chakai" -w /work/Chakai chakai-dev bash
# inside the container
cmake -S . -B build-linux -G Ninja
cmake --build build-linux
ctest --test-dir build-linux -L unit --output-on-failure
```

Use a separate build folder per environment (`build-win`, `build-linux`,
`build-msvc`) so CMake caches do not clash.

## Dependencies

Chakai's dependencies, kinds and minimum versions are listed in
[relations.md](relations.md#requires). Both (Kuchi, Irodori) are hard
dependencies of the core.

They are resolved with CMake `FetchContent` by git tag. Planned
`cmake/Dependencies.cmake`:

```cmake
# cmake/Dependencies.cmake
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
```

- One CACHE variable per dependency: `KUCHI_TAG`, `IRODORI_TAG`. Override on
  the command line, e.g. `-DKUCHI_TAG=v0.1.0`.
- **Bootstrap rule:** until the first tag of a dependency exists, the default
  pin is `main`. This is temporary; switch the default to the tag as soon as it
  exists.
- Optional dependencies would be separate optional targets using
  `CHAKAI_WITH_<DEP>` options (default OFF) and are never required to build the
  core. Chakai currently has none.

## Working on several repos at once

The Foundation folder (`C:\Users\Juan\Desktop\Foundation\`) is only a local
convenience. Nothing in this repo requires it or any sibling checkout.

To build Chakai against local checkouts of its upstream instead of the fetched
tags, use CMake's built-in override (no custom code):

```powershell
# native
cmake -S . -B build-win -G "MinGW Makefiles" `
  -DFETCHCONTENT_SOURCE_DIR_KUCHI=../Kuchi `
  -DFETCHCONTENT_SOURCE_DIR_IRODORI=../Irodori
```

Inside Podman, mount the parent folder and point at `/work/<Name>`:

```powershell
podman run --rm -it -v "$((Resolve-Path ..).Path):/work" -w /work/Chakai chakai-dev bash
# inside the container
cmake -S . -B build-linux -G Ninja -DFETCHCONTENT_SOURCE_DIR_KUCHI=/work/Kuchi -DFETCHCONTENT_SOURCE_DIR_IRODORI=/work/Irodori
```

Offline: add `-DFETCHCONTENT_FULLY_DISCONNECTED=ON` together with the override
flags.

Keep personal overrides in `CMakeUserPresets.json` (gitignored):

```json
{
  "version": 3,
  "configurePresets": [
    {
      "name": "local-stack",
      "inherits": "default",
      "cacheVariables": {
        "FETCHCONTENT_SOURCE_DIR_KUCHI": "../Kuchi",
        "FETCHCONTENT_SOURCE_DIR_IRODORI": "../Irodori"
      }
    }
  ]
}
```

(`inherits` assumes a committed `default` preset in `CMakePresets.json`; drop it
if none exists.)

Release flow: tag the upstream (Kuchi / Irodori) -> bump `KUCHI_TAG` /
`IRODORI_TAG` here -> run the integration tests.

## Standalone mode

Cloning this one repo is enough to configure, build and run the unit tests.
Upstream headers (and, for Irodori, the real code) are fetched at the pinned tag.

| Tier | CTest label | Needs | Tests |
|------|-------------|-------|-------|
| Unit | `unit` | no terminal, no network peers | update/view loop, quit/tick/resize handling, command dispatch, all driven through `kuchi_fake` |
| Integration | `integration` | real Kuchi and a real tty | the two demos, `counter` and `static_menu`, run through the real runtime on a real terminal |

Run them with `ctest -L unit` and `ctest -L integration`.

### Fakes

Fakes replace upstream behavior, never upstream headers: the Kuchi header always
comes from the fetched Kuchi tag, so there is no drift.

| Fake | Replaces upstream behavior | Minimal subset it must provide | Planned path |
|------|----------------------------|--------------------------------|--------------|
| `kuchi_fake` | In-memory Kuchi: a scripted queue of key / resize events goes in; presented frames are captured; open / restore calls are recorded | The Kuchi functions Chakai's runtime calls: `kuchi_open` / `kuchi_close` (open / restore), `kuchi_poll` (poll event), `kuchi_present`, `kuchi_size`, `kuchi_color_level` (caps); plus `kuchi_enter_alt` / `kuchi_leave_alt` if the runtime calls them | `tests/fakes/kuchi_fake.c` (+ `.h` for the test-side script/inspect API) |

Irodori is pure (no I/O), so it is **not** faked; unit tests use the real
Irodori fetched at the pinned tag.

### What cannot run in a container

- The `integration` tests (real tty). A plain container has no interactive
  terminal unless started with `-it`, and CI without a tty cannot run them.
- Windows backends of Kuchi (ConPTY / VT on Windows); run those natively.

## Podman

Containerfile: `Containerfile` (gcc 14, cmake, ninja, gdb). Build once:

```powershell
podman build -t chakai-dev -f Containerfile .
```

Run from the root of this repo in PowerShell. Mount only this repo for the
standalone flow (see Quick start), or mount the parent folder to use local
upstream checkouts:

```powershell
podman run --rm -it -v "$((Resolve-Path ..).Path):/work" -w /work/Chakai chakai-dev bash

# inside the container
cmake -S . -B build-linux -G Ninja -DFETCHCONTENT_SOURCE_DIR_KUCHI=/work/Kuchi -DFETCHCONTENT_SOURCE_DIR_IRODORI=/work/Irodori
cmake --build build-linux
ctest --test-dir build-linux -L unit --output-on-failure
```

Omit the two `-DFETCHCONTENT_SOURCE_DIR_*` flags to build against the fetched tags.
Use `-it` to run the demos or `integration` tests, which need a tty.

If the mount is empty, run `podman machine start` first and make sure the repo
is under a folder shared with the Podman machine (`C:\Users\...` by default).

## Native Windows (gcc / MSVC)

Install a gcc toolchain (WinLibs build of MinGW-w64):

- Download: <https://winlibs.com/> (pick a UCRT, POSIX threads build)
- Or with winget: `winget install BrechtSanders.WinLibs.POSIX.UCRT`
- Alternative: MSYS2, <https://www.msys2.org/>

Open a new terminal so `gcc` is on `PATH`, then:

```powershell
gcc --version
cmake -S . -B build-win -G "MinGW Makefiles"
cmake --build build-win
ctest --test-dir build-win -L unit --output-on-failure
```

MSVC is also supported (see [tech-stack.md](tech-stack.md)); use the
"Developer PowerShell for VS" and `cmake -S . -B build-msvc`.
