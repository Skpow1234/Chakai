/*
 * static_menu - the Chakai M1 demo (a second program on the same chakai_run loop).
 *
 *   Up / Down (or k / j)  move the selection
 *   Enter                 select the item; the status line shows it for 1.5 s
 *                         (a tick command clears it again); "Quit" ends the program
 *   q, Esc or Ctrl+C      quit (the terminal is restored)
 *
 * Shows the M1 pieces: a tick command (the status line timeout), a batch command
 * (cancel the pending tick and quit), and Irodori styling through the view
 * (chakai_view_append_styled). The selected row is also marked with "> ", so the
 * menu stays usable on a terminal without color (NO_COLOR).
 *
 * The model is a plain struct; update is its only mutator and view only reads it.
 * Every line ends with ESC[K and the frame with ESC[J, because Kuchi writes the
 * frame verbatim.
 */
#include <chakai/chakai.h>

#include <stdio.h>

#define STATUS_TICK_ID 1
#define STATUS_MS      1500

static const char *const ITEMS[] = {"Start", "Options", "About", "Quit"};
#define N_ITEMS ((int)(sizeof ITEMS / sizeof ITEMS[0]))
#define QUIT_ITEM (N_ITEMS - 1)

typedef struct {
    int         selected;      /* highlighted row */
    int         chosen;        /* last item picked with Enter, -1 if none */
    int         status_shown;  /* the "Selected: ..." line is visible */
} Menu;

static int is_char(const ChakaiMsg *msg, uint32_t cp)
{
    return msg->key == KUCHI_KEY_CHAR && msg->mods == 0 && msg->codepoint == cp;
}

static void menu_update(void *model, const ChakaiMsg *msg, ChakaiCmd *out_cmd)
{
    Menu *m = (Menu *)model;

    if (msg->type == CHAKAI_MSG_TICK) {
        if (msg->id == STATUS_TICK_ID) {
            m->status_shown = 0;
        }
        return;
    }
    if (msg->type != CHAKAI_MSG_KEY) {
        return; /* a resize only needs a redraw, which the runtime does */
    }
    if (msg->key == KUCHI_KEY_ESC || is_char(msg, 'q') ||
        (msg->key == KUCHI_KEY_CHAR && (msg->mods & KUCHI_MOD_CTRL) && msg->codepoint == 'c')) {
        chakai_cmd_quit(out_cmd);
    } else if (msg->key == KUCHI_KEY_UP || is_char(msg, 'k')) {
        m->selected = (m->selected + N_ITEMS - 1) % N_ITEMS;
    } else if (msg->key == KUCHI_KEY_DOWN || is_char(msg, 'j')) {
        m->selected = (m->selected + 1) % N_ITEMS;
    } else if (msg->key == KUCHI_KEY_ENTER) {
        m->chosen = m->selected;
        if (m->selected == QUIT_ITEM) {
            ChakaiCmd both[2];

            /* no status timer is needed once we leave: cancel it, then quit */
            chakai_cmd_tick_cancel(&both[0], STATUS_TICK_ID);
            chakai_cmd_quit(&both[1]);
            chakai_cmd_batch(out_cmd, both, 2);
        } else {
            m->status_shown = 1;
            chakai_cmd_tick(out_cmd, STATUS_TICK_ID, STATUS_MS); /* re-arming replaces the old one */
        }
    }
}

static void put_styled(ChakaiView *out, const char *text, IrodoriStyle style)
{
    chakai_view_append_styled(out, text, style);
    chakai_view_puts(out, "\x1b[K\r\n");
}

static void menu_view(const void *model, ChakaiView *out)
{
    const Menu *m = (const Menu *)model;
    const IrodoriStyle plain = irodori_style_plain();
    IrodoriStyle title = irodori_style_with_attrs(
        irodori_style_with_fg(plain, irodori_color_indexed(6)), IRODORI_ATTR_BOLD);
    IrodoriStyle selected = irodori_style_with_attrs(plain, IRODORI_ATTR_REVERSE);
    IrodoriStyle ok = irodori_style_with_fg(plain, irodori_color_indexed(2));
    IrodoriStyle dim = irodori_style_with_attrs(plain, IRODORI_ATTR_DIM);
    char line[96];
    int i;

    snprintf(line, sizeof line, "Chakai %d.%d.%d - static menu", CHAKAI_VERSION_MAJOR,
             CHAKAI_VERSION_MINOR, CHAKAI_VERSION_PATCH);
    put_styled(out, line, title);
    put_styled(out, "", plain);
    for (i = 0; i < N_ITEMS; i++) {
        snprintf(line, sizeof line, "%s%s", i == m->selected ? "> " : "  ", ITEMS[i]);
        put_styled(out, line, i == m->selected ? selected : plain);
    }
    put_styled(out, "", plain);
    if (m->status_shown) {
        snprintf(line, sizeof line, "Selected: %s", ITEMS[m->chosen]);
        put_styled(out, line, ok);
    } else {
        put_styled(out, "Pick an item", dim);
    }
    put_styled(out, "", plain);
    chakai_view_append_styled(out, "Up/Down move, Enter select, q / Esc / Ctrl+C quit", dim);
    chakai_view_puts(out, "\x1b[K\x1b[J");
}

int main(void)
{
    Menu menu = {0, -1, 0};
    ChakaiProgram prog = {&menu, NULL, menu_update, menu_view, NULL};
    int rc = chakai_run(&prog, NULL);

    if (rc != CHAKAI_OK) {
        fprintf(stderr, "static_menu: %s (is this an interactive terminal?)\n", chakai_strerror(rc));
        return 1;
    }
    if (menu.chosen >= 0) {
        printf("static_menu: selected %s\n", ITEMS[menu.chosen]);
    } else {
        printf("static_menu: nothing selected\n");
    }
    return 0;
}
