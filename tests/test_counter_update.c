/*
 * Feature (M2): the pure update path of the counter demo. The demo source is compiled into this
 * test (its main() renamed), so update() is called directly on a plain struct with hand-built
 * messages: no runtime, no terminal. This is the pattern the review checklist recommends for app
 * code (docs/review-checklist.md): update is a function of (model, message) -> (model, command).
 */
#include "chakai_test.h"

#define main counter_demo_main
#include "../examples/counter.c"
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

static ChakaiCmd fresh_cmd(void)
{
    ChakaiCmd c;

    chakai_cmd_none(&c);
    return c;
}

TEST(plus_and_equals_and_up_increment)
{
    Counter c = {0};
    ChakaiCmd cmd = fresh_cmd();
    ChakaiMsg plus = key_msg(KUCHI_KEY_CHAR, '+', 0);
    ChakaiMsg eq = key_msg(KUCHI_KEY_CHAR, '=', 0);
    ChakaiMsg up = key_msg(KUCHI_KEY_UP, 0, 0);

    counter_update(&c, &plus, &cmd);
    counter_update(&c, &eq, &cmd);
    counter_update(&c, &up, &cmd);
    CT_CHECK_EQ(c.count, 3);
    CT_CHECK_EQ(cmd.type, CHAKAI_CMD_NONE);
}

TEST(minus_and_underscore_and_down_decrement_below_zero)
{
    Counter c = {0};
    ChakaiCmd cmd = fresh_cmd();
    ChakaiMsg minus = key_msg(KUCHI_KEY_CHAR, '-', 0);
    ChakaiMsg us = key_msg(KUCHI_KEY_CHAR, '_', 0);
    ChakaiMsg down = key_msg(KUCHI_KEY_DOWN, 0, 0);

    counter_update(&c, &minus, &cmd);
    counter_update(&c, &us, &cmd);
    counter_update(&c, &down, &cmd);
    CT_CHECK_EQ(c.count, -3);
    CT_CHECK_EQ(cmd.type, CHAKAI_CMD_NONE);
}

TEST(q_escape_and_ctrl_c_return_the_quit_command_without_touching_the_count)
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
        Counter c = {7};
        ChakaiCmd cmd = fresh_cmd();

        counter_update(&c, msgs[i], &cmd);
        CT_CHECK_EQ(cmd.type, CHAKAI_CMD_QUIT);
        CT_CHECK_EQ(c.count, 7);
    }
}

TEST(keys_the_demo_does_not_know_change_nothing)
{
    Counter c = {5};
    ChakaiCmd cmd = fresh_cmd();
    ChakaiMsg x = key_msg(KUCHI_KEY_CHAR, 'x', 0);
    ChakaiMsg plain_c = key_msg(KUCHI_KEY_CHAR, 'c', 0);       /* c without Ctrl is not a quit */
    ChakaiMsg alt_plus = key_msg(KUCHI_KEY_CHAR, '+', KUCHI_MOD_ALT); /* modified: not the plain key */
    ChakaiMsg enter = key_msg(KUCHI_KEY_ENTER, 0, 0);

    counter_update(&c, &x, &cmd);
    counter_update(&c, &plain_c, &cmd);
    counter_update(&c, &alt_plus, &cmd);
    counter_update(&c, &enter, &cmd);
    CT_CHECK_EQ(c.count, 5);
    CT_CHECK_EQ(cmd.type, CHAKAI_CMD_NONE);
}

TEST(resize_and_tick_messages_are_ignored_by_update)
{
    Counter c = {2};
    ChakaiCmd cmd = fresh_cmd();
    ChakaiMsg resize;
    ChakaiMsg tick;

    memset(&resize, 0, sizeof resize);
    resize.type = CHAKAI_MSG_RESIZE;
    resize.cols = 100;
    resize.rows = 40;
    memset(&tick, 0, sizeof tick);
    tick.type = CHAKAI_MSG_TICK;
    tick.id = 1;
    counter_update(&c, &resize, &cmd);
    counter_update(&c, &tick, &cmd);
    CT_CHECK_EQ(c.count, 2);
    CT_CHECK_EQ(cmd.type, CHAKAI_CMD_NONE);
}

TEST(update_is_deterministic_the_same_messages_give_the_same_model)
{
    Counter a = {0};
    Counter b = {0};
    ChakaiCmd cmd = fresh_cmd();
    ChakaiMsg script[5];
    int i;

    script[0] = key_msg(KUCHI_KEY_CHAR, '+', 0);
    script[1] = key_msg(KUCHI_KEY_CHAR, '+', 0);
    script[2] = key_msg(KUCHI_KEY_DOWN, 0, 0);
    script[3] = key_msg(KUCHI_KEY_CHAR, 'z', 0);
    script[4] = key_msg(KUCHI_KEY_UP, 0, 0);
    for (i = 0; i < 5; i++) {
        counter_update(&a, &script[i], &cmd);
    }
    for (i = 0; i < 5; i++) {
        counter_update(&b, &script[i], &cmd);
    }
    CT_CHECK_EQ(a.count, 2);
    CT_CHECK_EQ(a.count, b.count);
}

TEST(update_never_overwrites_a_command_it_has_no_reason_to_change)
{
    Counter c = {0};
    ChakaiCmd cmd;
    ChakaiMsg plus = key_msg(KUCHI_KEY_CHAR, '+', 0);

    chakai_cmd_tick(&cmd, 3, 100); /* whatever the runtime handed in stays untouched by a plain key */
    counter_update(&c, &plus, &cmd);
    CT_CHECK_EQ(cmd.type, CHAKAI_CMD_TICK);
    CT_CHECK_EQ(cmd.tick.id, 3);
}

int main(int argc, char **argv)
{
    static const ct_case cases[] = {
        CT_CASE(plus_and_equals_and_up_increment),
        CT_CASE(minus_and_underscore_and_down_decrement_below_zero),
        CT_CASE(q_escape_and_ctrl_c_return_the_quit_command_without_touching_the_count),
        CT_CASE(keys_the_demo_does_not_know_change_nothing),
        CT_CASE(resize_and_tick_messages_are_ignored_by_update),
        CT_CASE(update_is_deterministic_the_same_messages_give_the_same_model),
        CT_CASE(update_never_overwrites_a_command_it_has_no_reason_to_change),
    };
    return ct_main("test_counter_update", cases, sizeof cases / sizeof cases[0], argc, argv);
}
