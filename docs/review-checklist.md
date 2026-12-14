# Chakai - Review checklist for programs (update-only mutation)

For anyone writing or reviewing a Chakai program (an app, a demo, a widget's glue). The rules
come from [contract.md](contract.md#update-only-mutation-m2); this page turns them into
questions you can answer from a diff, plus a few commands that find the usual violations.

## The rule in one sentence

> The model changes only inside `update`. `view` only reads it, and everything the outside
> world should do next is returned from `update` as a command (data), never done from `view`.

Why: the loop is `message -> update -> view -> present`. If `view` also mutates, a redraw
(a resize, a tick, a 0 ms tick loop) changes program state and the same message log no longer
reproduces the same screen. If `update` does side effects directly, nothing can be tested without a
terminal. (`update` is allowed to be a thin function around pure helpers, which is how the demos
are tested: see `tests/test_counter_update.c` and `tests/test_menu_update.c`.)

## Checklist

Tick every line for each `ChakaiProgram` in the change.

**Model**
- [ ] The model is a plain struct owned by the app; `ChakaiProgram.model` points at it.
- [ ] Only `update` (and `init` / `free_model`, which the runtime calls around the loop)
      write to the model. Search the diff for assignments to model fields outside those.
- [ ] `view` is declared `void view(const void *model, ChakaiView *out)` and casts to
      `const Model *`. It never casts the `const` away (`(Model *)model`).
- [ ] Caches that `view` seems to need (measured widths, laid-out rows) are computed in `update`
      (a resize message is the trigger) or recomputed inside `view` into locals, not stored.
      Where an upstream API makes that impossible, the exception is commented where it happens
      (example: Toi's program view updates the field width because Chakai sends no initial
      resize; see the Toi contract) and never changes what a later `update` decides.

**Messages and commands**
- [ ] `update` treats the `ChakaiMsg` as read-only and does not keep the pointer after it returns
      (copy the fields it needs; the struct is reused).
- [ ] `update` writes at most one command per call (`chakai_cmd_*`); to do several things it builds a
      `chakai_cmd_batch`. It does not rely on the runtime reading `*out_cmd` before `update`
      returns. It always starts as "none".
- [ ] Time comes from `msg->time_ms` (or `chakai_now_ms()`), not from a second clock, and elapsed
      time is a difference of two such values.
- [ ] Repeating work is a tick that `update` re-arms; stopping is returning no tick (or
      `chakai_cmd_tick_cancel`). There are no threads touching the model.

**View**
- [ ] `view` does not call anything that blocks, sleeps, reads input or does I/O (`printf`,
      `fopen`, `system`, `usleep`, ...). All output goes through `chakai_view_*`.
- [ ] `view` does not allocate: no `malloc` / `calloc` / `realloc` / `strdup`, no growing
      containers. Use stack buffers (bounded `snprintf`) or storage inside the model that `update`
      prepared. See [View allocation policy](contract.md#view-allocation-policy-m2).
- [ ] `view` does not use `static` mutable variables or globals as hidden state.
- [ ] Every row ends with `ESC[K` and the frame ends with `ESC[J` (the frame is presented
      verbatim); a view never relies on color alone (NO_COLOR gives no escape sequences).

**Tests**
- [ ] `update` has unit tests that call it directly with hand-built messages (no runtime), covering a
      normal key, an unknown key, a resize and a tick, and the command it returns.
- [ ] A test runs the program through `chakai_run` with `kuchi_fake` and checks the frames.
- [ ] If the program can run for a long time, it was run under `tests/soak_pty` or equivalent
      (see [development.md](development.md#soak-test)).

## Sample lint

Cheap greps that catch most violations. They are a reviewer's aid, not a proof: false positives
are expected, a clean result is not a guarantee. Run them on the files that define `view` and
`update` (replace `app.c`).

```bash
# 1. const cast away in a view (writes to the model through a view are the classic bug)
grep -nE '\(\s*[A-Za-z_][A-Za-z0-9_]*\s*\*\s*\)\s*model' app.c

# 2. heap calls (the review question is whether they are reachable from view)
grep -nE '\b(malloc|calloc|realloc|strdup|free)\s*\(' app.c

# 3. direct console I/O and sleeping in program code
grep -nE '\b(printf|puts|putchar|fputs|fwrite|fprintf|system|sleep|usleep|nanosleep)\s*\(' app.c

# 4. mutable statics (hidden state)
grep -nE '^\s*static\s+[A-Za-z_][A-Za-z0-9_ ]*\s+[A-Za-z_][A-Za-z0-9_]*\s*(=|;|\[)' app.c | grep -v 'const'
```

PowerShell: `Select-String -Path app.c -Pattern '\b(malloc|calloc|realloc|strdup|free)\s*\('`.

Hits 1 and 2 inside `update` are fine; the same hits inside `view` (or functions only `view`
calls) are findings. Hit 3 is expected in `main` after `chakai_run` returns (the demos print their
result there) and nowhere else.

## What the repository enforces automatically

| Rule | Mechanism | Test |
|------|-----------|------|
| `view` gets a `const` model; writing it is a compile error | `tests/lint/model_rules.c` compiled with `-DVIEW_WRITES_MODEL` must be rejected | `lint.a_view_that_writes_the_model_is_rejected` |
| a view with a non-const model parameter is rejected | same file, `-DVIEW_TAKES_MUTABLE_MODEL` | `lint.a_view_taking_a_mutable_model_is_rejected` |
| messages are read-only | same file, `-DUPDATE_WRITES_MSG` | `lint.an_update_that_writes_the_message_is_rejected` |
| the conforming sample still compiles (so the rejections above are for the stated reason) | same file, no switch | `lint.a_conforming_update_and_view_compile` |
| Chakai's own `view` path does not allocate | allocation-counting interposer | `test_view_alloc.*` |
| nothing in `src/` allocates except the frame buffer | source audit | `audit.heap_use_is_confined_to_the_frame_buffer` |
| a view does not change the model between two `update` calls | model hash check through `chakai_run` | `test_update_pure.a_conforming_view_leaves_the_model_exactly_as_update_left_it` |

None of this stops a program from casting `const` away or using a global; that is what the
checklist and the greps above are for.
