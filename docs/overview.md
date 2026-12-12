# Chakai

**茶会** — *tea gathering / session*  
App-loop runtime for the Chakai Stack. C17 static library.

Inspiration (ideas only, not an API clone): **Bubble Tea** — Elm-style
`init` / `update` / `view`. **Chakai** is the ritual center of the stack: a
session where messages arrive, the model changes, and a view is served.

---

## What we are building

A small **program runtime** that:

1. Owns the event loop (via **Kuchi** for I/O)
2. Calls user `init` / `update` / `view` / `free_model`
3. Treats **commands as data** (tick, quit, batch, future I/O) — not hidden threads inside widgets
4. Uses a **mutable model by pointer** (immutable Elm copies fit C poorly)
5. Presents each frame through Kuchi after `view`

Apps depend on Chakai. Widgets (**Ishidatami**) and forms (**Toi**) are
Chakai citizens, not alternate frameworks.

Chakai is an independent repo, consumable by git tag (`Chakai::chakai`). What it
requires from upstream is listed in [relations.md](relations.md#requires);
cloning this repo alone is enough to build and unit-test it.

### In scope (MVP → v1; upstream per [relations.md](relations.md#requires))

| Area | Details |
|------|---------|
| Program struct | Function pointers + opaque model |
| Messages | Key, resize, tick, quit, custom app msgs |
| Commands | At least: none, quit, tick, batch |
| Loop | Wait → update → run cmd → view → present |
| Integration | Kuchi events in; Kuchi present out |
| Style | Views may use **Irodori** buffers/strings |

### Out of scope (early)

- Owning a widget catalog (that is **Ishidatami**)
- Forms DSL (**Toi**)
- Animation math (**Todomari**)
- Hit-testing (**Ryouiki**)
- SSH hosting (**Enpei**)
- Painting from worker threads
- Cloning Bubble Tea’s Go API surface

---

## Summary

| Question | Answer |
|----------|--------|
| What is Chakai? | The **init/update/view** session runtime |
| MVP? | Loop + key/resize + quit/tick + two demos |
| Hardest parts? | Cmd design, ownership, resisting “just printf” |
| Not a Go port? | Mutable model, C idioms, Japanese product name |
