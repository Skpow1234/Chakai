# Chakai - Contract

What Chakai exposes to anything that builds on it. Derived from the layout and
API sketch in [architecture.md](architecture.md); the additions and deviations made
for v0.1.0 are listed under [Decisions (made in M0)](#decisions-made-in-m0), those for v0.2.0 under
[Decisions (made in M1)](#decisions-made-in-m1).

## Public headers

| Header | Purpose | Stability |
|--------|---------|-----------|
| `include/chakai/chakai.h` | The whole public surface: `ChakaiProgram`, `ChakaiMsg`, `ChakaiCmd`, `ChakaiView`, `chakai_run`, `chakai_cmd_*` constructors, `chakai_view_*` functions (including the Irodori styling helpers), `chakai_color_level_to_irodori`, `ChakaiError` / `chakai_strerror`, version macros. It includes `<kuchi/kuchi.h>` (for `KuchiTerm`, `KuchiKey`, `KUCHI_MOD_*`) and, since v0.2.0, `<irodori/irodori.h>` (for `IrodoriStyle`, `irodori_color_level`). | experimental until v1.0.0 |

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
| `ChakaiMsg` (key, resize, tick) | experimental | Flat public struct; the tick message and the `id` field arrived in M1; custom app message tags arrive in M3 |
| `ChakaiCmd` and `chakai_cmd_none` / `_quit` / `_tick` / `_tick_cancel` / `_batch` | experimental | Commands are data; tick, tick cancel and batch arrived in M1; the layout (a union) may still change |
| `ChakaiView`, `chakai_view_append` / `_puts` / `_size` | experimental | The frame buffer `view` writes into; allocation policy is an M2 item |
| `chakai_view_append_styled`, `chakai_view_color_level`, `chakai_color_level_to_irodori` | experimental | Irodori styling for views and the Kuchi -> Irodori level mapping (M1) |
| `ChakaiError`, `chakai_strerror` | experimental | Provisional names and values; `CHAKAI_ERR_FULL` was added in M1 |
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
  demo does). Kuchi events that are neither key nor resize are ignored. (M1 adds the tick type
  and an `id` field; see below.)
- **Command layout.** `ChakaiCmd` is a public struct holding a `ChakaiCmdType`
  (`CHAKAI_CMD_NONE` = 0, `CHAKAI_CMD_QUIT`). The runtime resets it to none before every
  `update`; an unknown value is treated as none. Constructors tolerate `NULL`. (In M1 it became
  a union with the same `type` member; see below.)
- **Poll timeout.** M0 has no tick command, so the runtime always polls with
  `timeout_ms = -1` (block until an event). A `0` result (timeout) causes no `update` and
  no redraw; the loop simply polls again. (Since M1 the timeout follows the pending ticks; see below.)
- **Error codes.** `ChakaiError`: `CHAKAI_OK` 0, `CHAKAI_ERR_ARG` -1 (NULL program or
  missing `update` / `view`), `CHAKAI_ERR_TERM` -2 (`kuchi_open` or `kuchi_enter_alt`
  failed), `CHAKAI_ERR_NOMEM` -3, `CHAKAI_ERR_IO` -4 (`kuchi_poll` returned negative,
  including closed input, or `kuchi_present` failed), `CHAKAI_ERR_TOO_LONG` -5 (frame over
  `CHAKAI_MAX_FRAME_LEN`). `chakai_strerror` describes them. The underlying `KuchiError` is
  not passed through; an app that needs it opens the terminal itself and passes `term`.
- **Irodori in M0.** Irodori is linked (`Chakai::chakai` links `Irodori::irodori`) but
  nothing in M0 calls it: styling in views and the Kuchi -> Irodori colour-level mapping
  are the M1 deliverable "View uses Irodori for basic styling", so the mapping function is
  **not** part of v0.1.0 (it is in v0.2.0, see below).
- **Build wiring.** The runtime sources are one CMake OBJECT library (`chakai_objs`);
  the static library `chakai` wraps it and links the real Kuchi and Irodori, while the unit
  tests link the same objects with `tests/fakes/kuchi_fake.c` and never `libkuchi`. Kuchi's
  header always comes from the fetched tag. Warning flags are per-target `PRIVATE`.
  Tests and examples default to ON only for a top-level build.

---

## Decisions (made in M1)

Made while implementing M1 (v0.2.0); all of them stay `experimental`. The M0 API stays source
compatible: M0 programs compile and behave as before. One exception to "nothing changes": the
error code `CHAKAI_ERR_FULL` (-6) is new, so `chakai_strerror(-6)` is no longer "unknown error".

- **Tick is a one-shot timer with an id.** `int chakai_cmd_tick(ChakaiCmd *c, int id, int after_ms)`
  (the architecture sketch had `chakai_cmd_tick(c, every_ms)` with no id and a void return).
  After `after_ms` ms (>= 0; 0 = as soon as the loop is idle) the runtime delivers one
  `CHAKAI_MSG_TICK` with `ChakaiMsg.id == id`. To repeat, `update` returns another tick; this keeps
  the app in control of drift and of stopping. `id` is any `int`. A negative `after_ms` is
  `CHAKAI_ERR_ARG` (and leaves the command "none"); a hand-built tick with a negative delay is
  ignored by the runtime. Deadlines are `now + after_ms` read from a monotonic clock when the
  command is executed (after `update` returns), on `int64_t` milliseconds, so `INT_MAX` cannot
  overflow.
- **Cancel and replace.** `int chakai_cmd_tick_cancel(ChakaiCmd *c, int id)` drops the pending tick
  `id` (no-op if none). Arming an id that is already pending replaces it (new deadline, and it
  goes behind older ticks on a tie). The "none" / "quit" constructors remain `void`.
- **Pending ticks.** At most `CHAKAI_MAX_TICKS` (32) distinct ids pending per `chakai_run`; the
  table is fixed-size (no allocation, no global state, dropped when the run ends). Arming a 33rd
  id ends the run with the new `CHAKAI_ERR_FULL` (terminal restored, `free_model` called, as for
  every error after the terminal is ready).
- **Poll timeout and delivery order.** The timeout passed to `kuchi_poll` is `-1` with no tick
  pending (the M0 behavior), otherwise the time left until the earliest tick (capped at `INT_MAX`,
  `0` if one is due). A poll that times out and finds a tick due delivers it; one that times out with
  nothing due causes no update and no redraw (early wake-ups just wait again). A tick that is already
  due is delivered before polling, earliest deadline first, ties in arming order. To keep a `0` ms
  tick loop from starving input, two ticks are never delivered back to back: after a tick the next
  poll uses timeout `0`, so a key that is already waiting goes first. A tick message redraws like any
  other message. After the quit command no tick is delivered and pending ticks are dropped.
- **Clock.** `chakai_clock_ms()` (internal, `src/chakai_clock.c`): `clock_gettime(CLOCK_MONOTONIC)`
  on POSIX, `GetTickCount64` on Windows. It is compiled only into the real library; unit tests use
  a virtual clock from `kuchi_fake` instead, so no test sleeps.
- **Batch.** `int chakai_cmd_batch(ChakaiCmd *out, const ChakaiCmd *cmds, size_t n)` combines `n`
  commands, run in order, into one command. `none` entries are dropped, nested batches are
  flattened, `out` may alias an entry of `cmds`, `n == 0` gives "none". At most
  `CHAKAI_CMD_BATCH_MAX` (8) resulting items (else `CHAKAI_ERR_FULL`); `CHAKAI_ERR_ARG` for `NULL`
  `out`, `NULL` `cmds` with `n > 0` or a corrupt batch entry. On an error `*out` is "none". Items
  are executed in order (arm, cancel, quit); a quit inside a batch still ends the run and drops
  every pending tick. A malformed batch or unknown command type returned from `update` is
  ignored. No sequence command (run B only after A finished) exists: with only tick, cancel and quit
  there is nothing to wait for.
- **`ChakaiCmd` is now a union.** Every member starts with `type`, so `cmd.type` is always valid,
  `cmd.tick.{id, after_ms}` goes with `TICK` / `TICK_CANCEL` and `cmd.batch.{count, items}` with
  `BATCH`. A flat struct with the new fields would make the M0 form `ChakaiCmd c = {CHAKAI_CMD_QUIT};`
  fail with `-Wmissing-field-initializers` (`-Werror`), which is a source break for no gain; a
  union keeps it clean. `{0}` is still "none". Code that used `struct ChakaiCmd` instead of the
  `ChakaiCmd` typedef must change (not expected). Apps should use the constructors, not set fields
  by hand. `ChakaiMsg` stays a flat struct with one appended field, `id` (zero except for ticks).
- **Color level mapping.** Chakai owns it, as `irodori_color_level chakai_color_level_to_irodori(KuchiColorLevel)`
  (public, pure): NONE -> NONE, 16 -> 16, 256 -> 256, TRUE -> TRUE, anything else -> NONE (so the
  result is always a valid Irodori level). This resolves the open item "where the mapping is
  exposed to views".
- **Styling in views.** `chakai_view_color_level(const ChakaiView *)` (the mapped level of the
  running terminal, read per call so it follows `kuchi_color_level`; NONE for `NULL`) and
  `int chakai_view_append_styled(ChakaiView *, const char *text, IrodoriStyle)`, which renders with
  `irodori_render` at that level straight into the frame buffer (size query first, so no extra
  copy). Same return codes and sticky errors as `chakai_view_append`; the escape bytes count
  against `CHAKAI_MAX_FRAME_LEN`. `chakai.h` now includes `<irodori/irodori.h>`. Irodori v0.1.0 does
  not degrade colors it cannot express (they are omitted) and emits nothing at level NONE (also
  `NO_COLOR` terminals), so a view must not rely on color alone: `static_menu` also marks the
  selected row with `"> "`. Text is copied verbatim (Irodori does not sanitize it).
- **Demos.** `examples/static_menu.c` shares `chakai_run` with `counter` (Up / Down / j / k, Enter,
  `q` / Esc / Ctrl+C; Enter shows a status line that a tick command clears after 1.5 s; Enter on
  "Quit" returns a batch of cancel + quit). `counter` styles its title and footer too.
- **Version.** `CHAKAI_VERSION_*` and CMake `project(VERSION)` are 0.2.0 (still checked at configure
  time and by `test_status`). Tests changed in M0 files: `tests/test_app.h` gained an optional
  `on_msg` hook (additive), and one assertion in `test_status.c` moved from "one below
  `CHAKAI_ERR_TOO_LONG` is unknown" to "one below `CHAKAI_ERR_FULL` is unknown" because a new code
  now sits there.

---

## Compatibility

Current version works with the upstream versions in the Requires table
([relations.md](relations.md#requires)):

| Chakai | Kuchi | Irodori |
|--------|-------|---------|
| v0.1.0 (M0) | >= v0.1.0 | >= v0.1.0 |
| v0.2.0 (M1) | >= v0.1.0 | >= v0.1.0 |

M1 needs nothing newer than M0: it uses `kuchi_poll` with a finite `timeout_ms` and
`kuchi_color_level` (both in Kuchi's v0.1.0 header, checked against its contract) and
`irodori_render` with the style builders (in Irodori's v0.1.0 header). Later rows are tracked
per milestone in [milestones.md](milestones.md) and recorded in `CHANGELOG.md` as releases are cut.

---

## Open items

Contract-level decisions that are **not** made yet (the M0 and M1 ones are resolved above):

- A repeating (interval) tick and a sequence command (run B after A); not needed by M1, and tick is
  one-shot by decision. Whether the fixed limits (32 pending ticks, 8 batch items) should grow or
  become allocation-free-but-configurable.
- What the tick message should carry beyond the id (for example the time it fired), and whether
  worker threads may enqueue ticks (together with the enqueue API below).
- Policy for allocation in `view` (no alloc vs arena scratch). The M0 frame buffer
  allocates on growth and is reused between frames; the M2 policy may change that. If it
  needs caller-supplied buffers from Irodori, which Irodori tag provides them (M2).
- Color degrade (RGB -> 256 -> 16) is Irodori's M1 item; once Irodori ships it, decide whether
  `chakai_view_append_styled` uses it and which Irodori tag Chakai then requires.
- Whether `ChakaiMsg` keeps reusing `KuchiKey` once custom message tags exist (M3).
- Shape of the M3 extension hooks (custom message tags, external tick source,
  optional focus-routing filter).
- Thread-safe message enqueue API for worker threads (not planned before it is
  designed).
- Running with a caller-owned terminal that must stay on the main screen (Chakai always
  uses the alternate screen in v0.1.0).
