# Chakai - Tech stack

## Tech stack

| Choice | Recommendation |
|--------|----------------|
| Language | **C17** |
| Compilers | MSVC, clang/gcc |
| Build | CMake target `chakai` (static), exported as `Chakai::chakai`; upstream deps fetched by git tag via FetchContent (see [development.md](development.md#dependencies)) |
| Containers | Podman (Linux gcc image via `Containerfile`); see [development.md](development.md) |
| Test | Model update unit tests (pure msgs → state); loop tests with `kuchi_fake` (`unit`); demos on a real tty with real Kuchi (`integration`) |
| Deps | Fetched by tag via FetchContent (see [development.md](development.md#dependencies)); the list and versions are in [relations.md](relations.md#requires) |
