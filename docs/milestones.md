# Chakai - Milestones

## Milestones

| Milestone | Release tag | Requires (upstream) |
|-----------|-------------|---------------------|
| M0 - Skeleton | v0.1.0 | Kuchi >= v0.1.0 (M0), Irodori >= v0.1.0 (M0) |
| M1 - Commands + second demo | v0.2.0 | Kuchi >= v0.1.0 (M0), Irodori >= v0.1.0 (M0) |
| M2 - Hardening | v0.3.0 | Kuchi >= v0.1.0 (M0), Irodori >= v0.1.0 (M0) |
| M3 - Extension points | v0.4.0 | Kuchi >= v0.1.0 (M0), Irodori >= v0.1.0 (M0) |

Kuchi's own numbering has moved on (v0.2.0 = controlling-tty release, M1 = v0.3.0, M2 hardening = v0.4.0,
not all released yet); Chakai's pin stays Kuchi v0.1.0, and nothing in M2 or M3 needs a newer one. Kuchi's
hardening (terminal restore after abnormal exit, input caps) is a note for Chakai, not a requirement: see
[contract.md](contract.md#requires-and-hardening-notes-m2).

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
- [x] Update-only mutation documented + sample lint/review checklist ([review-checklist.md](review-checklist.md), compile-time `lint.*` tests)
- [x] No alloc in view (or arena scratch policy): the frame buffer is the arena; policy in [contract.md](contract.md#view-allocation-policy-m2), enforced by `test_view_alloc` and a source audit
- [x] 30-minute soak: flat memory (one real 1800 s run, see the status note)
- [x] Unit tests for update pure paths
- [x] Tick / command semantics hardening requested by downstream: message timestamp (`ChakaiMsg.time_ms`, `chakai_now_ms`) and a start-up command (`chakai_run_with_init_cmd`)

**Status (verified on Linux only):** gcc 15.3 in Podman (`gcc:15`), build in `/tmp` of the container. Debug
with `-Werror`, Release (`-O3`, `-Werror`) and Debug with ASan + UBSan: `ctest -L unit` 217 cases (162 from
M0 / M1 plus 55 new: timestamps 8, start-up command 10, update pure paths 7, counter `update` 7, menu
`update` 7, allocation interposer 11, source audit 1, compile-time lint 4) and `ctest -L integration`
15 cases (13 plus the 20 s soak and its leak control) pass in all three; the integration label was also run
15 times in a row in Debug without a failure. **Soak:** one 30-minute run (1800 s) of `soak_app` on the real
Kuchi v0.1.0 in a pty (Release build, Podman machine on WSL2, concurrent with other test runs): RSS 1664 kB at the
start and 2040 kB from t = 70 s to the end (181 samples, 10 s apart; the only steps, 1664 -> 2036 -> 2040 kB,
come while the frame buffer and Kuchi's output buffer reach their high-water mark in the first big-frame
bursts), growth over the measured part 0 kB (limit 512 kB), slope 0.00 kB/min, `VmData` 744 kB flat, 89590
ticks (about 90000 expected), 246 MB of output drained, clean exit and terminal modes restored. The harness was
also shown to detect a leak (4 KiB per tick) in a control run. Not run: MSVC / Windows (the interposer, the
compile-time lint checks and the soak are Linux / GNU only by design; the other new unit tests were not built with
MSVC), a soak of the real demos, a soak of an ASan build with ASan's fake stack on (it makes RSS creep by itself,
so the soak tests turn it off), a real interactive terminal emulator by hand, and anything that depends on
Kuchi's own hardening (not released). Decisions: [contract.md](contract.md#decisions-made-in-m2).

**Verify:** `ctest -L unit` includes the update pure-path tests; the 30-minute soak shows flat memory (run with the real Kuchi on a tty: configure with `-DCHAKAI_SOAK_SECONDS=1800` and run `ctest -L soak`, see [development.md](development.md#soak-test)); the review checklist exists in the docs.

**Requires:** Kuchi >= v0.1.0 and Irodori >= v0.1.0: M2 needs nothing newer (the soak runs on the real Kuchi v0.1.0). Kuchi's own hardening (input caps, terminal restore after abnormal exit) will ship as Kuchi M2 = v0.4.0 (not released; Kuchi v0.2.0 is the controlling-tty release and Kuchi M1 is v0.3.0); for Chakai that is a note, not a requirement, see Open items in [contract.md](contract.md#open-items).

### M3 — Extension points (release: v0.4.0)
**Goal:** apps can extend the runtime with their own messages and hooks without forking it.

**Deliverables:**
- [ ] Custom message tags for apps
- [ ] Hook for Todomari tick integration
- [ ] Hook for Ryouiki focus routing (optional filter)

**Verify:** `ctest -L unit` has tests that register a custom message tag and each hook through `kuchi_fake`; the two demos still pass `ctest -L integration` unchanged.

**Requires:** Kuchi >= v0.1.0 (no new Kuchi feature is needed for hooks; Kuchi's own hardening releases are a note, not a requirement, see [contract.md](contract.md#requires-and-hardening-notes-m2)); Irodori >= v0.1.0.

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


Features beyond M3: see [roadmap.md](roadmap.md).
