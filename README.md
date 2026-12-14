# Chakai

**茶会** — *tea gathering / session*  
App-loop runtime for the Chakai Stack. C17 static library.

**Requires:** Kuchi >= v0.2.0, Irodori >= v0.1.0 (see [docs/relations.md](docs/relations.md#requires)). Version 0.3.1 (patch release; not tagged yet) adds the controlling-terminal option, `chakai_run_ex` with `ChakaiOptions` (experimental, provisional names), so a program fed by a pipe (`cmd | app`) can run on the controlling terminal; that is why the Kuchi minimum is v0.2.0 (v0.1.0 through v0.3.0).

## Documentation

All project documentation lives in [`docs/`](docs/).

| Doc | What it covers |
|-----|----------------|
| [docs/overview.md](docs/overview.md) | What the project is, in/out of scope, summary |
| [docs/architecture.md](docs/architecture.md) | Suggested layout, API sketch, best approaches, tradeoffs |
| [docs/relations.md](docs/relations.md) | Requires (dependencies), place in the stack and relation to other packages |
| [docs/contract.md](docs/contract.md) | Public headers, versioning, API stability |
| [docs/tech-stack.md](docs/tech-stack.md) | Language (C17), build, platform and library choices |
| [docs/milestones.md](docs/milestones.md) | Milestones M0-M3 and success metrics |
| [docs/roadmap.md](docs/roadmap.md) | Backlog of features planned beyond M3 (not a release plan) |
| [docs/review-checklist.md](docs/review-checklist.md) | Review checklist and sample lint for programs: `update` is the only mutator of the model |
| [docs/security.md](docs/security.md) | Security considerations and threat notes |
| [docs/development.md](docs/development.md) | Build, test and run locally (Podman and native gcc), dependencies and fakes |

## Root files

- `CHANGELOG.md` — release notes
- `Containerfile` — Linux gcc build/test image for Podman or Docker
- `CONTRIBUTING.md` - rules: compile and test before pushing; at least 5 unit tests per feature (read it before contributing)

## How to reference these docs

- **Inside this repo:** use relative links, e.g. `[architecture](docs/architecture.md)` from the root, or `[relations](relations.md)` between docs.
- **To a section:** append the heading anchor, e.g. `docs/milestones.md#milestones`.
- **From another project:** use plain text `Chakai/docs/<doc>.md` or the GitHub URL `https://github.com/Skpow1234/Chakai/blob/main/docs/<doc>.md`. Repos are independent; the sibling-folder layout (`Foundation/`) is only a local convenience.
- **In chat or commits:** use the short form `Chakai/docs/<doc>.md` (for example `Chakai/docs/tech-stack.md`).

## Tech stack at a glance

C17. See [docs/tech-stack.md](docs/tech-stack.md) for details.

Build and run: [docs/development.md](docs/development.md) (Podman `Containerfile` included).
