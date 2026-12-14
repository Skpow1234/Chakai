/*
 * Chakai - app-loop runtime (C17, static library): init / update / view with a
 * mutable model owned by the app. Terminal I/O goes through Kuchi only.
 *
 * The only public header. API status: experimental until v1.0.0
 * (see docs/contract.md).
 *
 * v0.1.0 (M0): ChakaiProgram + chakai_run, key and resize messages, the quit
 * command, and the view frame buffer. Single-threaded: callbacks run on the
 * thread that calls chakai_run.
 */
#ifndef CHAKAI_CHAKAI_H
#define CHAKAI_CHAKAI_H

#include <kuchi/kuchi.h>

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Keep in sync with project(Chakai VERSION ...) in CMakeLists.txt (checked at configure time). */
#define CHAKAI_VERSION_MAJOR 0
#define CHAKAI_VERSION_MINOR 1
#define CHAKAI_VERSION_PATCH 0

/* Largest frame (bytes) a view may produce; longer output fails with CHAKAI_ERR_TOO_LONG. */
#define CHAKAI_MAX_FRAME_LEN ((size_t)1048576)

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
    CHAKAI_ERR_TOO_LONG = -5  /* a frame exceeded CHAKAI_MAX_FRAME_LEN */
} ChakaiError;

/* Static description of a ChakaiError value (never NULL). */
const char *chakai_strerror(int code);

/* ------------------------------------------------------------------ */
/* Messages                                                            */
/* ------------------------------------------------------------------ */

typedef enum {
    CHAKAI_MSG_KEY = 1,    /* key, codepoint, mods */
    CHAKAI_MSG_RESIZE = 2  /* cols, rows (the new size) */
} ChakaiMsgType;

/*
 * A message handed to update(). Read-only for the app and valid only for the
 * duration of the update() call. Fields not listed for the type are zero.
 * KuchiKey and the KUCHI_MOD_* bits are reused as-is (no parallel enum).
 *   KEY:    key, mods; for KUCHI_KEY_CHAR also codepoint (Unicode scalar value).
 *           Ctrl+C arrives as KUCHI_KEY_CHAR 'c' + KUCHI_MOD_CTRL (raw mode).
 *   RESIZE: cols, rows.
 */
typedef struct ChakaiMsg {
    ChakaiMsgType type;
    KuchiKey      key;
    uint32_t      codepoint;
    unsigned      mods;
    int           cols;
    int           rows;
} ChakaiMsg;

/* ------------------------------------------------------------------ */
/* Commands (data returned by update)                                  */
/* ------------------------------------------------------------------ */

typedef enum {
    CHAKAI_CMD_NONE = 0,
    CHAKAI_CMD_QUIT = 1
} ChakaiCmdType;

/* A command is plain data; a zero-initialized ChakaiCmd is "none". */
typedef struct ChakaiCmd {
    ChakaiCmdType type;
} ChakaiCmd;

/* NULL is ignored. */
void chakai_cmd_none(ChakaiCmd *c);
void chakai_cmd_quit(ChakaiCmd *c); /* end the loop; the terminal is restored */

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

/* ------------------------------------------------------------------ */
/* Program and run                                                     */
/* ------------------------------------------------------------------ */

/*
 * The app owns the model; `update` is its only mutator. `update` and `view` are
 * required; `init` and `free_model` may be NULL, and `model` may be NULL for a
 * stateless program.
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
 * poll -> update -> view -> present. A poll timeout redraws nothing. After a
 * quit command no further frame is drawn.
 *
 * Once the terminal is ready, init (if any) runs and free_model (if any) is
 * called exactly once on every later path, after the terminal is restored.
 * On CHAKAI_ERR_ARG / CHAKAI_ERR_TERM neither runs and the app still owns the
 * model.
 *
 * Returns CHAKAI_OK after a quit command, otherwise a negative ChakaiError.
 */
int chakai_run(const ChakaiProgram *prog, KuchiTerm *term);

#ifdef __cplusplus
}
#endif

#endif /* CHAKAI_CHAKAI_H */
