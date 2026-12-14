# Chakai - Relations

## Requires

| Dependency | Kind | Min version | Linked in | Used for |
|------------|------|-------------|-----------|----------|
| Kuchi | hard | v0.1.0 (M0) | core | Event source + present sink |
| Irodori | hard | v0.1.0 (M0) | core | View styling / width |

This table is the only authoritative statement of Chakai's dependencies; other
docs point here. Chakai fetches both by git tag (see
[development.md](development.md#dependencies)).

Notes:

- **Kuchi versions.** Chakai's pin and minimum stay v0.1.0 for M0, M1, M2 and M3: nothing in these milestones
  needs a newer Kuchi (the M2 soak runs on the real Kuchi v0.1.0). Kuchi's numbering has since moved
  on: v0.2.0 is its controlling-tty release, its M1 is being released as v0.3.0 and its M2 (hardening:
  terminal restore after abnormal exit, input caps) will be v0.4.0, not released yet. Those hardening
  items improve the "killing the process leaves the shell usable" metric for apps built on Chakai, but they
  are not a Chakai requirement; they are recorded as a note in
  [contract.md](contract.md#open-items).
- **Irodori** is linked from M0 so the view/buffer types are available from the
  first release. The first Chakai milestone whose deliverables actually style a
  view with it is M1 ("View uses Irodori for basic styling").
- **Ownership rule:** Chakai owns the mapping from Kuchi's capability level
  (`KuchiColorLevel`) to Irodori's `irodori_color_level`. Irodori does not depend
  on Kuchi; Kuchi does not know Irodori.
- Per-milestone minimum upstream tags are in [milestones.md](milestones.md).

---

## Layering rules

| May depend on | Must not |
|---------------|----------|
| **Kuchi**, **Irodori** (exactly the Requires table above) | Call `printf` / console APIs; know concrete widgets; depend on any package that sits above it in the stack |

Chakai only knows its upstream. Anything that builds on Chakai is listed below
as informational and is not a promise.

---

## Place in the stack

```text
 Toi / Ishidatami / Todomari / Ryouiki / Enpei / Kogatana   (informational:
              │                                              consumers, not
              │  use Chakai                                  required by Chakai)
              ▼
           Chakai   ← you are here
           ╱    ╲
          ▼      ▼        (upstream: the Requires table)
     Irodori    Kuchi
```

Irodori and Kuchi are siblings in the stack with no dependency between them;
Chakai is where they meet.

---

## Relation to other packages

Rows for **Kuchi** and **Irodori** are upstream (see Requires). All other rows
are informational and not a promise; Chakai has no knowledge of them.

| Package | Relationship |
|---------|----------------|
| **Kuchi** | Upstream: event source + present sink |
| **Irodori** | Upstream: view styling / width |
| **Ishidatami** | Informational: widgets can be written as update/view fragments; they integrate via messages and do not link Todomari or Ryouiki |
| **Toi** | Informational: forms can be Chakai programs / sub-models |
| **Todomari** | Informational: values can arrive as Chakai msgs via an optional glue target on its side (`todomari_chakai`) |
| **Ryouiki** | Informational: focus/hit-test results can be routed as key/mouse msgs via an optional glue target on its side (`ryouiki_chakai`) |
| **Enpei** | Informational: may host `chakai_run` over an SSH PTY |
| **Kogatana** | Informational: may use a thin one-shot Chakai program |
