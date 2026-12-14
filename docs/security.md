# Chakai - Security notes

## Security notes

- Do not run untrusted bytecode; Chakai is C callbacks you compile.
- Cmd handlers must not `system()` from the core.
- Large paste → many key msgs: apps should debounce if needed; Kuchi caps bytes. (Input caps and terminal
  restore after abnormal exit are being hardened in Kuchi's own M2, to be released as Kuchi v0.4.0; Chakai
  pins Kuchi v0.1.0 and does not depend on them, see [contract.md](contract.md#open-items).)
- Memory: the frame buffer is bounded by `CHAKAI_MAX_FRAME_LEN` (1 MiB) and is the only heap use in
  `src/` (audited by a test); pending ticks and batches are fixed-size tables, so a program cannot make the
  runtime grow without bound. The soak test ([development.md](development.md#soak-test)) checks this
  against the real Kuchi. A program's own model is the app's responsibility.
- A `view` that writes the model or allocates is a bug, not a vulnerability, but it breaks the replay
  and soak guarantees: use the [review checklist](review-checklist.md).
