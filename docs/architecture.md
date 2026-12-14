# Chakai - Architecture

## Suggested layout

```text
chakai/
  include/chakai/chakai.h   # the whole public surface
  src/
    chakai_runtime.c        # chakai_run / chakai_run_with_init_cmd loop, chakai_now_ms, chakai_strerror
    chakai_cmd.c            # chakai_cmd_* constructors (none, quit, tick, tick_cancel, batch) + execution
    chakai_tick.c           # pending-tick table, poll timeout from it (internal)
    chakai_clock.c          # monotonic millisecond clock (internal; real library only)
    chakai_msg.c            # Kuchi event -> ChakaiMsg (internal)
    chakai_view.c           # ChakaiView frame buffer (chakai_view_*), Irodori styling helpers; the only heap user
    chakai_internal.h       # internal declarations (not installed)
  cmake/
    Dependencies.cmake      # FetchContent: Kuchi, Irodori (pinned by tag)
  tests/
    fakes/
      kuchi_fake.c          # in-memory Kuchi (scripted events in, frames out) + virtual clock
      kuchi_fake.h          # test-side script / inspect API
    chakai_test.h           # tiny assert + test-case runner (no framework)
    test_app.h              # recording test program shared by the loop tests
    test_*.c                # unit tests (label unit), one file per feature
    test_counter_pty.c      # runs the counter demo in a pty (label integration, Linux)
    test_demos_pty.c        # runs static_menu (and the styled counter) in a pty (integration, Linux)
    test_msg_time.c / test_init_cmd.c / test_update_pure.c   # M2: timestamps, start-up command, update pure paths
    test_counter_update.c / test_menu_update.c   # M2: the demos' update() called directly (demo source compiled in)
    test_view_alloc.c       # M2: allocation-counting interposer (--wrap) proves the view path does not allocate
    audit_alloc.cmake       # M2: source audit, the frame buffer is the only heap user in src/
    lint/model_rules.c + compile_expect.cmake   # M2: compile-time checks of the update-only mutation rule
    soak_app.c / soak_pty.c # M2: long-running program + pty harness that samples RSS (integration short run, soak label full run)
    CMakeLists.txt
  examples/
    counter.c               # M0 demo
    static_menu.c           # M1 demo (tick + batch + Irodori styling)
  .github/workflows/ci.yml
  docs/                     # incl. review-checklist.md (update-only mutation review checklist)
  CMakeLists.txt
  CHANGELOG.md
  CONTRIBUTING.md
  Containerfile
  .gitignore
  README.md
```

Everything above exists. The runtime
sources are built once as the CMake OBJECT library `chakai_objs`; the real static library
`chakai` and the unit tests both reuse those objects (the tests with `kuchi_fake` instead of
libkuchi, and with the fake's virtual clock instead of `chakai_clock.c`). The decisions behind the
M0, M1 and M2 shape are in [contract.md](contract.md#decisions-made-in-m0),
[contract.md](contract.md#decisions-made-in-m1) and [contract.md](contract.md#decisions-made-in-m2).

---

## API sketch (C-shaped Elm)

This is the original design sketch. The M0 implementation differs in small ways
(`ChakaiMsg` is a public struct and `ChakaiCmd` a public union, `view` writes into a `ChakaiView *`,
`term` is a `KuchiTerm *`, `chakai_cmd_tick` takes an id and returns a status); the real signatures are in
`include/chakai/chakai.h` and the reasons in [contract.md](contract.md#decisions-made-in-m0) and
[contract.md](contract.md#decisions-made-in-m1).

```c
typedef struct ChakaiMsg ChakaiMsg;
typedef struct ChakaiCmd ChakaiCmd;

typedef struct {
    void *model;
    void (*init)(void *model);
    void (*update)(void *model, const ChakaiMsg *msg, ChakaiCmd *out_cmd);
    void (*view)(const void *model, void *out_buf); /* Irodori/Kuchi buffer */
    void (*free_model)(void *model);
} ChakaiProgram;

int chakai_run(ChakaiProgram *prog, /* KuchiTerm* */ void *term);
void chakai_cmd_none(ChakaiCmd *c);
void chakai_cmd_quit(ChakaiCmd *c);
void chakai_cmd_tick(ChakaiCmd *c, int every_ms); /* v0.2.0: int chakai_cmd_tick(c, id, after_ms), one-shot */
/* v0.3.0 adds: ChakaiMsg.time_ms, int64_t chakai_now_ms(void), chakai_run_with_init_cmd(prog, init_cmd, term) */
/* decided for v0.3.1, not released (names provisional): ChakaiOptions + chakai_run_ex(prog, &options), see contract.md */
```

### Runtime sketch

```text
init(model)
loop:
  wait event (key / resize / tick / cmd-result) via Kuchi
  update(model, msg, &cmd)
  run cmd if any (non-blocking where possible)
  view(model) -> buffer
  kuchi_present(buffer)
```

**Convention:** `update` is the **only** mutator of the model. M2 documented the rule in
[contract.md](contract.md#update-only-mutation-m2), added a review checklist
([review-checklist.md](review-checklist.md)) and compile-time tests that a view cannot write the model
(`view` takes `const void *`, `update` takes a `const ChakaiMsg *`).

**Allocation:** the runtime's frame buffer is the arena. It is reserved (16 KiB) outside `view`, grows only past the
high-water mark and is reused, so a steady-state `view` makes no heap call and a `view` must not allocate
either ([policy](contract.md#view-allocation-policy-m2)). Pending ticks, commands and messages are fixed-size
stack values; `chakai_view.c` is the only file in `src/` that touches the heap (audited by a test).

**Time:** every message carries `time_ms` from the same monotonic clock that schedules ticks
(`chakai_now_ms`), and a program can return a command from its start-up with
`chakai_run_with_init_cmd` (both added in M2; [decisions](contract.md#timestamps-and-the-start-up-command-m2)).

### Kuchi calls the runtime uses

The runtime talks to Kuchi only through its public functions; these are also the
minimal subset `kuchi_fake` must provide (see [development.md](development.md#fakes)):

| Need | Kuchi function |
|------|----------------|
| Open / restore the terminal | `kuchi_open`, `kuchi_close`, `kuchi_enter_alt`, `kuchi_leave_alt` (all used in M0); planned for v0.3.1: `kuchi_open_ex` for the controlling-terminal option (Kuchi >= v0.2.0, not released in Chakai yet) |
| Wait for an event (key / resize), or for the next tick | `kuchi_poll` (timeout = time to the earliest pending tick, -1 if none) |
| Present a frame | `kuchi_present` |
| Terminal size | `kuchi_size` (via `chakai_view_size`) |
| Capabilities | `kuchi_color_level` (read by the view styling helpers, M1) |

### Capability mapping

Irodori does not depend on Kuchi and defines its own `irodori_color_level`.
Chakai owns the mapping from Kuchi's `KuchiColorLevel` to `irodori_color_level`
(one small function inside the runtime), so neither upstream knows the other.
It landed with the M1 styling deliverable as `chakai_color_level_to_irodori` (public, pure), used by
`chakai_view_append_styled`; v0.1.0 linked Irodori but did not use it.

---

## Best approaches

1. **Mutable by pointer, disciplined** — no “update from view.”
2. **Commands are data** — widgets request ticks/HTTP; runtime executes.
3. **Never paint from workers** — workers only enqueue messages.
4. **Full redraw first** — damage regions later if dashboards need them.
5. **Small public surface** — explainable on one diagram.
6. **Fake Kuchi in tests** — feed msgs, assert model + cmd without a real tty (`tests/fakes/kuchi_fake`).
7. **Quit is a command** — clean leave alt screen via Kuchi close path.

---

## Tradeoffs

| Topic | Tradeoff |
|-------|----------|
| Mutable vs immutable | Practical in C vs Elm purity; document the convention |
| Retained widgets vs immediate | Ishidatami retained fits Chakai; immediate mode diverges |
| Sync vs async cmds | Start with tick/quit; HTTP/spawn later as msg producers |
| One loop vs nested programs | Nested/sub-models OK; avoid multiple competing `chakai_run` on one tty |
