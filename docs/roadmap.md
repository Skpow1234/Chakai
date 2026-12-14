# Chakai - Roadmap

A backlog of features that could come **after** the current milestones (M0..M3 in
[milestones.md](milestones.md); this file does not add, renumber or change any of them). Nothing here is a
promise, a release plan or a commitment to a tag: items are ordered by theme, not by date, and an item may
change shape or be dropped when it is designed. Every item still has to respect the
[contract](contract.md) rules (update-only mutation, no allocation in `view`, the frame buffer as the only
heap user in `src/`, no `system()` in the core) unless its design explicitly revises them.

How to read the tables:

| Column | Meaning |
|--------|---------|
| Needs | Upstream repo and minimum tag the item depends on. `none` = Chakai alone. `tag TBD` = the upstream release that provides it does not exist or is not decided yet (Chakai pins Kuchi v0.2.0 and Irodori v0.1.0, see [relations.md](relations.md#requires)); a roadmap item never changes the pins by itself; the one exception was the controlling-terminal option, which raised the Kuchi minimum from v0.1.0 to v0.2.0 in the patch release v0.3.1 that ships it |
| Priority | P1 = blocks real applications or other roadmap items; P2 = clearly useful; P3 = nice to have |
| Status | Done = implemented in the tree (the release that carries it is named; names may still be provisional); Decided = the approach is chosen (names may still change), not implemented; Planned = wanted, design pending; Idea = to be evaluated, may be dropped |
| (found in review) | Not in the original wish list; added while reviewing what a mature runtime needs |

## Shipped (for context)

| Release | Delivered |
|---------|-----------|
| v0.1.0 (M0) | Loop, key + resize messages, quit command, counter demo |
| v0.2.0 (M1) | One-shot tick with id (arm, cancel, replace), batch, Irodori styling in views, static menu demo |
| v0.3.0 (M2) | Update-only mutation rule + checklist, view allocation policy, `ChakaiMsg.time_ms` / `chakai_now_ms`, start-up command (`chakai_run_with_init_cmd`), 30-minute soak |
| v0.3.1 (patch) | Run options (`ChakaiOptions`, `chakai_run_ex`): controlling-terminal mode for programs fed by a pipe, start-up command in the options; Kuchi pin v0.2.0 |

M3 (custom message tags, Todomari tick hook, Ryouiki focus-routing hook) is tracked only in
[milestones.md](milestones.md); rows below that build on it say so.

---

## Input and terminal events

| Feature | What it is / why | Needs | Priority | Status |
|---------|------------------|-------|----------|--------|
| Mouse messages | Click, release, drag, wheel and motion messages with position and modifiers; plus an enable / disable switch (a program option, see [Program options](#program-options)) so apps that do not want the mouse never receive it | Kuchi mouse reporting (tag TBD) | P1 | Planned |
| Bracketed paste message | A paste arrives as one message (not as thousands of key messages), so an app can insert it atomically; see the paste note in [security.md](security.md) | Kuchi paste events (tag TBD) | P1 | Planned |
| Focus / blur messages | The terminal gained or lost focus; lets an app pause animation or dim itself | Kuchi focus reporting (tag TBD) | P2 | Planned |
| Initial window-size message | One resize message before the first `update`, so a program no longer has to read `chakai_view_size` itself; open item from Toi. Held back in M2 because it changes the `update` count of existing programs, so it ships together with the message tags | none (builds on M3 tags) | P1 | Planned |
| Resize debouncing | Coalesce a burst of resize events into one message (drag-resizing a window) | none | P2 | Planned |
| Enhanced key reporting (found in review) | Key release / repeat and unambiguous modifier reporting where the terminal supports it; needs a decision on how `ChakaiMsg` carries it | Kuchi (tag TBD) | P3 | Idea |
| Terminal theme query message (found in review) | Light / dark background (and default colors) delivered as a message so views can pick a palette | Kuchi capability query (tag TBD); Irodori for the palette | P3 | Idea |

## Commands and scheduling

| Feature | What it is / why | Needs | Priority | Status |
|---------|------------------|-------|----------|--------|
| Sequence command | Run command B only after A has finished. M1 found nothing to wait for with tick / cancel / quit only, so this arrives together with commands that have a result (external program, async task) | none | P1 | Planned |
| After / timeout command | Deliver an app-defined message after a delay or a deadline, cancellable by id; a tick that carries a custom message instead of only an id | none (builds on M3 tags) | P2 | Planned |
| `every(interval)` aligned to the clock | Repeating command that stays aligned to the monotonic clock without the drift of "re-arm a tick from `update`"; stoppable by id | none | P2 | Planned |
| Debounce / throttle helpers | Collapse a burst of messages into one (search-as-you-type, resize) with a timer under the hood; the policy stays in the app | none | P3 | Idea |
| Quit variants | Quit with an exit code (returned by `chakai_run` or a result accessor); quit after the current frame; abort without a final frame | none | P1 | Planned |
| Interrupt message | An interrupt (signal, or the interrupt key when the terminal is not in raw mode, for example around an external program) arrives as a message instead of killing the process; depends on the signal policy | none (see [Program options](#program-options)) | P2 | Planned |
| Run an external program | Suspend the TUI (leave alt screen, restore the terminal), run `$EDITOR` or a shell, resume and redraw, and deliver the exit status as a message. The `system()` ban in the core means the spawn lives behind an explicit, opt-in command, not in `update` | Kuchi suspend / resume of terminal modes (tag TBD) | P1 | Planned |
| Subscriptions / long-running sources | First-class event sources next to ticks: a readable file descriptor, a child process's output, a timer; each with an id, cancellable, delivering messages | Kuchi poll on extra descriptors (tag TBD) | P2 | Planned |
| Set window title command | Command that sets the terminal title; text sanitized by the runtime | Kuchi (a way to write the escape outside a frame; tag TBD) or none if frames may carry it | P2 | Planned |
| Clipboard write command | Copy text to the system clipboard through the terminal (OSC 52); off by default, opt-in per program, size-capped | Kuchi capability report (tag TBD) | P3 | Idea |
| Async task command (found in review) | Run a function on a worker and deliver its result as a message; the model is never touched by the worker | none (builds on message injection) | P2 | Idea |
| Cancel for every command kind (found in review) | Today only ticks can be cancelled; give every long-lived command an id and one cancel form | none | P2 | Idea |
| Configurable command limits (found in review) | `CHAKAI_MAX_TICKS` (32) and `CHAKAI_CMD_BATCH_MAX` (8) become configurable without allocation (open item in the contract) | none | P3 | Idea |
| Cursor command (found in review) | Show / hide and place the cursor (text inputs need it), as a command or a field of the frame | Kuchi cursor control (tag TBD) | P2 | Planned |
| Bell / notification command (found in review) | Ring the terminal bell or request a desktop notification where supported; opt-in | Kuchi (tag TBD) | P3 | Idea |

## Runtime and concurrency

| Feature | What it is / why | Needs | Priority | Status |
|---------|------------------|-------|----------|--------|
| External message injection + concurrency model | Thread-safe send of a message from another thread or a signal handler, waking the loop from `kuchi_poll`; a documented concurrency model (one loop thread, workers only enqueue, never paint, bounded queue with a stated overflow policy). Today the contract says the enqueue API is not designed yet | Kuchi poll wake-up from another thread (tag TBD) | P1 | Planned |
| Suspend / resume (Ctrl+Z) | Stop the process with the terminal restored and, on continue, re-enter the alt screen, redraw and keep the model; optional resume message | Kuchi suspend / resume support (tag TBD) | P2 | Planned |
| Crash-safe terminal restore | The terminal is restored after abnormal exit (fatal signals, `kill`) | Kuchi >= v0.4.0 (Kuchi M2, not released) | P1 | Planned |
| Debug log sink (file) | While the screen is in use nothing may print; the runtime and the app write debug lines to a file the developer can tail, with a clear opt-in | none | P2 | Planned |
| Optional logging bridge | Forward the runtime's internal events (message dispatched, command run, frame size) to an app-provided callback so apps can plug their own logger | none | P3 | Idea |
| Stream-based I/O | Run a program over caller-provided input and output streams instead of the process terminal, so a host can serve remote sessions (needed by the SSH host Enpei); includes size and capability reporting from the host | Kuchi stream backend (tag TBD) | P2 | Planned |
| Several runtimes in one process (found in review) | Today one `chakai_run` per process (Kuchi allows one open terminal); a session host needs one program per connection | Kuchi multiple terminals (tag TBD) | P3 | Idea |
| Quit interception hook (found in review) | Let an app confirm or veto a quit request (unsaved changes) before the run ends | none (builds on M3 hooks) | P3 | Idea |

## Rendering

| Feature | What it is / why | Needs | Priority | Status |
|---------|------------------|-------|----------|--------|
| Inline (non-alt-screen) mode | Render under the shell prompt in the main screen with height management (grow / shrink the region, restore the cursor on exit); open item in the contract. Needs a rule for frames taller than the screen | Kuchi inline output (tag TBD) | P1 | Planned |
| Print above the UI | Emit lines into the scrollback while the live UI stays at the bottom (logs, completed items); inline mode only | Kuchi (tag TBD); inline mode above | P1 | Planned |
| Alt screen as a runtime command (found in review) | Enter / leave the alt screen while running (a pager inside an inline program); today it is fixed for the whole run | Kuchi (already has enter / leave) | P3 | Idea |
| Line-diff renderer | Repaint only the lines that changed since the last frame instead of the whole frame (full redraw first was the M0 choice); must stay allocation-free after the high-water mark, and aware of wide glyphs | none (Irodori width rules) | P2 | Planned |
| Frame coalescing and frame skip | Cap the frame rate and skip or merge frames when messages arrive faster than the terminal drains (the tick loop and paste bursts); the last state always gets drawn | none | P2 | Planned |
| Synchronized updates | Wrap each frame in the terminal's synchronized-update sequence so large repaints do not tear | Kuchi capability report (tag TBD) | P3 | Planned |
| Very large view / frame policy | What happens past `CHAKAI_MAX_FRAME_LEN` (1 MiB): truncate, error, or a larger configurable cap; optional caller-supplied buffer for allocation-free embedding (open item in the contract) | none | P2 | Planned |
| Untrusted-text helper (found in review) | Strip or escape control sequences from text that did not come from the app (file names, remote data) before it reaches a frame; Irodori copies text verbatim | none (or Irodori, tag TBD) | P2 | Planned |
| Color degrade follow-up (found in review) | Use Irodori's RGB -> 256 -> 16 degrade in `chakai_view_append_styled` once it exists (open item in the contract) | Irodori (tag TBD) | P3 | Idea |

## Program options

| Feature | What it is / why | Needs | Priority | Status |
|---------|------------------|-------|----------|--------|
| Options struct + new entry point | One place for run-time choices: terminal mode, alt screen on / off, mouse mode, frame-rate cap and coalescing, input source and output sink, color-level override, signal policy. A new function rather than a new `ChakaiProgram` member, for the same reason as `chakai_run_with_init_cmd`: positional initializers must keep compiling under `-Werror`. Zero-initialized options = today's behavior. **Done (first fields, release v0.3.1):** the terminal mode, with a controlling-tty value, and the start-up command, via `ChakaiOptions` and `chakai_run_ex` (provisional names; this row first called the function `chakai_run_with_options`); see [contract.md](contract.md#decisions-v031-controlling-terminal-option) and the [patch release note](milestones.md#patch-release-note-controlling-terminal-option-v031). The other fields stay gated by their own items | Kuchi >= v0.2.0 for the terminal mode (v0.3.1); none for the rest (each field is gated by its own item) | P1 | Done (terminal mode and start-up command, v0.3.1); the rest Planned |
| Controlling-terminal run | Run a program on the controlling terminal when stdin / stdout are pipes (a pager such as Yomi's `cmd \| yomi`): the terminal-mode field of the options struct above, `kuchi_open_ex` with `KUCHI_OPEN_CONTROLLING_TTY`; failure is an error return, never an exit | Kuchi >= v0.2.0 | P1 | Done (v0.3.1) |
| Color-level override | Force none / 16 / 256 / true color regardless of what Kuchi detects (tests, recordings, CI logs) | none | P3 | Planned |
| Signal handling policy | Choose who handles interrupt / terminate / stop / continue signals: Kuchi's restore only (today), Chakai turning them into messages, or the app. Today Chakai installs no handlers | Kuchi (coordination; tag TBD) | P2 | Planned |

## Testing and tooling

| Feature | What it is / why | Needs | Priority | Status |
|---------|------------------|-------|----------|--------|
| Headless / test mode | Public driver that runs a program with no terminal: feed scripted messages, step the loop, capture frames. Today this exists only as the test-side `kuchi_fake`; apps need it as a supported API | none | P1 | Planned |
| Golden-frame helpers | Compare a captured frame (or a styled-stripped version) with a stored golden file and show a readable diff, for apps' own tests | none | P2 | Planned |
| Deterministic clock injection | Replace the monotonic clock for a run, so ticks and `time_ms` are reproducible without sleeping (the unit tests do it internally through the fake) | none | P1 | Planned |
| Message record and replay (found in review) | Record the message stream of a session and replay it headless to reproduce a bug | none (builds on headless mode) | P2 | Idea |
| Fuzzing (found in review) | Fuzz event decoding, command execution and the batch / tick tables with sanitizers | none | P3 | Idea |
| Frame-time and allocation benchmarks (found in review) | A benchmark target that tracks time per frame, bytes written and heap calls, to guard the renderer items above | none | P3 | Idea |

## Composition and extension

| Feature | What it is / why | Needs | Priority | Status |
|---------|------------------|-------|----------|--------|
| Custom message tags | Apps register their own message types (M3 deliverable); the base for most items on this page that add message types | none | P1 | Planned (M3) |
| Focus routing hook | Optional filter that lets a focus / hit-test package route key and mouse messages (M3 deliverable); Chakai does not link it | none (Ryouiki's glue target is on its side) | P2 | Planned (M3) |
| Sub-model routing | Helpers to embed a child program (a form, a widget) in a parent: route messages to the focused child, merge its commands | none (builds on M3 tags) | P2 | Planned |
| Command mapping (found in review) | Wrap the commands a child returns so their result messages come back tagged for that child | none (builds on M3 tags) | P2 | Idea |
| Message filtering / middleware | A hook that sees every message before `update` and may transform, drop or log it (global quit key, input remapping, tracing) | none (builds on M3 hooks) | P2 | Planned |
| Global key bindings | A small table of keys handled before `update` (quit, help, suspend) that apps opt into | none (builds on middleware) | P3 | Planned |
| Key map and help text (found in review) | Declarative key maps with generated "key - action" help lines; likely lives in the widget package rather than here | none | P3 | Idea |

## Platform and accessibility

| Feature | What it is / why | Needs | Priority | Status |
|---------|------------------|-------|----------|--------|
| Windows console parity notes | Document and test what differs on the Windows console (key and mouse coverage, paste, resize, color levels, suspend, signals); the clock already has a Windows path but nothing is verified there | Kuchi Windows backend (tag TBD) | P2 | Planned |
| Windows build and tty tests (found in review) | MSVC build and unit tests in CI, plus an automated console test (the Linux-only checks in the milestones status notes) | none | P2 | Planned |
| Accessibility / reduced-motion plumbing | One flag (option or environment) exposed to views and commands, so an app can stop animation and avoid color-only meaning; Chakai only carries the flag, apps decide | none | P3 | Planned |
| Plain output mode (found in review) | A defined behavior when stdout is not a terminal or the user wants linear output (refuse, or print the final frame) | Kuchi (non-tty behavior; tag TBD) | P3 | Idea |

## Documentation and examples

| Feature | What it is / why | Needs | Priority | Status |
|---------|------------------|-------|----------|--------|
| Examples gallery | A set of small runnable programs beyond `counter` and `static_menu`, each exercising a part of the runtime (candidates below); every example gets a pty test | per example (below) | P2 | Planned |
| Stabilization pass for v1.0.0 (found in review) | Review every `experimental` row in [contract.md](contract.md#api-stability), freeze the surface, add the missing "since" notes; the criteria are the success metrics in [milestones.md](milestones.md#success-metrics) | none | P2 | Planned |

Gallery candidates:

| Example | Exercises | Needs |
|---------|-----------|-------|
| Spinner / progress | Repeating tick or `every`, reduced-motion flag | none |
| List / detail | Sub-model routing, resize, scrolling | none (Ishidatami widgets optional) |
| Form | Sub-models, focus order, paste | Toi (optional) |
| Dashboard | Subscriptions, frame coalescing, line-diff renderer | none |
| File picker | Async task command, untrusted-text helper | none |
| Text editor | Paste, mouse, cursor command, run external program | none |

---

## Open questions

- **Entry point shape.** Done in v0.3.1 for the terminal mode: one options struct (`ChakaiOptions`) and one new function (`chakai_run_ex`), names provisional. Still open: one struct for every later feature, or one function per feature? The M2 lesson (positional `ChakaiProgram` initializers) rules out new members, but a growing options struct has the same risk later.
- **Messages with payloads.** `ChakaiMsg` is a flat struct with no pointers. A paste, a clipboard answer or a process exit text does not fit; options are chunked messages, a length plus a pointer valid only during `update`, or a side buffer owned by the runtime.
- **Does `ChakaiMsg` keep reusing `KuchiKey`** once custom tags, mouse and focus messages exist (already an open item for M3)?
- **Heap rule.** The frame buffer is the only heap user in `src/` and a test audits it. A message queue for injection, subscriptions and a diff renderer need memory: fixed-size tables with a stated overflow policy, or an audited exception?
- **Who owns the renderer.** Does line-diff live in Chakai (on top of a verbatim present) or in Kuchi (which already owns an output buffer)? Same question for inline-mode height management.
- **Spawning vs the `system()` ban.** Where does an external-program command live so the core never calls `system()`: an opt-in module, a callback the app provides, or Kuchi?
- **Subscription ownership.** Who closes a descriptor on cancel or on quit, and what happens to messages still queued from a cancelled source?
- **Sequence semantics.** What does "finished" mean for each command kind, and how does a sequence report failure of a step?
- **Signals.** Should Chakai ever install handlers, given the contract says process-level restore is Kuchi's job?
- **Security defaults.** Which of title, clipboard, notifications and hyperlinks are off unless enabled, and what is sanitized by the runtime versus the app? See [security.md](security.md).
- **Upstream timing.** Many rows wait for Kuchi releases that do not exist yet; which of them are worth a request to Kuchi now, and which wait for a Chakai design first?
- **Remote sessions.** Does stream-based I/O need a Kuchi change, or can Chakai drive a host-provided pty through the existing terminal path?
