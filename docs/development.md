# Chakai - Local development

How to build, test and run Chakai locally. See [architecture.md](architecture.md) for the layout.

Useful CMake options: `CHAKAI_WARNINGS_AS_ERRORS` (default OFF), `CHAKAI_BUILD_TESTS` and
`CHAKAI_BUILD_EXAMPLES` (default ON only when Chakai is the top-level project, so consumers
that fetch Chakai build just the library). Build outputs: the static library `chakai`
(alias `Chakai::chakai`) and, with examples on, the `counter` and `static_menu` demos
(`build-linux/counter`, `build-linux/static_menu`; run them in a real terminal). Soak options (Linux
tests): `CHAKAI_SOAK_SHORT_SECONDS` (default 20, the run in the `integration` label), `CHAKAI_SOAK_SECONDS`
(default 0 = off; the full run, label `soak`) and `CHAKAI_SOAK_CSV_DIR`; see [Soak test](#soak-test).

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

They are resolved with CMake `FetchContent` by git tag. `cmake/Dependencies.cmake`:

```cmake
# cmake/Dependencies.cmake
include(FetchContent)
set(KUCHI_TAG "v0.2.0" CACHE STRING "Kuchi git tag to fetch (use a vX.Y.Z tag once released)")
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
  the command line, e.g. `-DKUCHI_TAG=v0.2.0`.
- **Bootstrap rule:** until the first tag of a dependency exists, the default
  pin is `main`. This is temporary; switch the default to the tag as soon as it
  exists. The pinned tags exist: Kuchi `v0.2.0` (the first with `kuchi_open_ex`, needed since Chakai v0.3.1) and
Irodori `v0.1.0`.
- **Private upstream repos:** `FetchContent` needs git to be able to clone Kuchi and
  Irodori. If they are not public, an anonymous container (the Podman image, a CI runner)
  cannot clone them; clone the tags next to the repo (or inside an ignored `build-*`
  folder) and use the `FETCHCONTENT_SOURCE_DIR_*` overrides below, or give CI a read token
  (see `.github/workflows/ci.yml`).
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
| Unit | `unit` | no terminal, no network peers | update/view loop, quit/timeout/resize handling, command constructors, view buffer, tick (timing on a virtual clock, poll timeouts, the pending-tick table), batch, the color-level mapping and styled view text, all driven through `kuchi_fake` (plus `test_clock` for the real clock); since M2 also message timestamps, the start-up command, the update pure paths (including the demos' `update()` called directly), the allocation-counting `test_view_alloc` (GNU ld `--wrap`, Linux), the source audit `audit.*` and the compile-time `lint.*` checks; since v0.3.1 also `test_run_ex` (run options and the controlling-terminal mode against the fake) |
| Integration | `integration` | real Kuchi and a real tty | the demos (`counter` and `static_menu`) run through the real runtime; `test_counter_pty` and `test_demos_pty` create their own pseudo-terminal, so they need no tty on the host (Linux only); since M2 also the short soak (`test_soak_pty.short`, 20 s) and its leak control run (12 s); since v0.3.1 also `test_pipe_pty` (3 scenarios: `chakai_run_ex` in controlling-tty mode with stdin and stdout as pipes, the default mode failing on pipes, and no controlling terminal) |
| Soak | `soak` | real Kuchi, a pty, 30+ minutes | `test_soak_pty.full`, only registered with `-DCHAKAI_SOAK_SECONDS=<n>`; never part of `unit` or `integration` |

Run them with `ctest -L unit` and `ctest -L integration`. Each `TEST(...)` case of a
`tests/test_*.c` file is its own CTest test named `<file>.<case>` (CMake scans the sources for
them); run one with `ctest -R test_quit.quit_ends_the_loop_with_ok` or run a file's executable
directly with the case name as its argument.

Unit tests are built from the runtime objects plus `tests/fakes/kuchi_fake.c`; they never link
libkuchi. To check flakiness of the integration tests: `ctest -L integration --repeat until-fail:20`
(one `static_menu` scenario waits for the demo's own 1.5 s status tick, so a pass over the demos takes about 2 s;
with the two soak tests of M2 a full `integration` pass takes about 35 s, so 20 repeats take about 12 minutes).

Sanitizers: configure a separate build directory with
`-DCMAKE_C_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined" -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"`.
The soak tests set `ASAN_OPTIONS=detect_stack_use_after_return=0` themselves (ASan's fake stack
otherwise makes RSS creep and reads as a leak); `test_view_alloc` works under ASan too.

### Soak test

`tests/soak_app.c` is a Chakai program made to run for a long time (a repeating tick started by
`chakai_run_with_init_cmd`, tick arm / cancel churn, keys, resizes, styled output and periodic 150 KB
frames) and `tests/soak_pty.c` drives it on the **real Kuchi** inside a pseudo-terminal: it sends a key
every 100 ms, resizes and switches big frames on every `seconds / 10` s (3..60), samples `VmRSS`,
`VmHWM` and `VmData` from `/proc/<pid>/status` every second (every 10 s for runs over a minute), prints
the curve and checks it is flat (median RSS of the last third of the post-warm-up samples at most 512 kB
above the first third), that the app kept ticking, and that it exits 0 on `q` with the terminal modes
restored.

```powershell
# the short run (20 s) is part of the integration label
podman run --rm -v "${PWD}:/work/Chakai" -w /work/Chakai chakai-dev bash -c "cmake -S . -B /tmp/b -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build /tmp/b && ctest --test-dir /tmp/b -R test_soak_pty -V"

# the full 30-minute run (label soak, off by default); write the curve to a mounted folder
podman run -d --name chakai-soak -v "${env:TEMP}\chakai-soak:/out" -v "${PWD}:/work/Chakai" -w /work/Chakai chakai-dev bash -c "cmake -S . -B /tmp/s -G Ninja -DCMAKE_BUILD_TYPE=Release -DCHAKAI_SOAK_SECONDS=1800 -DCHAKAI_SOAK_CSV_DIR=/out && cmake --build /tmp/s && ctest --test-dir /tmp/s -L soak -V | tee /out/chakai-soak.log"
podman logs -f chakai-soak
```

Run the soak against a Release (optimized) build; build in `/tmp` inside the container as above (the
mount is only for sources and the output folder). The harness can also be run by hand:
`soak_pty <path-to-soak_app> <seconds> [--sample S] [--tick-ms N] [--tolerance-kb K] [--csv file]`.
`test_soak_pty.detects_a_deliberate_leak` is the control: the app leaks on purpose and the harness
must report exactly the memory growth.

### Fakes

Fakes replace upstream behavior, never upstream headers: the Kuchi header always
comes from the fetched Kuchi tag, so there is no drift.

| Fake | Replaces upstream behavior | Minimal subset it must provide | Path |
|------|----------------------------|--------------------------------|------|
| `kuchi_fake` | In-memory Kuchi: a scripted queue of key / resize events (plus timeouts, early wake-ups and poll errors) goes in; events can be given an arrival time on a virtual clock that `kuchi_poll` advances and that stands in for Chakai's real clock, and every poll's timeout is logged, so tick timing is tested without sleeping; presented frames are captured; open / close / alt-screen calls are recorded in a call log; open, controlling-terminal open, enter-alt and present failures can be injected | The Kuchi functions Chakai's runtime calls: `kuchi_open` / `kuchi_open_ex` / `kuchi_close` (open / restore), `kuchi_poll` (poll event), `kuchi_present`, `kuchi_size`, `kuchi_color_level` (caps); plus `kuchi_enter_alt` / `kuchi_leave_alt` (the runtime calls them) | `tests/fakes/kuchi_fake.c` (+ `kuchi_fake.h` for the test-side script/inspect API) |

Since the controlling-terminal option (patch release v0.3.1), `kuchi_fake` also provides `kuchi_open_ex`: it logs the
call (`open_ex`), records the flags it was given (`kuchi_fake_last_open_flags`, `kuchi_fake_open_ex_count`;
`kuchi_fake_open_count` still counts only `kuchi_open`), can fail the controlling-terminal open
(`kuchi_fake_fail_open_ex`), and models stdin / stdout being pipes (`kuchi_fake_set_stdio_is_tty(0)`: `kuchi_open`
then fails with `KUCHI_ERR_NOT_TTY` while the controlling-terminal open still works). Flags 0 (or NULL options)
behave like `kuchi_open`; `KUCHI_OPEN_FDS` is refused (Chakai does not use it). So the new entry point is unit-tested
without a terminal (`test_run_ex`); the real path is covered by an `integration` test (`test_pipe_pty`) that runs
`tests/pipe_app.c` with stdin and stdout redirected to pipes and a pseudo-terminal as the controlling terminal.

When the script runs out, a blocking `kuchi_poll` returns `KUCHI_ERR_IO` (closed input), so a program that
forgets to quit fails instead of hanging; a poll with a finite timeout (a pending tick) lets virtual time pass
and returns 0, at most 2000 times, then fails the same way. Call `kuchi_fake_reset()` at the start of every case.

Irodori is pure (no I/O), so it is **not** faked; unit tests use the real
Irodori fetched at the pinned tag.

### What cannot run in a container

- The `integration` tests (real tty). A plain container has no interactive
  terminal unless started with `-it`, and CI without a tty cannot run them.
- Windows backends of Kuchi (ConPTY / VT on Windows); run those natively.

## Podman

Containerfile: `Containerfile` (gcc 15, cmake, ninja, gdb). Build once:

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
