# Chakai - Contract

What Chakai exposes to anything that builds on it. Derived from the layout and
API sketch in [architecture.md](architecture.md); the additions and deviations made
for v0.1.0 are listed under [Decisions (made in M0)](#decisions-made-in-m0).

## Public headers

| Header | Purpose | Stability |
|--------|---------|-----------|
| `include/chakai/chakai.h` | The whole public surface: `ChakaiProgram`, `ChakaiMsg`, `ChakaiCmd`, `ChakaiView`, `chakai_run`, `chakai_cmd_*` constructors, `chakai_view_*` functions, `ChakaiError` / `chakai_strerror`, version macros. It includes `<kuchi/kuchi.h>` (for `KuchiTerm`, `KuchiKey`, `KUCHI_MOD_*`). | experimental until v1.0.0 |

Everything under `src/` (including `chakai_internal.h`) is internal and not installed.
The public surface is meant to stay small enough to explain on one diagram.

---

## Versioning

- Tags follow the shared scheme: M0 -> `v0.1.0`, M1 -> `v0.2.0`, M2 -> `v0.3.0`,
  M3 -> `v0.4.0` (see [milestones.md](milestones.md)).
- `v1.0.0` = the success metrics in milestones.md are met and this contract is
  declared stable.
- All `0.x` releases: a minor bump **may** break the API.
- Version macros in `chakai/chakai.h`: `CHAKAI_VERSION_MAJOR`,
  `CHAKAI_VERSION_MINOR`, `CHAKAI_VERSION_PATCH`. CMake fails at configure time if
  they disagree with `project(Chakai VERSION ...)`.
- Exported CMake target: `Chakai::chakai` (the plain target `chakai` is also
  created).
- **Pinning rule:** consumers pin an exact tag (`CHAKAI_TAG`, e.g. `v0.2.0`),
  never a range.
- **Upgrade flow:** tag the upstream first, then bump the consumer's `<DEP>_TAG`
  (here `KUCHI_TAG` / `IRODORI_TAG`) and re-run the integration tests.

---

## API stability

| API group | Status | Notes |
|-----------|--------|-------|
| `ChakaiProgram` (model pointer + `init` / `update` / `view` / `free_model`) | experimental | Core of the design; shape is the most likely to survive to v1.0.0 |
| `chakai_run(const ChakaiProgram *, KuchiTerm *)` | experimental | Core entry point; `term` is a real `KuchiTerm *` (NULL = Chakai opens and closes the terminal) |
| `ChakaiMsg` (key, resize) | experimental | Flat public struct; message set grows in M1; custom app message tags arrive in M3 |
| `ChakaiCmd` and `chakai_cmd_none` / `_quit` | experimental | Commands are data; `tick` and batch are added in M1 |
| `ChakaiView`, `chakai_view_append` / `_puts` / `_size` | experimental | The frame buffer `view` writes into; allocation policy is an M2 item |
| `ChakaiError`, `chakai_strerror` | experimental | Provisional names and values |
| Extension hooks (custom msg tags, external tick / focus-routing hooks) | experimental | Planned for M3; shape not decided |
| Anything under `src/` | internal | Not part of the contract |

Everything is `experimental` until v1.0.0. `ChakaiProgram` + `chakai_run` are
the obvious core and are the last things expected to change.

---

## Conventions

- **Prefix:** public symbols use `chakai_` (types `Chakai*`, macros `CHAKAI_*`).
- **Ownership / lifetime:** the app owns the model; Chakai only passes the
  pointer to the callbacks and calls `free_model` once on exit (see
  [Decisions](#decisions-made-in-m0) for exactly when). `update` is the
  only mutator of the model. `ChakaiMsg` pointers are valid only for the
  duration of the `update` call; the `ChakaiView` pointer only for the `view` call.
- **Error handling:** functions return `int` status (0 = ok, negative =
  `ChakaiError`). Chakai's codes are its own and are not `KuchiError` values.
- **Thread safety:** the loop is single-threaded; callbacks run on the thread
  that calls `chakai_run`. Workers never paint; they may only enqueue messages
  (the enqueue API is not part of the contract yet).
- **No hidden global state, no console I/O:** all terminal I/O goes through
  Kuchi; Chakai never calls `printf` or console APIs and never calls `system()`
  from the core. One `chakai_run` at a time per process (Kuchi allows one open
  terminal per process).
- **Static library only:** source compatibility between tags is the goal
  (within the 0.x rule above); there is no ABI promise.

---

## Decisions (made in M0)

Made while implementing M0 (v0.1.0); all of them stay `experimental` and may change in a 0.x minor.
They resolve the matching items that used to be open.

- **Term ownership.** `int chakai_run(const ChakaiProgram *prog, KuchiTerm *term)`.
  `term == NULL`: Chakai calls `kuchi_open`, runs, and calls `kuchi_close`.
  `term != NULL`: the caller opened it and closes it; Chakai never opens or closes it.
  In both cases Chakai enters the alternate screen (`kuchi_enter_alt`) before the first
  frame and leaves it (`kuchi_leave_alt`) before returning, on every path. Chakai does
  not install its own signal handlers; process-level restore (`atexit`, fatal signals)
  stays Kuchi's job. `prog` is `const` (the sketch had a non-const pointer).
- **Loop order.** open, enter alt, `init`, `view` + present (first frame, before any
  input), then repeat: `kuchi_poll` -> `update` -> `view` -> `kuchi_present`.
  After an `update` that returned the quit command no further frame is drawn.
- **Model lifetime.** `update` and `view` are required; `init`, `free_model` and
  `model` itself may be `NULL`. Once the terminal is ready, `init` runs and `free_model`
  is called exactly once on every later path (quit, poll error, present error), after
  the terminal has been restored. If `chakai_run` fails before that
  (`CHAKAI_ERR_ARG`, `CHAKAI_ERR_TERM`) neither runs and the app still owns the model.
- **View output type.** The sketch's `void *out_buf` is an opaque `ChakaiView *`
  (runtime-owned, reused between frames, grows on demand up to `CHAKAI_MAX_FRAME_LEN` =
  1 MiB). `view(const void *model, ChakaiView *out)` appends a UTF-8 string with ANSI/VT
  sequences (typically produced with Irodori) using `chakai_view_append` /
  `chakai_view_puts`. The result goes to `kuchi_present(t, data, len)` **verbatim**
  (matching Kuchi v0.1.0's ANSI-string present), so clearing stale cells (`ESC[K` per
  line, `ESC[J` at the end) is the view's job. `chakai_view_size` reports Kuchi's
  current size, so the first frame already knows the terminal size. The first append
  failure is sticky: the runtime skips that frame and `chakai_run` returns the same code.
- **Message layout.** `ChakaiMsg` is a flat, public, read-only struct
  (`type`, `key`, `codepoint`, `mods`, `cols`, `rows`), no union and no pointers. Fields
  that do not belong to the message type are zero. M0 types: `CHAKAI_MSG_KEY`,
  `CHAKAI_MSG_RESIZE`. It reuses `KuchiKey` and the `KUCHI_MOD_*` bits instead of a
  parallel enum; apps already include `kuchi.h` through `chakai.h`. Ctrl+C arrives as a
  key (`KUCHI_KEY_CHAR`, `'c'`, `KUCHI_MOD_CTRL`) because Kuchi runs the terminal in raw
  mode, so a program that wants Ctrl+C to quit must handle that key itself (the `counter`
  demo does). Kuchi events that are neither key nor resize are ignored.
- **Command layout.** `ChakaiCmd` is a public struct holding a `ChakaiCmdType`
  (`CHAKAI_CMD_NONE` = 0, `CHAKAI_CMD_QUIT`). The runtime resets it to none before every
  `update`; an unknown value is treated as none. Constructors tolerate `NULL`.
- **Poll timeout.** M0 has no tick command, so the runtime always polls with
  `timeout_ms = -1` (block until an event). A `0` result (timeout) causes no `update` and
  no redraw; the loop simply polls again. The first Chakai release with a timer
  (M1, tick) will pass a finite timeout.
- **Error codes.** `ChakaiError`: `CHAKAI_OK` 0, `CHAKAI_ERR_ARG` -1 (NULL program or
  missing `update` / `view`), `CHAKAI_ERR_TERM` -2 (`kuchi_open` or `kuchi_enter_alt`
  failed), `CHAKAI_ERR_NOMEM` -3, `CHAKAI_ERR_IO` -4 (`kuchi_poll` returned negative,
  including closed input, or `kuchi_present` failed), `CHAKAI_ERR_TOO_LONG` -5 (frame over
  `CHAKAI_MAX_FRAME_LEN`). `chakai_strerror` describes them. The underlying `KuchiError` is
  not passed through; an app that needs it opens the terminal itself and passes `term`.
- **Irodori in M0.** Irodori is linked (`Chakai::chakai` links `Irodori::irodori`) but
  nothing in M0 calls it: styling in views and the Kuchi -> Irodori colour-level mapping
  are the M1 deliverable "View uses Irodori for basic styling", so the mapping function is
  **not** part of v0.1.0.
- **Build wiring.** The runtime sources are one CMake OBJECT library (`chakai_objs`);
  the static library `chakai` wraps it and links the real Kuchi and Irodori, while the unit
  tests link the same objects with `tests/fakes/kuchi_fake.c` and never `libkuchi`. Kuchi's
  header always comes from the fetched tag. Warning flags are per-target `PRIVATE`.
  Tests and examples default to ON only for a top-level build.

---

## Compatibility

Current version works with the upstream versions in the Requires table
([relations.md](relations.md#requires)):

| Chakai | Kuchi | Irodori |
|--------|-------|---------|
| v0.1.0 (M0) | >= v0.1.0 | >= v0.1.0 |

Later rows are tracked per milestone in [milestones.md](milestones.md) and
recorded in `CHANGELOG.md` as releases are cut.

---

## Open items

Contract-level decisions that are **not** made yet (the M0 ones are resolved above):

- Batch command API and the `tick` command (M1).
- Policy for allocation in `view` (no alloc vs arena scratch). The M0 frame buffer
  allocates on growth and is reused between frames; the M2 policy may change that. If it
  needs caller-supplied buffers from Irodori, which Irodori tag provides them (M2).
- Where the Kuchi -> `irodori_color_level` mapping is exposed to views (M1).
- Whether `ChakaiMsg` keeps reusing `KuchiKey` once custom message tags exist (M3).
- Shape of the M3 extension hooks (custom message tags, external tick source,
  optional focus-routing filter).
- Thread-safe message enqueue API for worker threads (not planned before it is
  designed).
- Running with a caller-owned terminal that must stay on the main screen (Chakai always
  uses the alternate screen in v0.1.0).
