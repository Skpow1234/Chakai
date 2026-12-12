# Chakai - Security notes

## Security notes

- Do not run untrusted bytecode; Chakai is C callbacks you compile.
- Cmd handlers must not `system()` from the core.
- Large paste → many key msgs: apps should debounce if needed; Kuchi caps bytes.
