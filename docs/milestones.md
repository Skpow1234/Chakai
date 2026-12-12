# Chakai - Milestones

## Milestones

### M0 — Skeleton
- [ ] `ChakaiProgram` + `chakai_run`
- [ ] Key + resize msgs from Kuchi
- [ ] Quit command restores terminal

**Exit:** counter demo (key increments, q quits).

### M1 — Commands + second demo
- [ ] Tick command
- [ ] Batch commands
- [ ] Static menu demo sharing the same loop
- [ ] View uses Irodori for basic styling

**Exit:** two demos, one runtime.

### M2 — Hardening
- [ ] Update-only mutation documented + sample lint/review checklist
- [ ] No alloc in view (or arena scratch policy)
- [ ] 30-minute soak: flat memory
- [ ] Unit tests for update pure paths

### M3 — Extension points
- [ ] Custom message tags for apps
- [ ] Hook for Todomari tick integration
- [ ] Hook for Ryouiki focus routing (optional filter)

---

## Success metrics

1. Non-author builds a multi-view app with public headers only.
2. Two official demos share one loop without forking runtime code.
3. Killing the process still leaves the shell usable (via Kuchi restore).
4. Widget authors never need to open a console.
