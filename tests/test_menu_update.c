/*
 * Feature (M2): the pure update path of the static_menu demo (compiled into this test with its
 * main() renamed, so update() is called directly on a plain struct, no runtime, no terminal).
 * Covers the selection arithmetic, the commands it returns (tick, batch of cancel + quit) and
 * the messages it ignores.
 */
#include "chakai_test.h"

#define main static_menu_demo_main
#include "../examples/static_menu.c"
#undef main

static ChakaiMsg key_msg(KuchiKey key, uint32_t cp, unsigned mods)
{
    ChakaiMsg m;

    memset(&m, 0, sizeof m);
    m.type = CHAKAI_MSG_KEY;
    m.key = key;
    m.codepoint = cp;
    m.mods = mods;
    return m;
}

static ChakaiMsg tick_msg(int id)
{
    ChakaiMsg m;

    memset(&m, 0, sizeof m);
    m.type = CHAKAI_MSG_TICK;
    m.id = id;
    return m;
}

static ChakaiCmd fresh_cmd(void)
{
    ChakaiCmd c;

    chakai_cmd_none(&c);
    return c;
}

TEST(down_and_j_move_the_selection_and_wrap_around_at_the_end)
{
    Menu m = {0, -1, 0};
    ChakaiCmd cmd = fresh_cmd();
    ChakaiMsg down = key_msg(KUCHI_KEY_DOWN, 0, 0);
    ChakaiMsg j = key_msg(KUCHI_KEY_CHAR, 'j', 0);
    int i;

    for (i = 0; i < 3; i++) {
        menu_update(&m, &down, &cmd);
    }
    CT_CHECK_EQ(m.selected, 3); /* "Quit", the last row */
    menu_update(&m, &j, &cmd);
    CT_CHECK_EQ(m.selected, 0); /* wrapped to the top */
    CT_CHECK_EQ(cmd.type, CHAKAI_CMD_NONE);
}

TEST(up_and_k_move_the_selection_and_wrap_around_at_the_start)
{
    Menu m = {0, -1, 0};
    ChakaiCmd cmd = fresh_cmd();
    ChakaiMsg up = key_msg(KUCHI_KEY_UP, 0, 0);
    ChakaiMsg k = key_msg(KUCHI_KEY_CHAR, 'k', 0);

    menu_update(&m, &up, &cmd);
    CT_CHECK_EQ(m.selected, N_ITEMS - 1); /* wrapped to the bottom */
    menu_update(&m, &k, &cmd);
    CT_CHECK_EQ(m.selected, N_ITEMS - 2);
    CT_CHECK_EQ(cmd.type, CHAKAI_CMD_NONE);
}

TEST(enter_on_an_item_records_it_and_returns_the_status_timer_tick)
{
    Menu m = {1, -1, 0};
    ChakaiCmd cmd = fresh_cmd();
    ChakaiMsg enter = key_msg(KUCHI_KEY_ENTER, 0, 0);

    menu_update(&m, &enter, &cmd);
    CT_CHECK_EQ(m.chosen, 1);
    CT_CHECK_EQ(m.status_shown, 1);
    CT_CHECK_EQ(cmd.type, CHAKAI_CMD_TICK);
    CT_CHECK_EQ(cmd.tick.id, STATUS_TICK_ID);
    CT_CHECK_EQ(cmd.tick.after_ms, STATUS_MS);
}

TEST(enter_on_quit_returns_a_batch_of_cancel_then_quit)
{
    Menu m = {QUIT_ITEM, -1, 1};
    ChakaiCmd cmd = fresh_cmd();
    ChakaiMsg enter = key_msg(KUCHI_KEY_ENTER, 0, 0);

    menu_update(&m, &enter, &cmd);
    CT_CHECK_EQ(m.chosen, QUIT_ITEM);
    CT_CHECK_EQ(cmd.type, CHAKAI_CMD_BATCH);
    CT_CHECK_EQ(cmd.batch.count, 2);
    CT_CHECK_EQ(cmd.batch.items[0].type, CHAKAI_CMD_TICK_CANCEL);
    CT_CHECK_EQ(cmd.batch.items[0].id, STATUS_TICK_ID);
    CT_CHECK_EQ(cmd.batch.items[1].type, CHAKAI_CMD_QUIT);
}

TEST(the_status_tick_clears_the_status_and_other_ticks_do_not)
{
    Menu m = {0, 0, 1};
    ChakaiCmd cmd = fresh_cmd();
    ChakaiMsg other = tick_msg(STATUS_TICK_ID + 1);
    ChakaiMsg ours = tick_msg(STATUS_TICK_ID);

    menu_update(&m, &other, &cmd);
    CT_CHECK_EQ(m.status_shown, 1);
    menu_update(&m, &ours, &cmd);
    CT_CHECK_EQ(m.status_shown, 0);
    CT_CHECK_EQ(m.chosen, 0); /* the choice itself is kept */
    CT_CHECK_EQ(cmd.type, CHAKAI_CMD_NONE);
}

TEST(q_escape_and_ctrl_c_quit_without_changing_the_selection)
{
    ChakaiMsg q = key_msg(KUCHI_KEY_CHAR, 'q', 0);
    ChakaiMsg esc = key_msg(KUCHI_KEY_ESC, 0, 0);
    ChakaiMsg ctrl_c = key_msg(KUCHI_KEY_CHAR, 'c', KUCHI_MOD_CTRL);
    const ChakaiMsg *msgs[3];
    int i;

    msgs[0] = &q;
    msgs[1] = &esc;
    msgs[2] = &ctrl_c;
    for (i = 0; i < 3; i++) {
        Menu m = {2, -1, 0};
        ChakaiCmd cmd = fresh_cmd();

        menu_update(&m, msgs[i], &cmd);
        CT_CHECK_EQ(cmd.type, CHAKAI_CMD_QUIT);
        CT_CHECK_EQ(m.selected, 2);
        CT_CHECK_EQ(m.chosen, -1);
    }
}

TEST(resize_and_unknown_keys_change_nothing)
{
    Menu m = {2, 1, 1};
    ChakaiCmd cmd = fresh_cmd();
    ChakaiMsg resize;
    ChakaiMsg x = key_msg(KUCHI_KEY_CHAR, 'x', 0);
    ChakaiMsg alt_j = key_msg(KUCHI_KEY_CHAR, 'j', KUCHI_MOD_ALT);

    memset(&resize, 0, sizeof resize);
    resize.type = CHAKAI_MSG_RESIZE;
    resize.cols = 60;
    resize.rows = 20;
    menu_update(&m, &resize, &cmd);
    menu_update(&m, &x, &cmd);
    menu_update(&m, &alt_j, &cmd);
    CT_CHECK_EQ(m.selected, 2);
    CT_CHECK_EQ(m.chosen, 1);
    CT_CHECK_EQ(m.status_shown, 1);
    CT_CHECK_EQ(cmd.type, CHAKAI_CMD_NONE);
}

int main(int argc, char **argv)
{
    static const ct_case cases[] = {
        CT_CASE(down_and_j_move_the_selection_and_wrap_around_at_the_end),
        CT_CASE(up_and_k_move_the_selection_and_wrap_around_at_the_start),
        CT_CASE(enter_on_an_item_records_it_and_returns_the_status_timer_tick),
        CT_CASE(enter_on_quit_returns_a_batch_of_cancel_then_quit),
        CT_CASE(the_status_tick_clears_the_status_and_other_ticks_do_not),
        CT_CASE(q_escape_and_ctrl_c_quit_without_changing_the_selection),
        CT_CASE(resize_and_unknown_keys_change_nothing),
    };
    return ct_main("test_menu_update", cases, sizeof cases / sizeof cases[0], argc, argv);
}
