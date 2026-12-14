# Chakai - Contract

What Chakai exposes to anything that builds on it. Derived from the layout and
API sketch in [architecture.md](architecture.md); the additions and deviations made
for v0.1.0 are listed under [Decisions (made in M0)](#decisions-made-in-m0), those for v0.2.0 under
[Decisions (made in M1)](#decisions-made-in-m1), those for v0.3.0 under
[Decisions (made in M2)](#decisions-made-in-m2) and those for the patch release v0.3.1 under
[Decisions (v0.3.1: controlling-terminal option)](#decisions-v031-controlling-terminal-option).

## Public headers

| Header | Purpose | Stability |
|--------|---------|-----------|
| `include/chakai/chakai.h` | The whole public surface: `ChakaiProgram`, `ChakaiMsg`, `ChakaiCmd`, `ChakaiView`, `chakai_run`, `chakai_run_with_init_cmd` and `chakai_now_ms` (since v0.3.0), `ChakaiOptions` / `ChakaiTermMode` / `chakai_run_ex` (since v0.3.1), `chakai_cmd_*` constructors, `chakai_view_*` functions (including the Irodori styling helpers), `chakai_color_level_to_irodori`, `ChakaiError` / `chakai_strerror`, version macros. It includes `<kuchi/kuchi.h>` (for `KuchiTerm`, `KuchiKey`, `KUCHI_MOD_*`) and, since v0.2.0, `<irodori/irodori.h>` (for `IrodoriStyle`, `irodori_color_level`). | experimental until v1.0.0 |

Added by the patch release **v0.3.1** (not in v0.3.0): `ChakaiOptions`, `ChakaiTermMode` and `chakai_run_ex` in the
same header (see
[Decisions (v0.3.1: controlling-terminal option)](#decisions-v031-controlling-terminal-option)).

Everything under `src/` (including `chakai_internal.h`) is internal and not installed.
The public surface is meant to stay small enough to explain on one diagram.

---

## Versioning

- Tags follow the shared scheme: M0 -> `v0.1.0`, M1 -> `v0.2.0`, M2 -> `v0.3.0`,
  M3 -> `v0.4.0` (see [milestones.md](milestones.md)).
- `v1.0.0` = the success metrics in milestones.md are met and this contract is
  declared stable.
- All `0.x` releases: a minor bump **may** break the API.
- **Patch releases.** In `0.x`, a patch tag (`v0.x.y`, y > 0) may add API **additively** (new functions, types or
  trailing fields); it never changes or removes an existing signature or behavior, so a consumer pinned to the
  previous tag keeps compiling. The first one is **v0.3.1** (the controlling-terminal option, see
  [Decisions (v0.3.1)](#decisions-v031-controlling-terminal-option)); a patch tag may also raise an upstream
  pin when the addition needs it (v0.3.1 raises Kuchi to v0.2.0).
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
| `ChakaiMsg` (key, resize, tick) | experimental | Flat public struct; the tick message and the `id` field arrived in M1, the `time_ms` timestamp (every message) in M2; custom app message tags arrive in M3 |
| `ChakaiCmd` and `chakai_cmd_none` / `_quit` / `_tick` / `_tick_cancel` / `_batch` | experimental | Commands are data; tick, tick cancel and batch arrived in M1; the layout (a union) may still change |
| `ChakaiView`, `chakai_view_append` / `_puts` / `_size` | experimental | The frame buffer `view` writes into; its [allocation policy](#view-allocation-policy-m2) was settled in M2 |
| `chakai_now_ms`, `chakai_run_with_init_cmd` + `ChakaiInitCmdFn` | experimental | Added in M2: the clock behind `ChakaiMsg.time_ms`, and `chakai_run` with a start-up command; both are small additions, neither changes an existing signature |
| `ChakaiOptions`, `ChakaiTermMode`, `chakai_run_ex` (added in v0.3.1; names provisional) | experimental | Options struct with a terminal-mode field and the start-up command, and a new entry point; `chakai_run` and `chakai_run_with_init_cmd` are unchanged. See [Decisions (v0.3.1)](#decisions-v031-controlling-terminal-option) |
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
  only mutator of the model ([Update-only mutation](#update-only-mutation-m2); review checklist:
  [review-checklist.md](review-checklist.md)). `ChakaiMsg` pointers are valid only for the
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

## Decisions (made in M2)

Made while implementing M2 (v0.3.0, "Hardening"); all of them stay `experimental`. Everything is
additive: no existing signature, constant or behavior changed, and the M0 / M1 tests pass
unmodified (one existing observable change: an extra heap reservation, see the allocation policy).

### Update-only mutation (M2)

- **The rule.** The model (the struct `ChakaiProgram.model` points at) is written only by `update`,
  plus `init` and `free_model`, which the runtime calls around the loop. `view` reads it and writes
  only the `ChakaiView` it is given. Anything the app wants done in the world (a timer, a quit) is
  returned from `update` as a command, which is plain data that the runtime executes after `update`
  returns. Messages are read-only and valid only during `update`.
- **What enforces it.** The types, as far as C can: `view` takes `const void *model`, `update`
  takes `const ChakaiMsg *`, so a conforming view that uses `const Model *` cannot write the model
  and `update` cannot write the message. These are checked by compile-time tests
  (`tests/lint/model_rules.c`: a conforming sample compiles, three violations must be rejected).
  The runtime itself never mutates the model: it only passes the pointer.
- **What does not.** A cast that drops `const`, a global, or a `static` variable still compiles.
  That part is a review rule: [review-checklist.md](review-checklist.md) is the sample checklist,
  with greps that find the common violations. There is no runtime guard (hashing the model
  around `view` would need to know its size and layout; the unit tests do it for their own models).
- **Pure paths.** `update` is a function of `(model, message)` to `(model, command)`, and the
  runtime resets the command to "none" before every call, so a unit test can call `update`
  directly with hand-built messages (see `tests/test_counter_update.c`, which compiles the
  `counter` demo into the test, and `tests/test_menu_update.c` for `static_menu`).

### View allocation policy (M2)

- **Policy: the frame buffer is the arena, and `view` allocates nothing of its own.** The runtime owns
  one `ChakaiView` buffer per `chakai_run`. It reserves `CHAKAI_VIEW_PREALLOC` (16 KiB) before every
  `view` call (a no-op after the first), so a frame of up to 16383 bytes never allocates anywhere.
  A bigger frame grows the buffer inside the append that crosses the limit (doubling, one
  `realloc` per crossing, never beyond `CHAKAI_MAX_FRAME_LEN` = 1 MiB); the buffer is never shrunk
  and is reused by every later frame, so after the largest frame has been drawn once, steady-state
  `view` calls make **zero** heap calls. It is freed when the run ends.
- **Audit (src/).** The only `malloc` family calls in `src/` and `include/` are the one `realloc` and
  the one `free` of the frame buffer in `chakai_view.c`. The tick table (`CHAKAI_MAX_TICKS`), the
  command union and the message struct are fixed-size values on the stack. Irodori v0.1.0's
  `irodori_render` writes into the caller's buffer and does not allocate; Kuchi's `kuchi_present`
  keeps its own output buffer (grown once to the largest frame) and is not part of `view`.
- **For apps.** A `view` function must not allocate either (checklist item); use stack buffers and
  `snprintf`, or data `update` prepared in the model. Chakai gives a view no allocator, and there is
  no scratch API: with a bounded frame there is nothing a scratch arena would add.
- **Enforcement.** `test_view_alloc` links the test with GNU ld `--wrap` on `malloc` / `calloc` /
  `realloc` / `free` and counts heap calls inside `view` (also styled appends with Irodori), inside
  `update` through command execution, and around the reserve boundary (exactly `PREALLOC - 1` bytes
  fits, one more grows once). `audit.heap_use_is_confined_to_the_frame_buffer` fails if any other file
  in `src/` starts using the heap. Linux / GNU toolchains only (the interposer).
- **Failure.** An allocation failure while reserving makes `chakai_run` return `CHAKAI_ERR_NOMEM`
  as before (terminal restored, `free_model` called, `view` not called for that frame).

### Timestamps and the start-up command (M2)

These answer two requests recorded in the Todomari contract (the glue takes `now_ms` from the app
because ticks carry no time, and its demo starts animating on a key press because `init` cannot
return a command).

- **`ChakaiMsg.time_ms` (`int64_t`, appended field).** Every message handed to `update` (key, resize,
  tick) carries the reading of Chakai's monotonic millisecond clock taken when the message was
  delivered, that is just before `update`. For a tick this is the delivery time, which is later than the
  deadline if the loop was busy. The origin is arbitrary, so only differences are meaningful;
  `chakai_now_ms()` reads the same clock (`int64_t chakai_now_ms(void)`, callable from anywhere,
  including `init` and `view`). Events Chakai does not forward have no message, so no stamp.
  Existing code is unaffected (the field is appended; `chakai_msg_from_event` leaves it 0 and the
  runtime sets it).
- **Start-up command.** `int chakai_run_with_init_cmd(const ChakaiProgram *, ChakaiInitCmdFn init_cmd,
  KuchiTerm *)` with `typedef void (*ChakaiInitCmdFn)(void *model, ChakaiCmd *out_cmd)`.
  `chakai_run(prog, term)` is exactly `chakai_run_with_init_cmd(prog, NULL, term)`. `init_cmd` is called once,
  after `init` and before the first frame, with `*out_cmd` already "none". The command it writes is
  executed like one returned by `update`: ticks are armed relative to the clock at that moment
  (a 0 ms tick is delivered before the loop first waits for input), a batch runs in order, and a quit
  ends the run before any frame is drawn (result `CHAKAI_OK`, terminal restored, `free_model` called).
  It is not called if the terminal could not be opened or the program is invalid. `CHAKAI_ERR_FULL`
  cannot happen from a start-up command in practice (a batch holds at most 8 items and the table 32).
- **Why a separate function and not a new `ChakaiProgram` field.** An extra trailing member would make
  the positional initializer `ChakaiProgram p = {&m, NULL, update, view, NULL};`, which every demo and
  downstream program uses, trigger `-Wmissing-field-initializers` (an error under `-Werror`), the same
  reason `ChakaiCmd` became a union in M1. A message type "init" was rejected too: it would change
  the number of `update` calls of every existing program.
- **Effect on downstream.** Todomari can drop its `now_ms` parameter (use `msg->time_ms`) and start an
  animation from `init_cmd` (`chakai_now_ms()` for its anchor); that is Todomari's decision and
  version, nothing in Chakai requires it. Toi's note that "Chakai sends no initial resize" is
  not changed in M2 (an initial resize message would change the message count of existing
  programs); it stays an open item below.

### Soak (M2)

- **Harness.** `tests/soak_app.c` is a Chakai program built to run for a long time (a repeating
  20 ms tick via the start-up command, tick arm / cancel churn through batches, keys, resizes,
  styled text, and a "big frame" mode that grows the frame buffer to about 150 KB and back) with a
  fixed-size model. `tests/soak_pty.c` runs it in a pseudo-terminal against the **real Kuchi**,
  keeps it busy, samples `VmRSS` / `VmHWM` / `VmData` from `/proc/<pid>/status`, and reports the curve.
- **Verdict.** After a warm-up (the larger of 3 s and 10 % of the run) the samples are split in
  thirds; "flat" means the median RSS of the last third exceeds the first third's by at most
  512 kB (configurable). It also fails if the app dies, stops ticking, does not exit 0 after `q`, or
  leaves the terminal modes changed. At 512 kB over a 30-minute run a leak is detected from roughly
  10 bytes per 20 ms frame (about 0.5 kB/s); a smaller one is not, and RSS granularity is a page.
  A control run (`test_soak_pty.detects_a_deliberate_leak`) leaks 4 KiB per tick on purpose and
  passes only if the harness reports exactly that growth.
- **How it is run.** CTest label `integration`: `test_soak_pty.short` (20 s, `CHAKAI_SOAK_SHORT_SECONDS`)
  and the control run. Label `soak`: `test_soak_pty.full`, registered only when
  `-DCHAKAI_SOAK_SECONDS=<n>` is given (default 0 = off; 1800 for the 30-minute run), so
  `ctest -L integration` never starts it. See [development.md](development.md#soak-test).
- **Sanitizers.** ASan's use-after-return fake stack makes the RSS of an instrumented process grow
  by itself (observed: about 60 kB/s, and flat once `detect_stack_use_after_return=0`), so the
  soak tests set that option. A soak under ASan measures the program with the sanitizer's own
  memory behavior mostly switched off; the release-style build is the meaningful curve.

### Requires and hardening notes (M2)

- **No newer upstream is needed.** M2 (v0.3.0) uses nothing beyond Kuchi v0.1.0 and Irodori v0.1.0; the soak
  with the real Kuchi ran on v0.1.0 and the pins were `KUCHI_TAG` / `IRODORI_TAG` = `v0.1.0` (the patch release
  v0.3.1 later raised `KUCHI_TAG` to `v0.2.0`, see below).
- **Kuchi numbering changed.** Kuchi v0.2.0 is the controlling-tty release, Kuchi M1 is being
  released as v0.3.0 and Kuchi M2 (hardening) will be v0.4.0; those later Kuchi releases are not all
  available yet. The earlier statement that Chakai M2 / M3 require "Kuchi >= v0.3.0 (M2 hardening)" was
  wrong on both counts and is corrected here, in [milestones.md](milestones.md) and in
  [relations.md](relations.md#requires).
- **Terminal restore after abnormal exit and input caps** are Kuchi's hardening (Kuchi M2, v0.4.0, not
  released). Chakai does not depend on them: it is an open note, not a requirement (see Open items);
  the "killing the process leaves the shell usable" metric in milestones.md is only as good as the
  Kuchi release the app links.

### Version (M2)

`CHAKAI_VERSION_*` and CMake `project(VERSION)` were 0.3.0 in v0.3.0 (checked at configure time and by
`test_status`, which compares against the CMake version); the patch release v0.3.1 makes them 0.3.1.

---

## Decisions (v0.3.1: controlling-terminal option)

Decided by the project owner after v0.3.0 and shipped by the additive **patch release v0.3.1** (not with M3 /
v0.4.0, which stays "Extension points"). It stays `experimental`, and the names below are **provisional**
(`ChakaiOptions`, `ChakaiTermMode`, `chakai_run_ex`, the mode values): they are what v0.3.1 ships, and a 0.x
minor may still rename them. The reason: Chakai v0.3.0 opens the terminal with `kuchi_open` when given none,
which needs stdin and stdout to be terminals, so a program fed by a pipe (Yomi's `cmd | yomi`) cannot run. The
option lives in Chakai, so the apps above it (Yomi) do not link Kuchi directly and Kuchi stays transitive for
them.

| Item | What v0.3.1 ships |
|------|-------------------|
| Release | Patch release **v0.3.1**: additive, changes no existing API; raises the Kuchi pin to v0.2.0 in that release (`KUCHI_TAG`; Irodori stays at v0.1.0) |
| `ChakaiOptions` | `typedef struct ChakaiOptions { ChakaiTermMode term_mode; ChakaiInitCmdFn init_cmd; } ChakaiOptions;`. Zero-initialized (`ChakaiOptions o = {0};`) = today's behavior exactly. Fields are only ever appended later. `init_cmd` has the role of the `init_cmd` argument of `chakai_run_with_init_cmd` (NULL = none), so Yomi passes its initial command together with the terminal mode. Build it with `{0}` or designated initializers (`{.term_mode = CHAKAI_TERM_CONTROLLING_TTY}`); a positional initializer that names only the first field triggers `-Wmissing-field-initializers` |
| `ChakaiTermMode` | `CHAKAI_TERM_DEFAULT` (= 0): `kuchi_open` semantics, as `chakai_run` today (stdin and stdout must be terminals). `CHAKAI_TERM_CONTROLLING_TTY` (= 1): `kuchi_open_ex` with `KUCHI_OPEN_CONTROLLING_TTY` (the process's controlling terminal, `/dev/tty` on POSIX); stdin and stdout may be pipes or files and are never read, written or modified, so stdout stays free for the program's real output. Needs Kuchi >= v0.2.0 |
| `int chakai_run_ex(const ChakaiProgram *prog, const ChakaiOptions *opts)` | New entry point. Chakai opens the terminal in the given mode, uses it and closes it; every other behavior (alternate screen, loop order, ticks, model lifetime, restore on every path, start-up command) is as for `chakai_run` / `chakai_run_with_init_cmd`. All three entry points share one internal run path. `opts == NULL` is the same as zero options, so `chakai_run_ex(prog, NULL)` is `chakai_run(prog, NULL)` |
| `chakai_run`, `chakai_run_with_init_cmd` | Unchanged (same signatures and behavior); they never call `kuchi_open_ex` |
| Failure | No controlling terminal, or any other failure to open it: `chakai_run_ex` returns `CHAKAI_ERR_TERM` (the same code and model rules as a failed `kuchi_open`: nothing runs, not even the start-up command, `init` and `free_model` are not called, the app still owns the model). A `term_mode` that is not one of the two values is `CHAKAI_ERR_ARG` before anything is opened. Chakai never exits the process and never prints; the app decides what to tell the user. The underlying `KuchiError` (for example `KUCHI_ERR_NO_TTY`) is not passed through, as for `kuchi_open` |
| Upstream | Chakai's Kuchi minimum rises from v0.1.0 to v0.2.0 in v0.3.1; see [relations.md](relations.md#requires) |

The reason for a new function rather than a new `ChakaiProgram` member is the one given for
`chakai_run_with_init_cmd`: positional initializers must keep compiling under `-Werror`. This is also
the first field of the general options struct in [roadmap.md](roadmap.md#program-options).

**Not decided, on purpose: a caller-owned terminal in the options.** `chakai_run_ex` always opens and closes
the terminal itself; the options carry no `KuchiTerm *`. A caller that opened its own terminal (for example with
`kuchi_open_ex` and `KUCHI_OPEN_FDS`) keeps using `chakai_run` / `chakai_run_with_init_cmd`, whose `term`
argument is unchanged; whether the options should also carry a terminal, and what a caller-owned terminal does
when a mode is also set, stays an [open item](#open-items).

**Tests.** `tests/test_run_ex.c` (22 unit cases, against `kuchi_fake` extended with `kuchi_open_ex`, the flags
it received, an injected open failure and a "stdin / stdout are pipes" switch) and `tests/test_pipe_pty.c`
(3 integration cases on the real Kuchi: `tests/pipe_app.c` runs through `chakai_run_ex` in controlling-tty mode
with stdin and stdout redirected to pipes and a pseudo-terminal as the controlling terminal; the UI and the
start-up tick appear on the pty, keys typed on the pty arrive, stdout carries only the app's own result line,
the terminal modes are restored; plus the default mode failing on pipes and a session with no controlling
terminal at all). Linux only: the Windows path (`CONIN$` / `CONOUT$`) is Kuchi's and was not exercised by Chakai.

---

## Compatibility

Current version works with the upstream versions in the Requires table
([relations.md](relations.md#requires)):

| Chakai | Kuchi | Irodori |
|--------|-------|---------|
| v0.1.0 (M0) | >= v0.1.0 | >= v0.1.0 |
| v0.2.0 (M1) | >= v0.1.0 | >= v0.1.0 |
| v0.3.0 (M2) | >= v0.1.0 | >= v0.1.0 |
| v0.3.1 (patch) | >= v0.2.0 | >= v0.1.0 |

The controlling-terminal option (patch release v0.3.1) is the first Chakai feature that needs
Kuchi >= v0.2.0 (`kuchi_open_ex`); v0.3.1 pins `KUCHI_TAG` = `v0.2.0` and `IRODORI_TAG` = `v0.1.0`, and was
built and tested only against those tags.

M2 needs nothing newer either (Kuchi v0.1.0 serves the soak; Kuchi's own hardening is a separate
milestone of Kuchi, see [Requires and hardening notes](#requires-and-hardening-notes-m2)).
M1 needs nothing newer than M0: it uses `kuchi_poll` with a finite `timeout_ms` and
`kuchi_color_level` (both in Kuchi's v0.1.0 header, checked against its contract) and
`irodori_render` with the style builders (in Irodori's v0.1.0 header). Later rows are tracked
per milestone in [milestones.md](milestones.md) and recorded in `CHANGELOG.md` as releases are cut.

---

## Open items

Contract-level decisions that are **not** made yet (the M0, M1 and M2 ones are resolved above):

- **Controlling-terminal option: final names, and a caller-owned terminal.** The option is implemented in v0.3.1
  (see [Decisions (v0.3.1)](#decisions-v031-controlling-terminal-option)) with provisional names, so what stays
  open is: the final names (`ChakaiOptions`, `ChakaiTermMode`, `chakai_run_ex`, the mode values); whether the
  options should also carry a caller-owned terminal (v0.3.1: they do not; such a caller uses `chakai_run` /
  `chakai_run_with_init_cmd`); and what a caller-owned terminal would do when a mode is also set. Also not
  exercised: the Windows path (`CONIN$` / `CONOUT$`), which is Kuchi's, and a real terminal emulator by hand
  (the integration test uses a pseudo-terminal).
- A repeating (interval) tick and a sequence command (run B after A); not needed by M1, and tick is
  one-shot by decision. Whether the fixed limits (32 pending ticks, 8 batch items) should grow or
  become allocation-free-but-configurable.
- Whether worker threads may enqueue ticks (together with the enqueue API below). The tick message
  now carries its delivery time (`time_ms`, M2); it does not carry the deadline, which an app can
  keep itself.
- Whether the frame buffer should be configurable (a different reserve than `CHAKAI_VIEW_PREALLOC`,
  or a caller-supplied buffer for allocation-free embedded use). M2 settled the policy (reserve,
  grow only past the high-water mark, never shrink) but not the knob; Irodori v0.1.0 already renders into
  a caller buffer, so it needs nothing from Irodori.
- An initial resize message (Toi's note: Chakai sends none, so a program learns the size from
  `chakai_view_size`). Not done in M2 because it would add an `update` call to every existing program; it
  would be better introduced together with the M3 message tags.
- Kuchi hardening (note, not a requirement): terminal restore after abnormal exit (fatal signals,
  `kill`) and input caps belong to Kuchi M2, to be released as Kuchi v0.4.0 (Kuchi v0.2.0 is the
  controlling-tty release and Kuchi M1 is v0.3.0; later Kuchi tags may exist upstream but Chakai has not been
  run against them). Chakai pins Kuchi v0.2.0 (since v0.3.1) and nothing in M2 or v0.3.1 needs the hardening;
  once Chakai moves to Kuchi v0.4.0, bump `KUCHI_TAG`, re-run the integration tests and the soak, and add a
  test that kills the soak app and checks the terminal (that test needs Kuchi's restore).
- Soak scope: one program (`soak_app`), Linux only, ASan's fake stack switched off for its curve; the
  Windows backend and long runs of the real demos were not soaked.
- Color degrade (RGB -> 256 -> 16) is Irodori's M1 item; once Irodori ships it, decide whether
  `chakai_view_append_styled` uses it and which Irodori tag Chakai then requires.
- Whether `ChakaiMsg` keeps reusing `KuchiKey` once custom message tags exist (M3).
- Shape of the M3 extension hooks (custom message tags, external tick source,
  optional focus-routing filter).
- Thread-safe message enqueue API for worker threads (not planned before it is
  designed).
- Running with a caller-owned terminal that must stay on the main screen (Chakai always
  uses the alternate screen in v0.1.0).
