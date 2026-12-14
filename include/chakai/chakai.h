/*
 * Chakai - app-loop runtime (C17, static library): init / update / view with a
 * mutable model owned by the app. Terminal I/O goes through Kuchi only.
 *
 * The only public header. API status: experimental until v1.0.0
 * (see docs/contract.md).
 *
 * v0.1.0 (M0): ChakaiProgram + chakai_run, key and resize messages, the quit
 * command, and the view frame buffer.
 * v0.2.0 (M1): the tick command (timer messages), batch commands, and Irodori
 * styling helpers for views. Single-threaded: callbacks run on the thread that
 * calls chakai_run.
 * v0.3.0 (M2): hardening. Messages carry a timestamp (ChakaiMsg.time_ms,
 * chakai_now_ms) and a program can return a command from its start-up
 * (chakai_run_with_init_cmd); the update-only mutation rule and the view
 * allocation policy are documented in docs/contract.md.
 * v0.3.1 (additive patch release): ChakaiOptions + chakai_run_ex, with a terminal mode that can
 * open the controlling terminal (needs Kuchi >= v0.2.0) so a program fed by a pipe can run.
 */
#ifndef CHAKAI_CHAKAI_H
#define CHAKAI_CHAKAI_H

#include <kuchi/kuchi.h>
#include <irodori/irodori.h>

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Keep in sync with project(Chakai VERSION ...) in CMakeLists.txt (checked at configure time). */
#define CHAKAI_VERSION_MAJOR 0
#define CHAKAI_VERSION_MINOR 3
#define CHAKAI_VERSION_PATCH 1

/* Largest frame (bytes) a view may produce; longer output fails with CHAKAI_ERR_TOO_LONG. */
#define CHAKAI_MAX_FRAME_LEN ((size_t)1048576)

/*
 * Frame memory the runtime reserves before the first view() call (bytes). A frame
 * up to this size never allocates inside view(); a bigger one grows the buffer
 * once (doubling, up to CHAKAI_MAX_FRAME_LEN) and later frames reuse that memory.
 * See "View allocation policy" in docs/contract.md.
 */
#define CHAKAI_VIEW_PREALLOC ((size_t)16384)

/*
 * Result codes: 0 on success, negative on failure. These are Chakai's own codes
 * (not KuchiError values); ARG / NOMEM / IO share Kuchi's numbers by design.
 */
typedef enum {
    CHAKAI_OK           =  0,
    CHAKAI_ERR_ARG      = -1, /* NULL / invalid argument or program definition */
    CHAKAI_ERR_TERM     = -2, /* the terminal could not be opened or put on the alt screen */
    CHAKAI_ERR_NOMEM    = -3, /* out of memory while building a frame */
    CHAKAI_ERR_IO       = -4, /* poll or present failed (e.g. input closed) */
    CHAKAI_ERR_TOO_LONG = -5, /* a frame exceeded CHAKAI_MAX_FRAME_LEN */
    CHAKAI_ERR_FULL     = -6  /* a fixed-size table is full (batch items, pending ticks) */
} ChakaiError;

/* Static description of a ChakaiError value (never NULL). */
const char *chakai_strerror(int code);

/* ------------------------------------------------------------------ */
/* Messages                                                            */
/* ------------------------------------------------------------------ */

typedef enum {
    CHAKAI_MSG_KEY = 1,    /* key, codepoint, mods */
    CHAKAI_MSG_RESIZE = 2, /* cols, rows (the new size) */
    CHAKAI_MSG_TICK = 3    /* id (of the tick command that fired) */
} ChakaiMsgType;

/*
 * A message handed to update(). Read-only for the app and valid only for the
 * duration of the update() call. Fields not listed for the type are zero.
 * KuchiKey and the KUCHI_MOD_* bits are reused as-is (no parallel enum).
 *   KEY:    key, mods; for KUCHI_KEY_CHAR also codepoint (Unicode scalar value).
 *           Ctrl+C arrives as KUCHI_KEY_CHAR 'c' + KUCHI_MOD_CTRL (raw mode).
 *   RESIZE: cols, rows.
 *   TICK:   id, the id given to chakai_cmd_tick (v0.2.0).
 * Every message (any type) also carries time_ms (v0.3.0): the reading of
 * Chakai's monotonic millisecond clock (the one behind chakai_now_ms) taken when
 * the message was handed to update(). The origin is arbitrary, so only
 * differences mean something; use it to measure elapsed time between messages
 * (animations) instead of keeping a second clock.
 */
typedef struct ChakaiMsg {
    ChakaiMsgType type;
    KuchiKey      key;
    uint32_t      codepoint;
    unsigned      mods;
    int           cols;
    int           rows;
    int           id;      /* appended in v0.2.0 */
    int64_t       time_ms; /* appended in v0.3.0 */
} ChakaiMsg;

/*
 * The monotonic millisecond clock that stamps ChakaiMsg.time_ms and schedules
 * ticks (arbitrary origin, never goes backwards, int64_t so it cannot wrap in
 * practice). Callable from init, init-command, update and view, and from any
 * code of the app.
 */
int64_t chakai_now_ms(void);

/* ------------------------------------------------------------------ */
/* Commands (data returned by update)                                  */
/* ------------------------------------------------------------------ */

typedef enum {
    CHAKAI_CMD_NONE = 0,
    CHAKAI_CMD_QUIT = 1,
    CHAKAI_CMD_TICK = 2,        /* id, after_ms */
    CHAKAI_CMD_TICK_CANCEL = 3, /* id */
    CHAKAI_CMD_BATCH = 4        /* count, items[] */
} ChakaiCmdType;

/* Most commands one batch can hold (nested batches are flattened into it). */
#define CHAKAI_CMD_BATCH_MAX 8

/* Most tick commands that can be pending at once in one chakai_run. */
#define CHAKAI_MAX_TICKS 32

/* One command inside a batch: QUIT, TICK or TICK_CANCEL (never NONE or BATCH). */
typedef struct ChakaiCmdItem {
    ChakaiCmdType type;
    int           id;
    int           after_ms;
} ChakaiCmdItem;

/*
 * A command is plain data; a zero-initialized ChakaiCmd is "none". Build one
 * with the chakai_cmd_* constructors rather than by hand. `type` is always
 * valid to read; the member that goes with it holds the payload:
 *   CHAKAI_CMD_TICK:        tick.id, tick.after_ms (>= 0)
 *   CHAKAI_CMD_TICK_CANCEL: tick.id
 *   CHAKAI_CMD_BATCH:       batch.count (0..CHAKAI_CMD_BATCH_MAX) and the first
 *                           batch.count entries of batch.items
 * It is a union (every member starts with `type`) so that M0 code that
 * initializes it as `ChakaiCmd c = {CHAKAI_CMD_QUIT};` still compiles without
 * -Wmissing-field-initializers warnings.
 */
typedef union ChakaiCmd {
    ChakaiCmdType type;
    struct {
        ChakaiCmdType type;
        int           id;
        int           after_ms;
    } tick;
    struct {
        ChakaiCmdType type;
        int           count;
        ChakaiCmdItem items[CHAKAI_CMD_BATCH_MAX];
    } batch;
} ChakaiCmd;
/* NULL is ignored. */
void chakai_cmd_none(ChakaiCmd *c);
void chakai_cmd_quit(ChakaiCmd *c); /* end the loop; the terminal is restored */

/*
 * Ask for ONE tick message after `after_ms` milliseconds (0 = as soon as the
 * loop is idle). A tick fires once; to repeat, return another tick from the
 * update that handles it. `id` is any int chosen by the app and comes back in
 * ChakaiMsg.id. Arming an id that is already pending replaces it (new deadline).
 * Returns 0, or CHAKAI_ERR_ARG (c == NULL or after_ms < 0; *c is then "none").
 * If the table of CHAKAI_MAX_TICKS pending ticks is full when the runtime arms
 * a new id, chakai_run stops with CHAKAI_ERR_FULL.
 */
int chakai_cmd_tick(ChakaiCmd *c, int id, int after_ms);

/* Drop the pending tick `id` (a no-op if none is pending). Returns 0 or CHAKAI_ERR_ARG (c == NULL). */
int chakai_cmd_tick_cancel(ChakaiCmd *c, int id);

/*
 * Combine `n` commands into one, run in order. `none` entries are dropped and
 * batch entries are flattened, so the result never nests. `out` may be one of
 * cmds. n == 0 or only none entries gives "none". Returns 0, CHAKAI_ERR_ARG
 * (out == NULL, cmds == NULL with n > 0, or a malformed batch entry) or
 * CHAKAI_ERR_FULL (more than CHAKAI_CMD_BATCH_MAX resulting items); on an
 * error *out is set to "none".
 */
int chakai_cmd_batch(ChakaiCmd *out, const ChakaiCmd *cmds, size_t n);

/* ------------------------------------------------------------------ */
/* View output                                                         */
/* ------------------------------------------------------------------ */

/*
 * The frame being built by view(). Opaque; owned by the runtime and valid only
 * inside the view() call. What the app appends is a UTF-8 string with ANSI/VT
 * sequences (typically produced with Irodori); it is passed to kuchi_present
 * verbatim, so clearing stale cells (ESC[K per line, ESC[J at the end) is the
 * view's job. All append functions return 0 on success or a negative
 * ChakaiError; the first failure is sticky and makes the runtime skip that
 * frame and stop with the same error.
 */
typedef struct ChakaiView ChakaiView;

int  chakai_view_append(ChakaiView *v, const char *s, size_t len);
int  chakai_view_puts(ChakaiView *v, const char *s); /* NUL-terminated */
/* Current terminal size (what Kuchi reports now); either out pointer may be NULL. */
void chakai_view_size(const ChakaiView *v, int *cols, int *rows);

/*
 * Styling with Irodori (v0.2.0).
 *
 * Chakai owns the mapping from Kuchi's capability level to Irodori's: NONE ->
 * NONE, 16 -> 16, 256 -> 256, TRUE -> TRUE; any unknown value maps to NONE.
 * IRODORI_COLOR_NONE emits no escape sequences at all, so a view must not rely
 * on color alone (e.g. mark the selected row with text too).
 */
irodori_color_level chakai_color_level_to_irodori(KuchiColorLevel level);
/* The mapped level of the terminal the program runs on (NONE if v is NULL). */
irodori_color_level chakai_view_color_level(const ChakaiView *v);
/*
 * Append `text` rendered with `style` at the terminal's color level
 * (irodori_render: "ESC[...m" text "ESC[0m"; plain when the level or style
 * has nothing to emit). The text is copied verbatim, including any escape
 * sequences in it. Same return values and sticky errors as chakai_view_append;
 * NULL text is CHAKAI_ERR_ARG.
 */
int chakai_view_append_styled(ChakaiView *v, const char *text, IrodoriStyle style);

/* ------------------------------------------------------------------ */
/* Program and run                                                     */
/* ------------------------------------------------------------------ */

/*
 * The app owns the model; `update` is its only mutator (init and free_model run
 * around the loop). `view` receives a const model and may only read it and
 * append to the ChakaiView; it must not allocate (the runtime reserves the frame
 * memory, see CHAKAI_VIEW_PREALLOC). Rules and review checklist:
 * docs/contract.md "Update-only mutation" and docs/review-checklist.md.
 * `update` and `view` are required; `init` and `free_model` may be NULL, and
 * `model` may be NULL for a stateless program.
 */
typedef struct ChakaiProgram {
    void *model;
    void (*init)(void *model);
    void (*update)(void *model, const ChakaiMsg *msg, ChakaiCmd *out_cmd);
    void (*view)(const void *model, ChakaiView *out);
    void (*free_model)(void *model);
} ChakaiProgram;

/*
 * Run the program until update() returns the quit command or an error occurs.
 *
 *   term == NULL : Chakai opens the terminal (kuchi_open) and closes it again.
 *   term != NULL : the caller opened `term` and closes it; Chakai only uses it.
 * In both cases Chakai enters the alternate screen and leaves it before
 * returning, on every path.
 *
 * Sequence: open, enter alt, init, view + present (first frame), then loop:
 * poll -> update -> view -> present. A poll that times out with no tick due
 * redraws nothing. After a quit command no further frame is drawn.
 *
 * Ticks (v0.2.0): the poll timeout is the time left until the earliest pending
 * tick (-1, block forever, when none is pending), so the loop sleeps instead of
 * spinning. A due tick is delivered as CHAKAI_MSG_TICK, earliest deadline first
 * (ties in arming order), before the next poll; but never two ticks in a row:
 * after a tick the next poll uses timeout 0 and an input event that is already
 * waiting goes first, so a 0 ms tick loop cannot starve key events.
 * Pending ticks are dropped when the run ends.
 *
 * Once the terminal is ready, init (if any) runs and free_model (if any) is
 * called exactly once on every later path, after the terminal is restored.
 * On CHAKAI_ERR_ARG / CHAKAI_ERR_TERM neither runs and the app still owns the
 * model.
 *
 * Returns CHAKAI_OK after a quit command, otherwise a negative ChakaiError.
 */
int chakai_run(const ChakaiProgram *prog, KuchiTerm *term);

/*
 * Start-up command (v0.3.0): called once, right after prog->init (if any) and
 * before the first frame, with the model and `out_cmd` already set to "none".
 * The command it writes is executed like one returned by update(): ticks are
 * armed relative to now (chakai_now_ms), a batch runs in order, and a quit
 * command ends the run before any frame is drawn (OK, free_model still runs).
 * CHAKAI_ERR_FULL if it needs more pending ticks than CHAKAI_MAX_TICKS.
 * This is how a program starts a timer or animation without waiting for a key.
 */
typedef void (*ChakaiInitCmdFn)(void *model, ChakaiCmd *out_cmd);

/*
 * chakai_run with a start-up command. `init_cmd` may be NULL, which makes this
 * exactly chakai_run(prog, term). It is a separate function (not a new field of
 * ChakaiProgram) so that existing positional initializers such as
 * `ChakaiProgram p = {&m, NULL, update, view, NULL};` keep compiling without
 * -Wmissing-field-initializers warnings.
 */
int chakai_run_with_init_cmd(const ChakaiProgram *prog, ChakaiInitCmdFn init_cmd, KuchiTerm *term);

/*
 * Run options (v0.3.1, experimental; the names are provisional). A zero-initialized
 * ChakaiOptions (`ChakaiOptions o = {0};`) is exactly today's behavior, and so is a NULL
 * options pointer. Fields are only ever appended, so a zero-initialized struct keeps
 * its meaning in later releases.
 */
typedef enum {
    CHAKAI_TERM_DEFAULT = 0,        /* open the terminal like chakai_run does (kuchi_open: stdin and
                                       stdout must be terminals) */
    CHAKAI_TERM_CONTROLLING_TTY = 1 /* open the process's controlling terminal (kuchi_open_ex with
                                       KUCHI_OPEN_CONTROLLING_TTY, Kuchi >= v0.2.0): the UI and the input
                                       use it, while stdin / stdout may be pipes or files and are never
                                       touched */
} ChakaiTermMode;

typedef struct ChakaiOptions {
    ChakaiTermMode  term_mode; /* 0 = CHAKAI_TERM_DEFAULT */
    ChakaiInitCmdFn init_cmd;  /* start-up command, as for chakai_run_with_init_cmd; NULL = none */
} ChakaiOptions;

/*
 * chakai_run with options (v0.3.1). Chakai opens, uses and closes the terminal itself, in the
 * mode given by opts->term_mode; everything else (alternate screen, loop order, ticks, model
 * lifetime, restore on every path) is as for chakai_run, and the start-up command is the one of
 * chakai_run_with_init_cmd. chakai_run_ex(prog, NULL) and chakai_run_ex(prog, &zero_options)
 * are exactly chakai_run(prog, NULL).
 *
 * CHAKAI_ERR_ARG (neither init nor free_model runs, the app still owns the model): invalid
 * program, or opts->term_mode is not a ChakaiTermMode value. CHAKAI_ERR_TERM (same rules): the
 * terminal could not be opened, which in controlling-tty mode includes "this process has no
 * controlling terminal". Chakai never exits the process and never prints.
 *
 * The options do not carry a caller-owned terminal in v0.3.1 (an open item in docs/contract.md);
 * a caller that opened its own KuchiTerm still uses chakai_run / chakai_run_with_init_cmd.
 */
int chakai_run_ex(const ChakaiProgram *prog, const ChakaiOptions *opts);

#ifdef __cplusplus
}
#endif

#endif /* CHAKAI_CHAKAI_H */
