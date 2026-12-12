# Chakai - Contract

What Chakai exposes to anything that builds on it. Derived from the layout and
API sketch in [architecture.md](architecture.md); nothing here adds new APIs.

## Public headers

| Header | Purpose | Stability |
|--------|---------|-----------|
| `include/chakai/chakai.h` | The whole public surface: `ChakaiProgram`, `ChakaiMsg`, `ChakaiCmd`, `chakai_run`, `chakai_cmd_*` constructors, version macros | experimental until v1.0.0 |

Everything under `src/` is internal and not installed. The public surface is
meant to stay small enough to explain on one diagram.

---

## Versioning

- Tags follow the shared scheme: M0 -> `v0.1.0`, M1 -> `v0.2.0`, M2 -> `v0.3.0`,
  M3 -> `v0.4.0` (see [milestones.md](milestones.md)).
- `v1.0.0` = the success metrics in milestones.md are met and this contract is
  declared stable.
- All `0.x` releases: a minor bump **may** break the API.
- Version macros in `chakai/chakai.h`: `CHAKAI_VERSION_MAJOR`,
  `CHAKAI_VERSION_MINOR`, `CHAKAI_VERSION_PATCH`.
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
| `chakai_run` | experimental | Core entry point; signature of the terminal handle is still loosely typed in the sketch |
| `ChakaiMsg` (key, resize, tick, quit) | experimental | Message set grows in M1; custom app message tags arrive in M3 |
| `ChakaiCmd` and `chakai_cmd_none` / `_quit` / `_tick` | experimental | Commands are data; batch is added in M1 |
| Extension hooks (custom msg tags, external tick / focus-routing hooks) | experimental | Planned for M3; shape not decided |
| Anything under `src/` | internal | Not part of the contract |

Everything is `experimental` until v1.0.0. `ChakaiProgram` + `chakai_run` are
the obvious core and are the last things expected to change.

---

## Conventions

- **Prefix:** public symbols use `chakai_` (types `Chakai*`, macros `CHAKAI_*`).
- **Ownership / lifetime:** the app owns the model; Chakai only passes the
  pointer to the callbacks and calls `free_model` once on exit. `update` is the
  only mutator of the model. `ChakaiMsg` pointers are valid only for the
  duration of the `update` call.
- **Error handling:** functions return `int` status (0 = ok, non-zero = error),
  as in the sketch. The exact error code set is not decided (see Open items).
- **Thread safety:** the loop is single-threaded; callbacks run on the thread
  that calls `chakai_run`. Workers never paint; they may only enqueue messages
  (the enqueue API is not part of the contract yet).
- **No hidden global state, no console I/O:** all terminal I/O goes through
  Kuchi; Chakai never calls `printf` or console APIs and never calls `system()`
  from the core.
- **Static library only:** source compatibility between tags is the goal
  (within the 0.x rule above); there is no ABI promise.

---

## Compatibility

Current version works with the upstream versions in the Requires table
([relations.md](relations.md#requires)):

| Chakai | Kuchi | Irodori |
|--------|-------|---------|
| v0.1.0 (M0) | >= v0.1.0 | >= v0.1.0 |

Later rows are tracked per milestone in [milestones.md](milestones.md) and
recorded in `CHANGELOG.md` as releases are cut.

---

## Open items

Contract-level decisions that are **not** made yet:

- Type of the `term` argument of `chakai_run` (the sketch uses `void *` with a
  `KuchiTerm*` comment) and whether Chakai opens/closes the terminal itself or
  the caller does.
- Concrete type of the `view` output buffer (`void *out_buf` in the sketch).
  Kuchi v0.1.0 decided that `kuchi_present` takes a UTF-8 ANSI string
  (`const char *` + length), so `view` most likely produces an Irodori-styled
  string; the exact type is still to be confirmed.
- Layout and construction of `ChakaiMsg` / `ChakaiCmd` (opaque vs public
  structs) and the batch command API.
- Error code set returned by `chakai_run`.
- Policy for allocation in `view` (no alloc vs arena scratch) and, if it needs
  caller-supplied buffers from Irodori, which Irodori tag provides them (M2).
- Shape of the M3 extension hooks (custom message tags, external tick source,
  optional focus-routing filter).
- Thread-safe message enqueue API for worker threads (not planned before it is
  designed).
