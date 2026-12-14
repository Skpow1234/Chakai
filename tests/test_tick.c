/*
 * Feature: the tick command (chakai_cmd_tick / chakai_cmd_tick_cancel and the
 * timer messages the runtime delivers). Time is virtual: the fake clock only moves
 * when kuchi_poll waits, so nothing here sleeps.
 */
#include "test_app.h"

#include <limits.h>

/* ---- hooks: what the test program answers with ---- */

static int g_rearm_left;   /* tick hook: re-arm this many more times */
static int g_rearm_ms;

/* 'a' arms tick 7 in 100 ms; a TICK message quits. */
static void arm_7_quit_on_tick(TestApp *app, const ChakaiMsg *msg, ChakaiCmd *out)
{
    (void)app;
    if (msg->type == CHAKAI_MSG_KEY && msg->codepoint == 'a') {
        chakai_cmd_tick(out, 7, 100);
    } else if (msg->type == CHAKAI_MSG_TICK) {
        chakai_cmd_quit(out);
    }
}

/* 'a' starts a tick chain; every tick re-arms until g_rearm_left runs out, then quits. */
static void chain_ticks(TestApp *app, const ChakaiMsg *msg, ChakaiCmd *out)
{
    (void)app;
    if (msg->type == CHAKAI_MSG_KEY && msg->codepoint == 'a') {
        chakai_cmd_tick(out, 1, g_rearm_ms);
    } else if (msg->type == CHAKAI_MSG_TICK) {
        if (g_rearm_left-- > 0) {
            chakai_cmd_tick(out, 1, g_rearm_ms);
        } else {
            chakai_cmd_quit(out);
        }
    }
}

/* 'a' arms tick 1 (100 ms); 'b' arms it again (replace); 'c' cancels it. Ticks are counted only. */
static void arm_replace_cancel(TestApp *app, const ChakaiMsg *msg, ChakaiCmd *out)
{
    (void)app;
    if (msg->type != CHAKAI_MSG_KEY) {
        return;
    }
    if (msg->codepoint == 'a' || msg->codepoint == 'b') {
        chakai_cmd_tick(out, 1, 100);
    } else if (msg->codepoint == 'c') {
        chakai_cmd_tick_cancel(out, 1);
    }
}

/* Key 'a'+n arms tick id n with the given delay (see g_delay[]); ticks are only recorded. */
static int g_delay[8];
static void arm_by_key(TestApp *app, const ChakaiMsg *msg, ChakaiCmd *out)
{
    (void)app;
    if (msg->type == CHAKAI_MSG_KEY && msg->codepoint >= 'a' && msg->codepoint < 'a' + 8) {
        int n = (int)(msg->codepoint - 'a');

        chakai_cmd_tick(out, n, g_delay[n]);
    }
}

/* Every key press arms a distinct, far-away tick id (the id is the key's codepoint). */
static void arm_many(TestApp *app, const ChakaiMsg *msg, ChakaiCmd *out)
{
    (void)app;
    if (msg->type == CHAKAI_MSG_KEY && msg->key == KUCHI_KEY_CHAR && msg->codepoint != 'q') {
        chakai_cmd_tick(out, (int)msg->codepoint, INT_MAX);
    }
}

/* ---- the tick message ---- */

TEST(a_single_tick_arrives_once_after_its_interval)
{
    TestApp a;

    app_reset(&a);
    a.on_msg = arm_7_quit_on_tick;
    kuchi_fake_push_char('a');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.nmsgs, 2);
    CT_CHECK_EQ(a.msgs[1].type, CHAKAI_MSG_TICK);
    CT_CHECK_EQ(a.msgs[1].id, 7);
    CT_CHECK_EQ(a.msg_time[1], 100); /* exactly the requested interval */
    CT_CHECK_EQ(a.nticks, 1);
    CT_CHECK_EQ(kuchi_fake_frame_count(), 2); /* first frame + the one after 'a'; none after quit */
}

TEST(the_tick_message_has_no_key_or_size_fields_set)
{
    TestApp a;

    app_reset(&a);
    a.on_msg = arm_7_quit_on_tick;
    kuchi_fake_push_char('a');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.msgs[1].key, KUCHI_KEY_NONE);
    CT_CHECK_EQ(a.msgs[1].codepoint, 0);
    CT_CHECK_EQ(a.msgs[1].mods, 0);
    CT_CHECK_EQ(a.msgs[1].cols, 0);
    CT_CHECK_EQ(a.msgs[1].rows, 0);
}

TEST(a_tick_causes_a_redraw_like_any_message)
{
    TestApp a;

    app_reset(&a);
    g_rearm_left = 2;
    g_rearm_ms = 10;
    a.on_msg = chain_ticks;
    kuchi_fake_push_char('a');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    /* updates: 'a', tick, tick, tick(quit); frames: first + after 'a' + after 2 re-arming ticks */
    CT_CHECK_EQ(a.update_calls, 4);
    CT_CHECK_EQ(kuchi_fake_frame_count(), 4);
}

TEST(a_tick_does_not_repeat_unless_the_app_arms_it_again)
{
    TestApp a;

    app_reset(&a);
    a.on_msg = arm_replace_cancel;
    kuchi_fake_push_char('a');
    kuchi_fake_at(1000); /* long after the 100 ms tick */
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.nticks, 1); /* one-shot: fired once at 100, not again by 1000 */
}

TEST(a_re_armed_tick_chain_keeps_a_steady_interval)
{
    TestApp a;
    int i;

    app_reset(&a);
    g_rearm_left = 4;
    g_rearm_ms = 250;
    a.on_msg = chain_ticks;
    kuchi_fake_push_char('a');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.nticks, 5);
    for (i = 1; i <= 5; i++) {
        CT_CHECK_EQ(a.msg_time[i], 250 * i);
    }
}

TEST(a_tick_with_zero_delay_is_delivered_without_waiting)
{
    TestApp a;

    app_reset(&a);
    g_rearm_left = 0;
    g_rearm_ms = 0;
    a.on_msg = chain_ticks;
    kuchi_fake_push_char('a');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.nticks, 1);
    CT_CHECK_EQ(a.msg_time[1], 0);
    CT_CHECK_EQ(kuchi_fake_poll_count(), 1); /* only the poll that returned 'a' */
}

TEST(a_huge_tick_interval_neither_overflows_nor_fires)
{
    TestApp a;

    app_reset(&a);
    a.on_msg = arm_many;
    kuchi_fake_push_char('a');
    kuchi_fake_at(5000);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.nticks, 0);
    CT_CHECK_EQ(kuchi_fake_poll_timeout_at(1), INT_MAX); /* the wait after arming it */
}

/* ---- cancel and replace ---- */

TEST(cancelling_a_pending_tick_stops_it)
{
    TestApp a;

    app_reset(&a);
    a.on_msg = arm_replace_cancel;
    kuchi_fake_push_char('a');
    kuchi_fake_at(50);
    kuchi_fake_push_char('c');
    kuchi_fake_at(500);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.nticks, 0);
    CT_CHECK_EQ(kuchi_fake_poll_timeout_at(2), -1); /* nothing pending after the cancel */
}

TEST(arming_a_pending_id_again_replaces_its_deadline)
{
    TestApp a;
    int i;
    int tick_at = -1;

    app_reset(&a);
    a.on_msg = arm_replace_cancel;
    kuchi_fake_push_char('a'); /* due at 100 */
    kuchi_fake_at(60);
    kuchi_fake_push_char('b'); /* re-armed: due at 160, not 100 */
    kuchi_fake_at(300);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.nticks, 1); /* a single tick, not two */
    for (i = 0; i < a.nmsgs; i++) {
        if (a.msgs[i].type == CHAKAI_MSG_TICK) {
            tick_at = (int)a.msg_time[i];
        }
    }
    CT_CHECK_EQ(tick_at, 160);
}

TEST(cancelling_an_id_that_is_not_pending_is_harmless)
{
    TestApp a;

    app_reset(&a);
    a.on_msg = arm_replace_cancel;
    kuchi_fake_push_char('c');
    kuchi_fake_push_char('c');
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.nticks, 0);
    CT_CHECK_EQ(a.update_calls, 3);
}

TEST(a_cancelled_tick_can_be_armed_again)
{
    TestApp a;

    app_reset(&a);
    a.on_msg = arm_replace_cancel;
    kuchi_fake_push_char('a');
    kuchi_fake_push_char('c');
    kuchi_fake_push_char('a');
    kuchi_fake_at(1000);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.nticks, 1);
}

/* ---- ordering ---- */

TEST(ticks_with_different_deadlines_arrive_earliest_first)
{
    TestApp a;

    app_reset(&a);
    g_delay[0] = 300;
    g_delay[1] = 100;
    g_delay[2] = 200;
    a.on_msg = arm_by_key; /* ids 0, 1, 2 armed by keys a, b, c at t = 0 */
    kuchi_fake_push_char('a');
    kuchi_fake_push_char('b');
    kuchi_fake_push_char('c');
    kuchi_fake_at(400);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.nmsgs, 7);
    CT_CHECK_EQ(a.msgs[3].id, 1);
    CT_CHECK_EQ(a.msgs[4].id, 2);
    CT_CHECK_EQ(a.msgs[5].id, 0);
    CT_CHECK_EQ(a.msg_time[3], 100);
    CT_CHECK_EQ(a.msg_time[4], 200);
    CT_CHECK_EQ(a.msg_time[5], 300);
}

TEST(ticks_with_the_same_deadline_arrive_in_arming_order)
{
    TestApp a;

    app_reset(&a);
    g_delay[0] = g_delay[1] = g_delay[2] = 100;
    a.on_msg = arm_by_key;
    kuchi_fake_push_char('c');
    kuchi_fake_push_char('a');
    kuchi_fake_push_char('b');
    kuchi_fake_at(200);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.msgs[3].id, 2);
    CT_CHECK_EQ(a.msgs[4].id, 0);
    CT_CHECK_EQ(a.msgs[5].id, 1);
}

TEST(ticks_and_keys_interleave_by_time)
{
    TestApp a;

    app_reset(&a);
    a.on_msg = arm_7_quit_on_tick;
    kuchi_fake_push_char('a');   /* t=0, arms tick 7 for t=100 */
    kuchi_fake_at(50);
    kuchi_fake_push_char('x');   /* before the tick */
    kuchi_fake_at(150);
    kuchi_fake_push_char('y');   /* after the tick: never seen, the tick quits at 100 */
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.nmsgs, 3);
    CT_CHECK_EQ(a.msgs[1].codepoint, 'x');
    CT_CHECK_EQ(a.msgs[2].type, CHAKAI_MSG_TICK);
    CT_CHECK_EQ(a.msg_time[1], 50);
    CT_CHECK_EQ(a.msg_time[2], 100);
}

TEST(a_waiting_key_goes_before_a_tick_that_is_due_at_the_same_time)
{
    TestApp a;

    app_reset(&a);
    a.on_msg = arm_replace_cancel; /* 'a' arms tick 1 for t=100 */
    kuchi_fake_push_char('a');
    kuchi_fake_at(100);
    kuchi_fake_push_char('x'); /* arrives exactly when the tick is due */
    kuchi_fake_at(101);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.nmsgs, 4);
    CT_CHECK_EQ(a.msgs[1].codepoint, 'x'); /* input wins when both are ready... */
    CT_CHECK_EQ(a.msgs[2].type, CHAKAI_MSG_TICK); /* ...and the tick follows before the next poll */
}

TEST(a_zero_delay_tick_loop_cannot_starve_waiting_keys)
{
    TestApp a;
    int i;
    int q_seen = -1;

    app_reset(&a);
    g_rearm_left = 1000000;
    g_rearm_ms = 0;
    a.on_msg = chain_ticks; /* 'a' starts an endless 0 ms tick chain */
    kuchi_fake_push_char('a');
    kuchi_fake_push_char('q'); /* already waiting */
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    for (i = 0; i < a.nmsgs; i++) {
        if (a.msgs[i].type == CHAKAI_MSG_KEY && a.msgs[i].codepoint == 'q') {
            q_seen = i;
        }
    }
    CT_CHECK(q_seen >= 0 && q_seen <= 3); /* 'q' got in within a message or two, not after 1e6 ticks */
}

/* ---- quit, errors, lifecycle ---- */

TEST(a_pending_tick_is_not_delivered_after_quit)
{
    TestApp a;

    app_reset(&a);
    a.on_msg = arm_replace_cancel;
    kuchi_fake_push_char('a');
    kuchi_fake_at(50);
    kuchi_fake_push_char('q'); /* quits before the tick at 100 */
    kuchi_fake_at(120);
    kuchi_fake_push_char('z'); /* would be after the tick time; never read */
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.nticks, 0);
    CT_CHECK_EQ(a.free_calls, 1);
    CT_CHECK_EQ(kuchi_fake_pending(), 1);
    CT_CHECK_EQ(kuchi_fake_close_count(), 1);
}

TEST(pending_ticks_do_not_leak_into_the_next_run)
{
    TestApp a;
    TestApp b;

    app_reset(&a);
    a.on_msg = arm_replace_cancel;
    kuchi_fake_push_char('a'); /* arms tick 1, then quits with it pending */
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);

    app_reset(&b); /* also resets the fake, including its clock */
    kuchi_fake_at(500);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&b), CHAKAI_OK);
    CT_CHECK_EQ(b.nticks, 0);
    CT_CHECK_EQ(b.update_calls, 1);
}

TEST(too_many_pending_ticks_end_the_run_with_a_full_error)
{
    TestApp a;
    int i;

    app_reset(&a);
    a.on_msg = arm_many;
    for (i = 0; i < CHAKAI_MAX_TICKS + 1; i++) {
        kuchi_fake_push_char((uint32_t)('A' + i)); /* 33 different ids */
    }
    CT_CHECK_EQ(app_run(&a), CHAKAI_ERR_FULL);
    CT_CHECK_EQ(a.update_calls, CHAKAI_MAX_TICKS + 1);
    CT_CHECK_EQ(a.free_calls, 1);
    CT_CHECK_EQ(kuchi_fake_close_count(), 1); /* the terminal is restored on this path too */
    CT_CHECK_EQ(kuchi_fake_leave_alt_count(), 1);
    CT_CHECK(strcmp(chakai_strerror(CHAKAI_ERR_FULL), "unknown error") != 0);
}

TEST(exactly_the_maximum_number_of_pending_ticks_is_fine)
{
    TestApp a;
    int i;

    app_reset(&a);
    a.on_msg = arm_many;
    for (i = 0; i < CHAKAI_MAX_TICKS; i++) {
        kuchi_fake_push_char((uint32_t)('A' + i));
    }
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
}

/* ---- the constructors ---- */

TEST(the_tick_constructor_fills_id_and_delay)
{
    ChakaiCmd c;

    memset(&c, 0xAB, sizeof c);
    CT_CHECK_EQ(chakai_cmd_tick(&c, 42, 1500), CHAKAI_OK);
    CT_CHECK_EQ(c.type, CHAKAI_CMD_TICK);
    CT_CHECK_EQ(c.tick.id, 42);
    CT_CHECK_EQ(c.tick.after_ms, 1500);
}

TEST(the_tick_constructor_accepts_zero_and_the_largest_delay_and_any_id)
{
    ChakaiCmd c;

    CT_CHECK_EQ(chakai_cmd_tick(&c, 0, 0), CHAKAI_OK);
    CT_CHECK_EQ(c.tick.after_ms, 0);
    CT_CHECK_EQ(chakai_cmd_tick(&c, INT_MIN, INT_MAX), CHAKAI_OK);
    CT_CHECK_EQ(c.tick.after_ms, INT_MAX);
    CT_CHECK_EQ(c.tick.id, INT_MIN);
}

TEST(the_tick_constructor_rejects_bad_arguments)
{
    ChakaiCmd c;

    chakai_cmd_quit(&c);
    CT_CHECK_EQ(chakai_cmd_tick(&c, 1, -1), CHAKAI_ERR_ARG);
    CT_CHECK_EQ(c.type, CHAKAI_CMD_NONE); /* a failed constructor leaves "none" */
    CT_CHECK_EQ(chakai_cmd_tick(&c, 1, INT_MIN), CHAKAI_ERR_ARG);
    CT_CHECK_EQ(chakai_cmd_tick(NULL, 1, 10), CHAKAI_ERR_ARG);
    CT_CHECK_EQ(chakai_cmd_tick_cancel(NULL, 1), CHAKAI_ERR_ARG);
}

TEST(the_cancel_constructor_fills_the_id_and_overwrites_a_tick)
{
    ChakaiCmd c;

    chakai_cmd_tick(&c, 5, 99);
    CT_CHECK_EQ(chakai_cmd_tick_cancel(&c, 5), CHAKAI_OK);
    CT_CHECK_EQ(c.type, CHAKAI_CMD_TICK_CANCEL);
    CT_CHECK_EQ(c.tick.id, 5);
    CT_CHECK_EQ(c.tick.after_ms, 0);
    chakai_cmd_none(&c);
    CT_CHECK_EQ(c.type, CHAKAI_CMD_NONE);
}

int main(int argc, char **argv)
{
    static const ct_case cases[] = {
        CT_CASE(a_single_tick_arrives_once_after_its_interval),
        CT_CASE(the_tick_message_has_no_key_or_size_fields_set),
        CT_CASE(a_tick_causes_a_redraw_like_any_message),
        CT_CASE(a_tick_does_not_repeat_unless_the_app_arms_it_again),
        CT_CASE(a_re_armed_tick_chain_keeps_a_steady_interval),
        CT_CASE(a_tick_with_zero_delay_is_delivered_without_waiting),
        CT_CASE(a_huge_tick_interval_neither_overflows_nor_fires),
        CT_CASE(cancelling_a_pending_tick_stops_it),
        CT_CASE(arming_a_pending_id_again_replaces_its_deadline),
        CT_CASE(cancelling_an_id_that_is_not_pending_is_harmless),
        CT_CASE(a_cancelled_tick_can_be_armed_again),
        CT_CASE(ticks_with_different_deadlines_arrive_earliest_first),
        CT_CASE(ticks_with_the_same_deadline_arrive_in_arming_order),
        CT_CASE(ticks_and_keys_interleave_by_time),
        CT_CASE(a_waiting_key_goes_before_a_tick_that_is_due_at_the_same_time),
        CT_CASE(a_zero_delay_tick_loop_cannot_starve_waiting_keys),
        CT_CASE(a_pending_tick_is_not_delivered_after_quit),
        CT_CASE(pending_ticks_do_not_leak_into_the_next_run),
        CT_CASE(too_many_pending_ticks_end_the_run_with_a_full_error),
        CT_CASE(exactly_the_maximum_number_of_pending_ticks_is_fine),
        CT_CASE(the_tick_constructor_fills_id_and_delay),
        CT_CASE(the_tick_constructor_accepts_zero_and_the_largest_delay_and_any_id),
        CT_CASE(the_tick_constructor_rejects_bad_arguments),
        CT_CASE(the_cancel_constructor_fills_the_id_and_overwrites_a_tick),
    };
    return ct_main("test_tick", cases, sizeof cases / sizeof cases[0], argc, argv);
}
