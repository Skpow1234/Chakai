# Changelog

All notable changes to this project are documented here. Versions follow the
policy in [docs/contract.md](docs/contract.md#versioning).

## [Unreleased]

## [0.3.1] - 2026-12-14

Additive patch release (no break: `chakai_run`, `chakai_run_with_init_cmd` and every other existing signature and
behavior are unchanged, and the 0.3.0 tests pass unmodified). It is not part of M3 / v0.4.0, which stays
"Extension points".

- Controlling-terminal option (experimental, provisional names), requested by Yomi (`cmd | yomi`):
  - `ChakaiOptions { ChakaiTermMode term_mode; ChakaiInitCmdFn init_cmd; }` and
    `int chakai_run_ex(const ChakaiProgram *prog, const ChakaiOptions *opts)`. Zero-initialized options (or a NULL
    pointer) are exactly `chakai_run(prog, NULL)`. `init_cmd` is the start-up command of
    `chakai_run_with_init_cmd`; both older entry points and the new one share one internal run path.
  - `ChakaiTermMode`: `CHAKAI_TERM_DEFAULT` (= 0, `kuchi_open` semantics) and `CHAKAI_TERM_CONTROLLING_TTY`
    (`kuchi_open_ex` with `KUCHI_OPEN_CONTROLLING_TTY`: the UI and the input use the controlling terminal while
    stdin / stdout may be pipes and are never touched).
  - Failure: a controlling terminal that cannot be opened returns `CHAKAI_ERR_TERM` (nothing runs, not even the
    start-up command, the app keeps the model); an unknown `term_mode` returns `CHAKAI_ERR_ARG`. Chakai never
    exits the process. The options carry no caller-owned terminal (left open, see `docs/contract.md`).
- Requires: the Kuchi pin (`KUCHI_TAG`) is raised from v0.1.0 to v0.2.0 (`kuchi_open_ex`); Irodori stays v0.1.0.
- Version macros and CMake VERSION are 0.3.1.
- Tests: `kuchi_fake` gained `kuchi_open_ex` (logs `open_ex`, records the flags, `kuchi_fake_fail_open_ex`,
  `kuchi_fake_set_stdio_is_tty`); 22 new `unit` cases in `tests/test_run_ex.c` (239 in total: default mode
  identical to `chakai_run`, controlling-tty mode and its flag, pipes, open failures, nothing runs on failure,
  start-up command once, NULL / invalid options, zero-option regression) and 3 new `integration` cases in
  `tests/test_pipe_pty.c` (18 in total) that run `tests/pipe_app.c` through `chakai_run_ex` on the real Kuchi with
  stdin and stdout as pipes and a pseudo-terminal as the controlling terminal.
- Docs: `docs/contract.md` moves the option from planned to implemented (names stay provisional);
  `docs/milestones.md`, `docs/roadmap.md` (row Done), `docs/relations.md`, `docs/development.md`,
  `docs/architecture.md` and the README follow.
- Not covered: MSVC / Windows was not built or run (Kuchi's `CONIN$` / `CONOUT$` path is not exercised), and no
  real terminal emulator was tried by hand. Verified with gcc 15 in Podman (Debug `-Werror`, Release with
  `-D_FORTIFY_SOURCE=2`, ASan + UBSan) against the real Kuchi v0.2.0 and Irodori v0.1.0 tags.

## [0.3.0] - 2026-12-14

- M2 hardening:
  - Update-only mutation: documented in `docs/contract.md` and a new review checklist with sample
    greps, `docs/review-checklist.md`; compile-time tests (`lint.*`) show a conforming program
    compiles and that a view writing its `const` model, a view with a mutable model pointer and an
    `update` writing the message are rejected by the compiler.
  - View allocation policy: the frame buffer is the arena. The runtime reserves the new
    `CHAKAI_VIEW_PREALLOC` (16 KiB) outside `view`, grows only past the high-water mark and never shrinks,
    so steady-state `view` calls make no heap call; `chakai_view.c` is the only file in `src/` that touches
    the heap. Enforced by `test_view_alloc` (an allocation-counting interposer built with GNU ld `--wrap`,
    Linux) and the `audit.*` source audit.
  - Tick / command semantics (requested by the Todomari contract): every message now carries
    `ChakaiMsg.time_ms` (delivery time on Chakai's monotonic clock, appended field) and
    `int64_t chakai_now_ms(void)` reads that clock; `chakai_run_with_init_cmd(prog, init_cmd, term)` and
    `ChakaiInitCmdFn` let a program return a command (for example a tick) from its start-up, run after
    `init` and before the first frame. `chakai_run` is unchanged and equals the new function with a NULL
    callback; a separate function was chosen over a new `ChakaiProgram` member so positional initializers
    keep compiling without warnings.
  - Soak: `tests/soak_app.c` and the pty harness `tests/soak_pty.c` run a real Chakai program on the real
    Kuchi, sample `VmRSS` / `VmHWM` / `VmData` and check that memory is flat. A 20 s run is part of the
    `integration` label (plus a control run that must detect a deliberate leak); the full run is label
    `soak`, off by default, enabled with `-DCHAKAI_SOAK_SECONDS=1800`. One 30-minute run passed (RSS 2040 kB
    from t = 70 s to the end, 0 kB growth); details in `docs/milestones.md`.
  - Tests: 55 new `unit` cases (217 in total: timestamps 8, start-up command 10, update pure paths 7,
    counter and static_menu `update` called directly 7 + 7, allocation interposer 11, source audit 1,
    compile-time lint 4) and 2 new `integration` cases (15 in total). The M0 / M1 tests are unchanged.
  - Docs: `contract.md` records the M2 decisions and open items; `milestones.md` ticks M2 with the verified
    note (gcc 15, Linux only); `development.md` explains the soak and the sanitizer notes.
  - Requires: unchanged. Kuchi v0.1.0 and Irodori v0.1.0 are enough for M2 and M3 (the soak runs on the real
    Kuchi v0.1.0); the earlier "Kuchi >= v0.3.0" rows were wrong. Kuchi's own hardening (terminal restore
    after abnormal exit, input caps) is Kuchi M2, to be released as Kuchi v0.4.0 (Kuchi v0.2.0 is the
    controlling-tty release, its M1 is v0.3.0): a note, not a requirement.
  - Version macros and CMake VERSION are 0.3.0.
  - Not covered: MSVC / Windows was not built or run, there was no soak of the real demos, and no real
    terminal emulator was tried by hand.

## [0.2.0] - 2026-12-14

- M1 commands + second demo:
  - Tick command: `chakai_cmd_tick(c, id, after_ms)` (one-shot) delivers `CHAKAI_MSG_TICK` (new
    `ChakaiMsg.id`); `chakai_cmd_tick_cancel`; re-arming an id replaces it. The poll timeout is now
    derived from the earliest pending tick (`-1` with none), up to `CHAKAI_MAX_TICKS` (32) pending
    ids (`CHAKAI_ERR_FULL` beyond that); input is never starved by a 0 ms tick loop.
  - Batch commands: `chakai_cmd_batch(out, cmds, n)` (flattening, up to `CHAKAI_CMD_BATCH_MAX` = 8 items).
  - View styling with Irodori: `chakai_color_level_to_irodori` (Kuchi -> Irodori level mapping, owned
    by Chakai), `chakai_view_color_level`, `chakai_view_append_styled`; `chakai.h` now includes
    `<irodori/irodori.h>`. `counter` styles its title and footer.
  - `examples/static_menu.c`: second demo on the same `chakai_run` (arrows / Enter / `q`; a tick clears
    its status line; Enter on Quit returns a batch).
  - API notes: `ChakaiCmd` is now a union (M0 `ChakaiCmd c = {CHAKAI_CMD_QUIT};` still compiles
    warning-free); new error code `CHAKAI_ERR_FULL` (-6). Version macros and CMake VERSION are 0.2.0.
  - Tests: `kuchi_fake` gained a virtual clock (timed events, per-poll timeout log, early wake-ups);
    79 new unit cases (tick 24, poll timeout 9, tick table 8, batch 17, color level 8, styled view 10,
    clock 3; 162 `unit` in total) and 9 new pty `integration` cases for `static_menu` and the styled
    `counter` (13 in total). One M0 assertion in `test_status.c` follows the new last error code.
  - Docs: `contract.md` records the M1 decisions; M1 milestone items ticked.
  - Not covered: MSVC/Windows was not built or run (the Windows clock uses `GetTickCount64`), and no
    real terminal emulator was tried by hand.

## [0.1.0] - 2026-12-14

- Initial documentation baseline
- M0 skeleton: `ChakaiProgram` + `chakai_run` (init / update / view with a
  mutable model, first frame before input, poll -> update -> view -> present), key and resize
  messages, the quit command (leaves the alternate screen and closes the terminal on every
  path), the `ChakaiView` frame buffer (`chakai_view_append` / `_puts` / `_size`),
  `ChakaiError` / `chakai_strerror`, and version macros kept in sync with CMake.
- CMake: static library `chakai` (`Chakai::chakai`) built from an OBJECT library, Kuchi and
  Irodori fetched by tag in `cmake/Dependencies.cmake`, warnings per target
  (`CHAKAI_WARNINGS_AS_ERRORS`), tests/examples only when top-level, install rules.
- `examples/counter.c`: +/- change the count, `q` / Esc / Ctrl+C quit.
- Tests: `tests/fakes/kuchi_fake` and 83 unit cases (label `unit`) in 11 files; a pty-based
  `integration` test of the counter demo (Linux).
- CI workflow (`.github/workflows/ci.yml`): Linux gcc (unit + integration) and Windows MSVC (unit).
- Docs: `contract.md` records the M0 decisions (terminal ownership, view output type,
  message and command layout, error codes); M0 milestone items ticked.
- Not covered: MSVC/Windows was not built or run locally; Irodori is linked but unused until M1.
