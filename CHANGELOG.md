# Changelog

All notable changes to this project are documented here. Versions follow the
policy in [docs/contract.md](docs/contract.md#versioning).

## [Unreleased]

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
