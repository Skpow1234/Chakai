/*
 * counter - the Chakai M0 demo.
 *
 *   + / =  or Up    increment
 *   - / _  or Down  decrement
 *   q, Esc or Ctrl+C quit (the terminal is restored)
 *
 * The model is a plain struct; update is its only mutator and view only reads it.
 * The frame is an ANSI string: every line ends with ESC[K (clear to end of line)
 * and the frame ends with ESC[J (clear below), because Kuchi writes it verbatim.
 * The title and the footer are styled with Irodori (chakai_view_append_styled, M1).
 */
#include <chakai/chakai.h>

#include <stdio.h>

typedef struct {
    int count;
} Counter;

static int is_char(const ChakaiMsg *msg, uint32_t cp)
{
    return msg->key == KUCHI_KEY_CHAR && msg->mods == 0 && msg->codepoint == cp;
}

static void counter_update(void *model, const ChakaiMsg *msg, ChakaiCmd *out_cmd)
{
    Counter *c = (Counter *)model;

    if (msg->type != CHAKAI_MSG_KEY) {
        return; /* a resize only needs a redraw, which the runtime does */
    }
    if (msg->key == KUCHI_KEY_ESC || is_char(msg, 'q') ||
        (msg->key == KUCHI_KEY_CHAR && (msg->mods & KUCHI_MOD_CTRL) && msg->codepoint == 'c')) {
        chakai_cmd_quit(out_cmd);
    } else if (msg->key == KUCHI_KEY_UP || is_char(msg, '+') || is_char(msg, '=')) {
        c->count++;
    } else if (msg->key == KUCHI_KEY_DOWN || is_char(msg, '-') || is_char(msg, '_')) {
        c->count--;
    }
}

static void counter_view(const void *model, ChakaiView *out)
{
    const Counter *c = (const Counter *)model;
    char line[96];
    int cols = 0;
    int rows = 0;

    chakai_view_size(out, &cols, &rows);
    snprintf(line, sizeof line, "Chakai %d.%d.%d - counter",
             CHAKAI_VERSION_MAJOR, CHAKAI_VERSION_MINOR, CHAKAI_VERSION_PATCH);
    chakai_view_append_styled(out, line, irodori_style_with_attrs(irodori_style_plain(), IRODORI_ATTR_BOLD));
    chakai_view_puts(out, "\x1b[K\r\n\x1b[K\r\n");
    snprintf(line, sizeof line, "Count: %d\x1b[K\r\n", c->count);
    chakai_view_puts(out, line);
    snprintf(line, sizeof line, "Size: %dx%d\x1b[K\r\n\x1b[K\r\n", cols, rows);
    chakai_view_puts(out, line);
    chakai_view_append_styled(out, "+/- change the count, q / Esc / Ctrl+C quit",
                              irodori_style_with_attrs(irodori_style_plain(), IRODORI_ATTR_DIM));
    chakai_view_puts(out, "\x1b[K\x1b[J");
}

int main(void)
{
    Counter counter = {0};
    ChakaiProgram prog = {&counter, NULL, counter_update, counter_view, NULL};
    int rc = chakai_run(&prog, NULL);

    if (rc != CHAKAI_OK) {
        fprintf(stderr, "counter: %s (is this an interactive terminal?)\n", chakai_strerror(rc));
        return 1;
    }
    printf("counter: final count %d\n", counter.count);
    return 0;
}
