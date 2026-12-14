# Chakai - Milestones

## Milestones

| Milestone | Release tag | Requires (upstream) |
|-----------|-------------|---------------------|
| M0 - Skeleton | v0.1.0 | Kuchi >= v0.1.0 (M0), Irodori >= v0.1.0 (M0) |
| M1 - Commands + second demo | v0.2.0 | Kuchi >= v0.1.0 (M0), Irodori >= v0.1.0 (M0) |
| M2 - Hardening | v0.3.0 | Kuchi >= v0.3.0 (M2), Irodori >= v0.1.0 (M0) |
| M3 - Extension points | v0.4.0 | Kuchi >= v0.3.0 (M2), Irodori >= v0.1.0 (M0) |

Authoritative dependency kinds: [relations.md](relations.md#requires).

### M0 — Skeleton (release: v0.1.0)
**Goal:** a minimal init/update/view loop that reads Kuchi key/resize events and exits cleanly.

**Deliverables:**
- [x] `ChakaiProgram` + `chakai_run`
- [x] Key + resize msgs from Kuchi
- [x] Quit command restores terminal

**Exit:** counter demo (key increments, q quits).

**Status (verified on Linux only):** `ctest -L unit` (83 cases against `kuchi_fake`) and
`ctest -L integration` (the `counter` demo inside a Linux pseudo-terminal: keys, resize, `q` /
Esc / Ctrl+C, terminal modes restored) pass under gcc. Not run: MSVC / Windows (the CI workflow
is meant to build and unit-test there, but it has not run yet, and the Windows console backend has
no automated tty test), and a real interactive terminal emulator by hand. Decisions: [contract.md](contract.md#decisions-made-in-m0).

**Verify:** `ctest -L unit` passes (loop, quit and resize handling against `kuchi_fake`); on a real tty, the `counter` demo increments on a key press and `q` quits leaving the shell usable (`ctest -L integration`).

**Requires:** Kuchi >= v0.1.0 (event source + present sink, terminal open/restore); Irodori >= v0.1.0 (view styling/width types linked by the core).

### M1 — Commands + second demo (release: v0.2.0)
**Goal:** a command system (tick, batch) driving a second demo on the same loop.

**Deliverables:**
- [x] Tick command
- [x] Batch commands
- [x] Static menu demo sharing the same loop
- [x] View uses Irodori for basic styling

**Exit:** two demos, one runtime.

**Status (verified on Linux only):** ctest -L unit (162 cases: 83 from M0, 79 new for tick, poll timeout,
the tick table, batch, the color-level mapping, styled view text and the clock; all against kuchi_fake's
virtual clock, no sleeping) and ctest -L integration (13 cases: counter and static_menu inside a Linux
pseudo-terminal, both through the same chakai_run, with styled output; static_menu also checks arrow keys,
Enter, the tick that clears its status line, q / Esc / Ctrl+C, a NO_COLOR run and terminal restore) pass
under gcc 14, in Debug, Release and with ASan + UBSan. Not run: MSVC / Windows (the new clock
uses GetTickCount64 there, untested), and a real interactive terminal emulator by hand. Scope notes: a tick
fires once (an app repeats it by returning another tick), and there is no sequence command (batch only); see
[contract.md](contract.md#decisions-made-in-m1).

**Verify:** `ctest -L unit` covers tick and batch dispatch with `kuchi_fake`; on a real tty, both `counter` and `static_menu` run through the same `chakai_run` (`ctest -L integration`) and show styled output.

**Requires:** Kuchi >= v0.1.0 (the M0 poll-with-timeout is enough for ticks); Irodori >= v0.1.0 (basic styling is within Irodori's first release).

### M2 — Hardening (release: v0.3.0)
**Goal:** the runtime's mutation, allocation and soak behavior are documented and tested.

**Deliverables:**
- [ ] Update-only mutation documented + sample lint/review checklist
- [ ] No alloc in view (or arena scratch policy)
- [ ] 30-minute soak: flat memory
- [ ] Unit tests for update pure paths

**Verify:** `ctest -L unit` includes the update pure-path tests; the 30-minute soak shows flat memory (run with the real Kuchi on a tty); the review checklist exists in the docs.

**Requires:** Kuchi >= v0.3.0 (M2 hardening: input caps and terminal restore after abnormal exit that the soak and "shell stays usable" metric rely on); Irodori >= v0.1.0 (no newer Irodori feature is needed yet; see Open items in [contract.md](contract.md#open-items)).

### M3 — Extension points (release: v0.4.0)
**Goal:** apps can extend the runtime with their own messages and hooks without forking it.

**Deliverables:**
- [ ] Custom message tags for apps
- [ ] Hook for Todomari tick integration
- [ ] Hook for Ryouiki focus routing (optional filter)

**Verify:** `ctest -L unit` has tests that register a custom message tag and each hook through `kuchi_fake`; the two demos still pass `ctest -L integration` unchanged.

**Requires:** Kuchi >= v0.3.0 (M2 hardening; no new Kuchi feature is needed for hooks); Irodori >= v0.1.0.

---

## Suggested start

Guidance, not a requirement: build the `kuchi_fake` and the update/view loop
first, so `ctest -L unit` is green before any real terminal is involved; only
then run the counter demo on a real tty.

---

## Success metrics

1. Non-author builds a multi-view app with public headers only.
2. Two official demos share one loop without forking runtime code.
3. Killing the process still leaves the shell usable (via Kuchi restore).
4. Widget authors never need to open a console.
