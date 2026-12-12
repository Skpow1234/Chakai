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
- [ ] `ChakaiProgram` + `chakai_run`
- [ ] Key + resize msgs from Kuchi
- [ ] Quit command restores terminal

**Exit:** counter demo (key increments, q quits).

**Verify:** `ctest -L unit` passes (loop, quit and resize handling against `kuchi_fake`); on a real tty, the `counter` demo increments on a key press and `q` quits leaving the shell usable (`ctest -L integration`).

**Requires:** Kuchi >= v0.1.0 (event source + present sink, terminal open/restore); Irodori >= v0.1.0 (view styling/width types linked by the core).

### M1 — Commands + second demo (release: v0.2.0)
**Goal:** a command system (tick, batch) driving a second demo on the same loop.

**Deliverables:**
- [ ] Tick command
- [ ] Batch commands
- [ ] Static menu demo sharing the same loop
- [ ] View uses Irodori for basic styling

**Exit:** two demos, one runtime.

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
