/*
 * soak_app - a Chakai program built to be left running (test helper, not an example).
 *
 * It exercises every part of the runtime that has a lifetime: a repeating tick (the "frame
 * clock"), a second tick that arms and cancels others (tick table churn, batch), key and
 * resize messages, styled text through Irodori, and a "big frame" mode that grows the frame
 * buffer to about 150 KB and back. Its model is fixed-size, so any growth of the process
 * comes from the runtime or the libraries, which is what tests/soak_pty.c measures.
 *
 *   x   record a key press         b  toggle big-frame mode        q / Esc / Ctrl+C  quit
 *
 * usage: soak_app [tick_ms [leak_bytes]]
 *   tick_ms     frame tick interval, default 20 (the first tick comes from the init command)
 *   leak_bytes  test control for the soak harness only: leak this many bytes per frame tick on
 *               purpose, so the harness can be shown to notice a leak (default 0 = none)
 */
#include <chakai/chakai.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TICK_FRAME 1
#define TICK_CHURN 2
#define TICK_SHORT 3
#define TICK_NEVER 4

#define RING 12
#define BIG_LINES 150
#define BIG_LINE_LEN 1000

typedef struct {
    long    ticks, keys, resizes, churns, stray;
    int     cols, rows;
    int     big;
    int     tick_ms;
    int     leak_bytes;
    int64_t start_ms;
    int64_t last_ms;
    int64_t max_gap_ms;
    char    ring[RING][64];
    int     ring_next;
} Soak;

/* called through a volatile pointer so that an optimizing build cannot drop the allocation */
static void *(*volatile g_malloc)(size_t) = malloc;
static volatile char *g_leak_sink;

static void leak_on_purpose(int bytes)
{
    char *p = (char *)g_malloc((size_t)bytes);

    if (p != NULL) {
        memset(p, 1, (size_t)bytes); /* touch it so it counts toward RSS */
        g_leak_sink = p;
    }
}

static void soak_init_cmd(void *model, ChakaiCmd *out)
{
    Soak *s = (Soak *)model;
    ChakaiCmd both[2];

    s->start_ms = chakai_now_ms();
    s->last_ms = s->start_ms;
    chakai_cmd_tick(&both[0], TICK_FRAME, s->tick_ms);
    chakai_cmd_tick(&both[1], TICK_CHURN, 500);
    chakai_cmd_batch(out, both, 2);
}

static void soak_update(void *model, const ChakaiMsg *msg, ChakaiCmd *out)
{
    Soak *s = (Soak *)model;

    switch (msg->type) {
    case CHAKAI_MSG_TICK:
        if (msg->id == TICK_FRAME) {
            int64_t gap = msg->time_ms - s->last_ms;

            s->ticks++;
            if (s->leak_bytes > 0) {
                leak_on_purpose(s->leak_bytes);
            }
            s->last_ms = msg->time_ms;
            if (gap > s->max_gap_ms) {
                s->max_gap_ms = gap;
            }
            chakai_cmd_tick(out, TICK_FRAME, s->tick_ms); /* repeat: ticks are one-shot */
        } else if (msg->id == TICK_CHURN) {
            ChakaiCmd c[3];

            s->churns++;
            chakai_cmd_tick(&c[0], TICK_SHORT, 100);
            chakai_cmd_tick(&c[1], TICK_NEVER, 100000); /* cancelled by TICK_SHORT before it fires */
            chakai_cmd_tick(&c[2], TICK_CHURN, 500);
            chakai_cmd_batch(out, c, 3);
        } else if (msg->id == TICK_SHORT) {
            chakai_cmd_tick_cancel(out, TICK_NEVER);
        } else {
            s->stray++;
        }
        break;
    case CHAKAI_MSG_RESIZE:
        s->resizes++;
        s->cols = msg->cols;
        s->rows = msg->rows;
        break;
    case CHAKAI_MSG_KEY:
        if (msg->key == KUCHI_KEY_ESC ||
            (msg->key == KUCHI_KEY_CHAR && msg->mods == 0 && msg->codepoint == 'q') ||
            (msg->key == KUCHI_KEY_CHAR && (msg->mods & KUCHI_MOD_CTRL) && msg->codepoint == 'c')) {
            chakai_cmd_quit(out);
        } else if (msg->key == KUCHI_KEY_CHAR && msg->codepoint == 'b') {
            s->big = !s->big;
        } else {
            s->keys++;
            snprintf(s->ring[s->ring_next], sizeof s->ring[0], "key %ld at %lld ms", s->keys,
                     (long long)(msg->time_ms - s->start_ms));
            s->ring_next = (s->ring_next + 1) % RING;
        }
        break;
    default:
        break;
    }
}

static void soak_view(const void *model, ChakaiView *out)
{
    const Soak *s = (const Soak *)model;
    IrodoriStyle bold = irodori_style_with_attrs(irodori_style_plain(), IRODORI_ATTR_BOLD);
    IrodoriStyle dim = irodori_style_with_attrs(irodori_style_plain(), IRODORI_ATTR_DIM);
    char line[BIG_LINE_LEN + 8];
    int cols = 0;
    int rows = 0;
    int i;

    chakai_view_size(out, &cols, &rows);
    /* the first text of every frame is the status line the harness parses ("ticks=N") */
    snprintf(line, sizeof line, "ticks=%ld keys=%ld resizes=%ld churns=%ld stray=%ld size=%dx%d",
             s->ticks, s->keys, s->resizes, s->churns, s->stray, cols, rows);
    chakai_view_append_styled(out, line, bold);
    chakai_view_puts(out, "\x1b[K\r\n");
    for (i = 0; i < RING; i++) {
        const char *text = s->ring[(s->ring_next + i) % RING];

        chakai_view_append_styled(out, text[0] != '\0' ? text : "-", dim);
        chakai_view_puts(out, "\x1b[K\r\n");
    }
    if (s->big) {
        for (i = 0; i < BIG_LINES; i++) {
            int n;

            for (n = 0; n < BIG_LINE_LEN; n++) {
                line[n] = (char)('a' + (n + i) % 26);
            }
            line[BIG_LINE_LEN] = '\0';
            chakai_view_puts(out, line);
            chakai_view_puts(out, "\x1b[K\r\n");
        }
    }
    chakai_view_puts(out, "\x1b[K\x1b[J");
}

int main(int argc, char **argv)
{
    static Soak soak;
    ChakaiProgram prog = {&soak, NULL, soak_update, soak_view, NULL};
    int rc;

    soak.tick_ms = argc > 1 ? atoi(argv[1]) : 20;
    if (soak.tick_ms < 1) {
        soak.tick_ms = 20;
    }
    soak.leak_bytes = argc > 2 ? atoi(argv[2]) : 0;
    rc = chakai_run_with_init_cmd(&prog, soak_init_cmd, NULL);
    if (rc != CHAKAI_OK) {
        fprintf(stderr, "soak_app: %s\n", chakai_strerror(rc));
        return 1;
    }
    printf("soak_app: ticks=%ld keys=%ld resizes=%ld churns=%ld stray=%ld max_tick_gap_ms=%lld\n",
           soak.ticks, soak.keys, soak.resizes, soak.churns, soak.stray, (long long)soak.max_gap_ms);
    return 0;
}
