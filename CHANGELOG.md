# Changelog

All notable changes to this project are documented here. Versions follow the
policy in [docs/contract.md](docs/contract.md#versioning).

## [Unreleased]

- Initial documentation baseline
- M0 skeleton (target v0.1.0): `ChakaiProgram` + `chakai_run` (init / update / view with a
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
