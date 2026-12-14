/*
 * Feature: the poll timeout is derived from the pending tick commands. No tick
 * pending: block forever (-1). Otherwise: the time left until the earliest one,
 * 0 when one is due, so the loop sleeps instead of spinning. Everything is read
 * from the fake's log of the timeout passed to every kuchi_poll.
 */
#include "test_app.h"

#include <limits.h>

/* 'a' arms tick 1 in 100 ms, 'b' tick 2 in 40 ms, 'z' tick 3 in 0 ms, 'c' tick 4 in 100 ms. */
static void arm_some(TestApp *app, const ChakaiMsg *msg, ChakaiCmd *out)
{
    (void)app;
    if (msg->type != CHAKAI_MSG_KEY) {
        return;
    }
    if (msg->codepoint == 'a') {
        chakai_cmd_tick(out, 1, 100);
    } else if (msg->codepoint == 'b') {
        chakai_cmd_tick(out, 2, 40);
    } else if (msg->codepoint == 'z') {
        chakai_cmd_tick(out, 3, 0);
    } else if (msg->codepoint == 'c') {
        chakai_cmd_tick(out, 4, 100);
    }
}

TEST(without_ticks_every_poll_blocks_forever)
{
    TestApp a;

    app_reset(&a);
    kuchi_fake_push_char('x');
    kuchi_fake_push_char('y');
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(kuchi_fake_poll_count(), 3);
    CT_CHECK_EQ(kuchi_fake_poll_timeout_at(0), -1);
    CT_CHECK_EQ(kuchi_fake_poll_timeout_at(1), -1);
    CT_CHECK_EQ(kuchi_fake_poll_timeout_at(2), -1);
}

TEST(the_timeout_is_the_time_left_until_the_tick)
{
    TestApp a;

    app_reset(&a);
    a.on_msg = arm_some;
    kuchi_fake_push_char('a'); /* t=0: tick due at 100 */
    kuchi_fake_at(30);
    kuchi_fake_push_char('x'); /* t=30: 70 ms left */
    kuchi_fake_at(1000);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(kuchi_fake_poll_timeout_at(0), -1);  /* nothing pending yet */
    CT_CHECK_EQ(kuchi_fake_poll_timeout_at(1), 100); /* returns 'x' at 30 */
    CT_CHECK_EQ(kuchi_fake_poll_timeout_at(2), 70);  /* returns 0 at 100: the tick */
    CT_CHECK_EQ(kuchi_fake_poll_timeout_at(3), -1);  /* the tick is gone: block again */
}

TEST(the_earliest_pending_tick_decides_the_timeout)
{
    TestApp a;

    app_reset(&a);
    a.on_msg = arm_some;
    kuchi_fake_push_char('a'); /* 100 ms */
    kuchi_fake_push_char('b'); /* 40 ms */
    kuchi_fake_at(500);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(kuchi_fake_poll_timeout_at(1), 100); /* only 'a' armed so far */
    CT_CHECK_EQ(kuchi_fake_poll_timeout_at(2), 40);  /* 'b' is earlier than the rest of 'a' */
    CT_CHECK_EQ(kuchi_fake_poll_timeout_at(3), 60);  /* then what is left of 'a' */
    CT_CHECK_EQ(kuchi_fake_poll_timeout_at(4), -1);
}

TEST(a_tick_that_is_already_due_is_delivered_before_polling)
{
    TestApp a;

    app_reset(&a);
    a.on_msg = arm_some;
    kuchi_fake_push_char('z'); /* tick due immediately */
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    /* polls: 'z', then (the tick comes first, no poll), then 'q' */
    CT_CHECK_EQ(kuchi_fake_poll_count(), 2);
    CT_CHECK_EQ(a.nticks, 1);
    CT_CHECK_EQ(a.msgs[1].type, CHAKAI_MSG_TICK);
}

TEST(after_a_tick_the_next_poll_is_non_blocking_when_another_is_due)
{
    TestApp a;

    app_reset(&a);
    a.on_msg = arm_some;
    kuchi_fake_push_char('a'); /* tick 1 due at 100 */
    kuchi_fake_push_char('c'); /* tick 4 due at 100 too */
    kuchi_fake_at(1000);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(kuchi_fake_poll_timeout_at(2), 100); /* waits for the first tick */
    CT_CHECK_EQ(kuchi_fake_poll_timeout_at(3), 0);   /* the second is due: look at input, do not block */
    CT_CHECK_EQ(kuchi_fake_poll_timeout_at(4), -1);
    CT_CHECK_EQ(a.nticks, 2);
    CT_CHECK_EQ(a.msgs[2].id, 1);
    CT_CHECK_EQ(a.msgs[3].id, 4);
}

TEST(an_early_wake_up_without_a_due_tick_just_waits_again)
{
    TestApp a;

    app_reset(&a);
    a.on_msg = arm_some;
    kuchi_fake_push_char('a'); /* tick due at 100 */
    kuchi_fake_push_early_wake();
    kuchi_fake_push_early_wake();
    kuchi_fake_at(1000);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(kuchi_fake_poll_timeout_at(1), 100); /* woke at once with nothing: same wait... */
    CT_CHECK_EQ(kuchi_fake_poll_timeout_at(2), 100); /* ...again... */
    CT_CHECK_EQ(kuchi_fake_poll_timeout_at(3), 100); /* ...until the tick is really due */
    CT_CHECK_EQ(a.nticks, 1);
    CT_CHECK_EQ(a.update_calls, 3); /* 'a', the tick, 'q': early wake-ups cause no update */
    CT_CHECK_EQ(kuchi_fake_frame_count(), 3);
}

TEST(waiting_for_a_tick_does_not_spin)
{
    TestApp a;
    int i;
    int zero_polls = 0;

    app_reset(&a);
    a.on_msg = arm_some;
    kuchi_fake_push_char('a');
    kuchi_fake_at(5000);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    for (i = 0; i < kuchi_fake_poll_count(); i++) {
        if (kuchi_fake_poll_timeout_at((size_t)i) == 0) {
            zero_polls++;
        }
    }
    CT_CHECK_EQ(zero_polls, 0);
    CT_CHECK_EQ(kuchi_fake_poll_count(), 3); /* 'a', one wait for the tick, then 'q' */
}

TEST(a_scripted_timeout_with_a_tick_pending_lets_time_pass)
{
    TestApp a;

    app_reset(&a);
    a.on_msg = arm_some;
    kuchi_fake_push_char('a'); /* tick due at 100 */
    kuchi_fake_push_timeout(); /* the poll waits its 100 ms and returns 0 */
    kuchi_fake_at(1000);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.nticks, 1);
    CT_CHECK_EQ(a.msg_time[1], 100);
}

TEST(a_poll_error_while_a_tick_is_pending_is_an_io_error)
{
    TestApp a;

    app_reset(&a);
    a.on_msg = arm_some;
    kuchi_fake_push_char('a');
    kuchi_fake_push_poll_error(KUCHI_ERR_IO);
    CT_CHECK_EQ(app_run(&a), CHAKAI_ERR_IO);
    CT_CHECK_EQ(a.nticks, 0);
    CT_CHECK_EQ(a.free_calls, 1);
    CT_CHECK_EQ(kuchi_fake_close_count(), 1);
}

int main(int argc, char **argv)
{
    static const ct_case cases[] = {
        CT_CASE(without_ticks_every_poll_blocks_forever),
        CT_CASE(the_timeout_is_the_time_left_until_the_tick),
        CT_CASE(the_earliest_pending_tick_decides_the_timeout),
        CT_CASE(a_tick_that_is_already_due_is_delivered_before_polling),
        CT_CASE(after_a_tick_the_next_poll_is_non_blocking_when_another_is_due),
        CT_CASE(an_early_wake_up_without_a_due_tick_just_waits_again),
        CT_CASE(waiting_for_a_tick_does_not_spin),
        CT_CASE(a_scripted_timeout_with_a_tick_pending_lets_time_pass),
        CT_CASE(a_poll_error_while_a_tick_is_pending_is_an_io_error),
    };
    return ct_main("test_tick_timeout", cases, sizeof cases / sizeof cases[0], argc, argv);
}
