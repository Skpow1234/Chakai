# Chakai - Relations

## Place in the stack

```text
Toi / Ishidatami / Todomari / Ryouiki
              │
           Chakai   ← you are here
           ╱    ╲
     Irodori    Kuchi
```

| May depend on | Must not |
|---------------|----------|
| **Kuchi**, **Irodori** | Call `printf` / console APIs; know concrete widgets |

---

## Relation to other packages

| Package | Relationship |
|---------|----------------|
| **Kuchi** | Event source + present sink |
| **Irodori** | View styling / width |
| **Ishidatami** | Widgets implemented as update/view fragments |
| **Toi** | Forms as Chakai programs / sub-models |
| **Todomari** | Produces value msgs on tick |
| **Ryouiki** | Routes key/mouse to focused region |
| **Enpei** | Hosts `chakai_run` over SSH PTY |
| **Kogatana** | May use a thin one-shot Chakai program |
