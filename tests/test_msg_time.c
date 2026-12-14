/*
 * Feature (M2): every message carries a timestamp (ChakaiMsg.time_ms) from the clock behind
 * chakai_now_ms(). Time is virtual: the fake clock only moves when kuchi_poll waits (or a test
 * moves it), so nothing sleeps. Only differences between timestamps are checked, because the
 * clock's origin is arbitrary.
 */
#include "test_app.h"

static int g_chain_left;

/* 'a' starts a 40 ms tick chain; ticks re-arm g_chain_left more times, then quit. */
static void chain_40ms(TestApp *app, const ChakaiMsg *msg, ChakaiCmd *out)
{
    (void)app;
    if (msg->type == CHAKAI_MSG_KEY && msg->codepoint == 'a') {
        chakai_cmd_tick(out, 1, 40);
    } else if (msg->type == CHAKAI_MSG_TICK) {
        if (g_chain_left-- > 0) {
            chakai_cmd_tick(out, 1, 40);
        } else {
            chakai_cmd_quit(out);
        }
    }
}

/* 'a' arms a 100 ms tick; a tick quits. */
static void arm_100_quit_on_tick(TestApp *app, const ChakaiMsg *msg, ChakaiCmd *out)
{
    (void)app;
    if (msg->type == CHAKAI_MSG_KEY && msg->codepoint == 'a') {
        chakai_cmd_tick(out, 9, 100);
    } else if (msg->type == CHAKAI_MSG_TICK) {
        chakai_cmd_quit(out);
    }
}

static int64_t g_now_in_update;
static int64_t g_stamp_in_update;
static void record_now(TestApp *app, const ChakaiMsg *msg, ChakaiCmd *out)
{
    (void)app;
    (void)out;
    if (msg->type == CHAKAI_MSG_KEY && msg->codepoint == 'a') {
        g_now_in_update = chakai_now_ms();
        g_stamp_in_update = msg->time_ms;
    }
}

/* a slow view: 300 virtual ms pass while the frame is drawn */
static void slow_view(const void *model, ChakaiView *out)
{
    (void)model;
    kuchi_fake_advance(300);
    chakai_view_puts(out, "slow");
}

TEST(a_key_message_carries_its_delivery_time)
{
    TestApp a;

    app_reset(&a);
    kuchi_fake_at(0);
    kuchi_fake_push_char('a');
    kuchi_fake_at(250);
    kuchi_fake_push_char('b');
    kuchi_fake_at(900);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.nmsgs, 3);
    CT_CHECK_EQ(a.msgs[1].time_ms - a.msgs[0].time_ms, 250);
    CT_CHECK_EQ(a.msgs[2].time_ms - a.msgs[0].time_ms, 900);
}

TEST(a_tick_message_carries_the_time_it_was_delivered)
{
    TestApp a;

    app_reset(&a);
    a.on_msg = arm_100_quit_on_tick;
    kuchi_fake_push_char('a');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.nmsgs, 2);
    CT_CHECK_EQ(a.msgs[1].type, CHAKAI_MSG_TICK);
    CT_CHECK_EQ(a.msgs[1].time_ms - a.msgs[0].time_ms, 100); /* armed after the key, due 100 ms later */
}

TEST(a_resize_message_carries_a_timestamp_too)
{
    TestApp a;

    app_reset(&a);
    kuchi_fake_push_char('a');
    kuchi_fake_at(70);
    kuchi_fake_push_resize(100, 30);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.msgs[1].type, CHAKAI_MSG_RESIZE);
    CT_CHECK_EQ(a.msgs[1].time_ms - a.msgs[0].time_ms, 70);
    CT_CHECK_EQ(a.msgs[1].cols, 100); /* the other fields are as before */
}

TEST(a_tick_chain_is_stamped_one_interval_apart)
{
    TestApp a;
    int i;

    app_reset(&a);
    g_chain_left = 4;
    a.on_msg = chain_40ms;
    kuchi_fake_push_char('a');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.nticks, 5);
    for (i = 2; i < a.nmsgs; i++) {
        CT_CHECK_EQ(a.msgs[i].time_ms - a.msgs[i - 1].time_ms, 40);
    }
}

TEST(timestamps_never_go_backwards_in_a_mixed_stream)
{
    TestApp a;
    int i;

    app_reset(&a);
    g_chain_left = 3;
    a.on_msg = chain_40ms;
    kuchi_fake_push_char('a');
    kuchi_fake_at(30);
    kuchi_fake_push_char('x');
    kuchi_fake_at(90);
    kuchi_fake_push_resize(90, 20);
    kuchi_fake_at(95);
    kuchi_fake_push_char('y');
    kuchi_fake_at(400);
    kuchi_fake_push_char('q');
    (void)app_run(&a);
    CT_CHECK(a.nmsgs >= 6);
    for (i = 1; i < a.nmsgs; i++) {
        CT_CHECK(a.msgs[i].time_ms >= a.msgs[i - 1].time_ms);
    }
}

TEST(the_timestamp_is_the_delivery_time_even_when_the_tick_was_late)
{
    TestApp a;
    ChakaiProgram p = app_program(&a);

    app_reset(&a);
    a.on_msg = arm_100_quit_on_tick;
    p.view = slow_view; /* each frame takes 300 ms, so the 100 ms tick is delivered late */
    kuchi_fake_push_char('a');
    CT_CHECK_EQ(chakai_run(&p, NULL), CHAKAI_OK);
    CT_CHECK_EQ(a.nmsgs, 2);
    /* first frame +300, then the key at once, then the frame after it +300 before the tick is popped */
    CT_CHECK_EQ(a.msgs[1].time_ms - a.msgs[0].time_ms, 300);
}

TEST(chakai_now_ms_follows_the_clock_and_matches_the_message_stamp)
{
    int64_t t0;
    TestApp a;

    kuchi_fake_reset();
    t0 = chakai_now_ms();
    kuchi_fake_advance(250);
    CT_CHECK_EQ(chakai_now_ms() - t0, 250);
    CT_CHECK_EQ(chakai_now_ms(), chakai_now_ms()); /* a reading does not move the clock */

    app_reset(&a);
    a.on_msg = record_now;
    kuchi_fake_push_char('a');
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(g_stamp_in_update, g_now_in_update); /* nothing happened between stamp and read */
}

TEST(messages_that_are_not_forwarded_do_not_reach_update_at_all)
{
    TestApp a;
    KuchiEvent none;

    app_reset(&a);
    memset(&none, 0, sizeof none);
    none.type = KUCHI_EVENT_NONE;
    kuchi_fake_push_event(&none);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.nmsgs, 1); /* only the key; the event Chakai does not forward has no message to stamp */
    CT_CHECK_EQ(a.msgs[0].type, CHAKAI_MSG_KEY);
}

int main(int argc, char **argv)
{
    static const ct_case cases[] = {
        CT_CASE(a_key_message_carries_its_delivery_time),
        CT_CASE(a_tick_message_carries_the_time_it_was_delivered),
        CT_CASE(a_resize_message_carries_a_timestamp_too),
        CT_CASE(a_tick_chain_is_stamped_one_interval_apart),
        CT_CASE(timestamps_never_go_backwards_in_a_mixed_stream),
        CT_CASE(the_timestamp_is_the_delivery_time_even_when_the_tick_was_late),
        CT_CASE(chakai_now_ms_follows_the_clock_and_matches_the_message_stamp),
        CT_CASE(messages_that_are_not_forwarded_do_not_reach_update_at_all),
    };
    return ct_main("test_msg_time", cases, sizeof cases / sizeof cases[0], argc, argv);
}
