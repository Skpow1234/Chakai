/* kuchi_fake: see kuchi_fake.h. Test code only; never linked into the real library. */
#include "kuchi_fake.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FAKE_MAX_SCRIPT 512
#define FAKE_MAX_FRAMES 512
#define FAKE_LOG_CAP    32768
#define FAKE_MAX_TIMEOUTS 4096
#define FAKE_START_MS   1000     /* the virtual clock does not start at 0 */
#define FAKE_MAX_EMPTY_POLLS 2000 /* finite-timeout polls allowed after the script is exhausted */

typedef enum { STEP_EVENT, STEP_TIMEOUT, STEP_EARLY, STEP_ERROR } StepKind;

typedef struct {
    StepKind   kind;
    KuchiEvent ev;
    int        code;
    int64_t    due; /* virtual time (ms) at which an event step becomes available */
} Step;

struct KuchiTerm {
    int unused; /* the fake terminal handle is a single static object */
};

static struct KuchiTerm g_term;

static Step   g_script[FAKE_MAX_SCRIPT];
static size_t g_script_len;
static size_t g_script_pos;

static char  *g_frames[FAKE_MAX_FRAMES];
static size_t g_frame_lens[FAKE_MAX_FRAMES];
static size_t g_frame_count;

static char   g_log[FAKE_LOG_CAP];
static size_t g_log_len;

static int g_cols, g_rows;
static KuchiColorLevel g_color;
static int g_open_rc, g_open_ex_rc, g_enter_alt_rc;
static int g_stdio_tty, g_open_exs, g_last_open_flags;
static int g_present_fail_nth, g_present_fail_code;
static int g_opens, g_closes, g_enters, g_leaves, g_polls, g_presents;
static int g_last_timeout;
static int g_timeouts[FAKE_MAX_TIMEOUTS];
static int64_t g_now;          /* virtual clock, ms */
static int64_t g_script_clock; /* arrival time given to the next pushed event */
static int g_empty_polls;
static int g_is_open, g_in_alt;

static void fatal(const char *msg)
{
    fprintf(stderr, "kuchi_fake: %s\n", msg);
    abort();
}

void kuchi_fake_note(const char *tag)
{
    size_t n = strlen(tag);

    if (g_log_len + n + 2 > FAKE_LOG_CAP) {
        fatal("call log full");
    }
    if (g_log_len != 0) {
        g_log[g_log_len++] = ' ';
    }
    memcpy(g_log + g_log_len, tag, n);
    g_log_len += n;
    g_log[g_log_len] = '\0';
}

void kuchi_fake_reset(void)
{
    size_t i;

    for (i = 0; i < g_frame_count; i++) {
        free(g_frames[i]);
        g_frames[i] = NULL;
    }
    g_frame_count = 0;
    g_script_len = 0;
    g_script_pos = 0;
    g_log_len = 0;
    g_log[0] = '\0';
    g_cols = 80;
    g_rows = 24;
    g_color = KUCHI_COLOR_TRUE;
    g_open_rc = KUCHI_OK;
    g_open_ex_rc = KUCHI_OK;
    g_stdio_tty = 1;
    g_open_exs = 0;
    g_last_open_flags = -1;
    g_enter_alt_rc = KUCHI_OK;
    g_present_fail_nth = 0;
    g_present_fail_code = 0;
    g_opens = g_closes = g_enters = g_leaves = g_polls = g_presents = 0;
    g_last_timeout = 0;
    g_now = FAKE_START_MS;
    g_script_clock = FAKE_START_MS;
    g_empty_polls = 0;
    g_is_open = 0;
    g_in_alt = 0;
}

static Step *push_step(StepKind kind)
{
    Step *s;

    if (g_script_len >= FAKE_MAX_SCRIPT) {
        fatal("script queue full");
    }
    s = &g_script[g_script_len++];
    memset(s, 0, sizeof *s);
    s->kind = kind;
    s->due = g_script_clock;
    return s;
}

void kuchi_fake_push_key(KuchiKey key, uint32_t codepoint, unsigned mods)
{
    Step *s = push_step(STEP_EVENT);

    s->ev.type = KUCHI_EVENT_KEY;
    s->ev.key = key;
    s->ev.codepoint = codepoint;
    s->ev.mods = mods;
}

void kuchi_fake_push_char(uint32_t codepoint)
{
    kuchi_fake_push_key(KUCHI_KEY_CHAR, codepoint, 0);
}

void kuchi_fake_push_resize(int cols, int rows)
{
    Step *s = push_step(STEP_EVENT);

    s->ev.type = KUCHI_EVENT_RESIZE;
    s->ev.cols = cols;
    s->ev.rows = rows;
}

void kuchi_fake_push_event(const KuchiEvent *ev)
{
    Step *s = push_step(STEP_EVENT);

    s->ev = *ev;
}

void kuchi_fake_push_timeout(void)
{
    (void)push_step(STEP_TIMEOUT);
}

void kuchi_fake_push_early_wake(void)
{
    (void)push_step(STEP_EARLY);
}

void kuchi_fake_push_poll_error(int code)
{
    Step *s = push_step(STEP_ERROR);

    s->code = code;
}

void kuchi_fake_at(int ms)
{
    g_script_clock = FAKE_START_MS + ms;
}

void kuchi_fake_advance(int ms)
{
    g_now += ms;
}

int64_t kuchi_fake_now(void)
{
    return g_now - FAKE_START_MS;
}

int kuchi_fake_poll_timeout_at(size_t i)
{
    return i < (size_t)g_polls && i < FAKE_MAX_TIMEOUTS ? g_timeouts[i] : -2;
}

size_t kuchi_fake_pending(void)
{
    return g_script_len - g_script_pos;
}

void kuchi_fake_set_size(int cols, int rows)
{
    g_cols = cols;
    g_rows = rows;
}

void kuchi_fake_set_color_level(KuchiColorLevel lvl)
{
    g_color = lvl;
}

void kuchi_fake_fail_open(int code)
{
    g_open_rc = code;
}

void kuchi_fake_fail_open_ex(int code)
{
    g_open_ex_rc = code;
}

void kuchi_fake_set_stdio_is_tty(int is_tty)
{
    g_stdio_tty = is_tty;
}

void kuchi_fake_fail_enter_alt(int code)
{
    g_enter_alt_rc = code;
}

void kuchi_fake_fail_present(int nth, int code)
{
    g_present_fail_nth = nth;
    g_present_fail_code = code;
}

int kuchi_fake_open_count(void)       { return g_opens; }
int kuchi_fake_close_count(void)      { return g_closes; }
int kuchi_fake_open_ex_count(void)    { return g_open_exs; }
int kuchi_fake_last_open_flags(void)  { return g_last_open_flags; }
int kuchi_fake_enter_alt_count(void)  { return g_enters; }
int kuchi_fake_leave_alt_count(void)  { return g_leaves; }
int kuchi_fake_poll_count(void)       { return g_polls; }
int kuchi_fake_last_poll_timeout(void){ return g_last_timeout; }
int kuchi_fake_is_open(void)          { return g_is_open; }
int kuchi_fake_in_alt(void)           { return g_in_alt; }
size_t kuchi_fake_frame_count(void)   { return g_frame_count; }
const char *kuchi_fake_log(void)      { return g_log; }

const char *kuchi_fake_frame(size_t i)
{
    return i < g_frame_count ? g_frames[i] : NULL;
}

size_t kuchi_fake_frame_len(size_t i)
{
    return i < g_frame_count ? g_frame_lens[i] : 0;
}

/* ------------------------------------------------------------------------------------ */
/* The Kuchi functions Chakai calls (real signatures from <kuchi/kuchi.h>).              */
/* ------------------------------------------------------------------------------------ */

/* The state checks shared by kuchi_open and kuchi_open_ex; c is the injected failure. */
static int open_common(KuchiTerm **out, int rc, int needs_stdio_tty)
{
    if (out == NULL) {
        return KUCHI_ERR_ARG;
    }
    if (rc != KUCHI_OK) {
        return rc;
    }
    if (needs_stdio_tty && !g_stdio_tty) {
        return KUCHI_ERR_NOT_TTY; /* like the real one when stdin / stdout is a pipe */
    }
    if (g_is_open) {
        return KUCHI_ERR_STATE; /* one terminal per process, like the real one */
    }
    g_is_open = 1;
    *out = &g_term;
    return KUCHI_OK;
}

int kuchi_open(KuchiTerm **out)
{
    kuchi_fake_note("open");
    g_opens++;
    return open_common(out, g_open_rc, 1);
}

/* flags 0 (or opts == NULL) behaves like kuchi_open; KUCHI_OPEN_CONTROLLING_TTY ignores the
   stdin / stdout state (g_stdio_tty); KUCHI_OPEN_FDS is not used by Chakai and is refused. */
int kuchi_open_ex(KuchiTerm **out, const KuchiOpenOptions *opts)
{
    const unsigned flags = opts != NULL ? opts->flags : 0u;

    kuchi_fake_note("open_ex");
    g_open_exs++;
    g_last_open_flags = (int)flags;
    if (flags == 0u) {
        return open_common(out, g_open_rc, 1);
    }
    if (flags != KUCHI_OPEN_CONTROLLING_TTY) {
        return KUCHI_ERR_ARG;
    }
    return open_common(out, g_open_ex_rc, 0);
}

void kuchi_close(KuchiTerm *t)
{
    if (t == NULL) {
        return;
    }
    kuchi_fake_note("close");
    g_closes++;
    g_is_open = 0;
    g_in_alt = 0; /* the real kuchi_close leaves the alt screen if active */
}

int kuchi_enter_alt(KuchiTerm *t)
{
    kuchi_fake_note("alt");
    g_enters++;
    if (t == NULL) {
        return KUCHI_ERR_ARG;
    }
    if (g_enter_alt_rc != KUCHI_OK) {
        return g_enter_alt_rc;
    }
    g_in_alt = 1;
    return KUCHI_OK;
}

int kuchi_leave_alt(KuchiTerm *t)
{
    kuchi_fake_note("unalt");
    g_leaves++;
    if (t == NULL) {
        return KUCHI_ERR_ARG;
    }
    g_in_alt = 0;
    return KUCHI_OK;
}

KuchiColorLevel kuchi_color_level(const KuchiTerm *t)
{
    (void)t;
    return g_color;
}

void kuchi_size(const KuchiTerm *t, int *cols, int *rows)
{
    (void)t;
    if (cols != NULL) {
        *cols = g_cols;
    }
    if (rows != NULL) {
        *rows = g_rows;
    }
}

int kuchi_poll(KuchiTerm *t, KuchiEvent *ev, int timeout_ms)
{
    Step *s;

    kuchi_fake_note("poll");
    if ((size_t)g_polls < FAKE_MAX_TIMEOUTS) {
        g_timeouts[g_polls] = timeout_ms;
    }
    g_polls++;
    g_last_timeout = timeout_ms;
    if (t == NULL || ev == NULL) {
        return KUCHI_ERR_ARG;
    }
    if (g_script_pos >= g_script_len) {
        /* Script exhausted. Blocking forever = closed input. A finite wait just
           lets virtual time pass (a program waiting for a tick keeps working), but
           only for a while, so a program that never quits cannot loop forever. */
        if (timeout_ms < 0 || ++g_empty_polls > FAKE_MAX_EMPTY_POLLS) {
            return KUCHI_ERR_IO;
        }
        g_now += timeout_ms;
        return 0;
    }
    s = &g_script[g_script_pos];
    if (s->kind == STEP_TIMEOUT) {
        g_script_pos++;
        if (timeout_ms > 0) {
            g_now += timeout_ms;
        }
        return 0;
    }
    if (s->kind == STEP_EARLY) {
        g_script_pos++;
        return 0; /* woke up early: nothing arrived and no time passed */
    }
    if (s->kind == STEP_ERROR) {
        g_script_pos++;
        return s->code;
    }
    /* An event that arrives at virtual time s->due. */
    if (s->due > g_now) {
        if (timeout_ms >= 0 && g_now + timeout_ms < s->due) {
            g_now += timeout_ms; /* waited the whole timeout, the event is not here yet */
            return 0;
        }
        g_now = s->due;
    }
    g_script_pos++;
    *ev = s->ev;
    if (ev->type == KUCHI_EVENT_RESIZE) {
        g_cols = ev->cols;
        g_rows = ev->rows;
    }
    return 1;
}

int64_t chakai_clock_ms(void)
{
    return g_now;
}

int kuchi_present(KuchiTerm *t, const char *frame, size_t len)
{
    char *copy;

    kuchi_fake_note("present");
    g_presents++;
    if (t == NULL || frame == NULL) {
        return KUCHI_ERR_ARG;
    }
    if (g_present_fail_nth != 0 && g_presents == g_present_fail_nth) {
        return g_present_fail_code;
    }
    if (g_frame_count >= FAKE_MAX_FRAMES) {
        fatal("frame capture full");
    }
    copy = (char *)malloc(len + 1);
    if (copy == NULL) {
        fatal("out of memory");
    }
    memcpy(copy, frame, len);
    copy[len] = '\0';
    g_frames[g_frame_count] = copy;
    g_frame_lens[g_frame_count] = len;
    g_frame_count++;
    return KUCHI_OK;
}
