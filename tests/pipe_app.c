/*
 * pipe_app: a tiny pager-like Chakai program for the controlling-terminal integration test
 * (tests/test_pipe_pty.c). It reads all of stdin first (as `cmd | app` would), then shows the
 * number of bytes it got, the keys it saw and the ticks of its start-up command on the
 * terminal, and prints a one-line result on stdout when it ends.
 *
 * usage: pipe_app [default|tty]   (tty = CHAKAI_TERM_CONTROLLING_TTY, the default argument)
 *
 * Nothing about the UI goes to stdout or stderr except the final result line (stdout) and a
 * failure message (stderr), so a test can check that the UI used the terminal only.
 */
#include <chakai/chakai.h>

#include <stdio.h>
#include <string.h>

typedef struct {
    long bytes; /* read from stdin before the UI starts */
    int  keys;
    int  ticks;
} Pipe;

static void pipe_init_cmd(void *model, ChakaiCmd *out_cmd)
{
    (void)model;
    chakai_cmd_tick(out_cmd, 1, 30); /* one tick, no key needed */
}

static void pipe_update(void *model, const ChakaiMsg *msg, ChakaiCmd *out_cmd)
{
    Pipe *p = (Pipe *)model;

    if (msg->type == CHAKAI_MSG_TICK) {
        p->ticks++;
        return;
    }
    if (msg->type != CHAKAI_MSG_KEY) {
        return;
    }
    if (msg->key == KUCHI_KEY_CHAR && msg->mods == 0 && msg->codepoint == 'q') {
        chakai_cmd_quit(out_cmd);
    } else {
        p->keys++;
    }
}

static void pipe_view(const void *model, ChakaiView *out)
{
    const Pipe *p = (const Pipe *)model;
    char line[96];

    snprintf(line, sizeof line, "Piped bytes: %ld\x1b[K\r\n", p->bytes);
    chakai_view_puts(out, line);
    snprintf(line, sizeof line, "Keys: %d\x1b[K\r\n", p->keys);
    chakai_view_puts(out, line);
    snprintf(line, sizeof line, "Ticks: %d\x1b[K\x1b[J", p->ticks);
    chakai_view_puts(out, line);
}

int main(int argc, char **argv)
{
    Pipe model = {0, 0, 0};
    ChakaiProgram prog = {&model, NULL, pipe_update, pipe_view, NULL};
    ChakaiOptions opts = {CHAKAI_TERM_CONTROLLING_TTY, pipe_init_cmd};
    char buf[512];
    size_t n;
    int rc;

    if (argc > 1 && strcmp(argv[1], "default") == 0) {
        opts.term_mode = CHAKAI_TERM_DEFAULT;
    }
    while ((n = fread(buf, 1, sizeof buf, stdin)) > 0) {
        model.bytes += (long)n;
    }
    rc = chakai_run_ex(&prog, &opts);
    if (rc != CHAKAI_OK) {
        fprintf(stderr, "pipe_app: %s\n", chakai_strerror(rc));
        return 1;
    }
    printf("pipe_app: bytes=%ld keys=%d ticks=%d\n", model.bytes, model.keys, model.ticks);
    return 0;
}
