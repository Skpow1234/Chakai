/*
 * Feature: poll timeout handling. M0 has no tick command, so a timeout (poll
 * returns 0) means "nothing happened": no update and no redraw. Event types the
 * runtime does not forward are treated the same way.
 */
#include "test_app.h"

TEST(a_timeout_causes_neither_update_nor_redraw)
{
    TestApp a;

    app_reset(&a);
    kuchi_fake_push_timeout();
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.update_calls, 1); /* only the 'q' */
    CT_CHECK_EQ(kuchi_fake_frame_count(), 1);
    CT_CHECK_EQ(kuchi_fake_poll_count(), 2);
}

TEST(a_key_after_a_timeout_is_still_delivered)
{
    TestApp a;

    app_reset(&a);
    kuchi_fake_push_timeout();
    kuchi_fake_push_char('a');
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.msgs[0].codepoint, 'a');
    CT_CHECK_EQ(kuchi_fake_frame_count(), 2);
}

TEST(a_hundred_consecutive_timeouts_change_nothing)
{
    TestApp a;
    int i;

    app_reset(&a);
    for (i = 0; i < 100; i++) {
        kuchi_fake_push_timeout();
    }
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(kuchi_fake_poll_count(), 101);
    CT_CHECK_EQ(a.update_calls, 1);
    CT_CHECK_EQ(a.view_calls, 1);
}

TEST(timeouts_between_events_keep_the_event_order)
{
    TestApp a;

    app_reset(&a);
    kuchi_fake_push_char('a');
    kuchi_fake_push_timeout();
    kuchi_fake_push_resize(70, 20);
    kuchi_fake_push_timeout();
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.nmsgs, 3);
    CT_CHECK_EQ(a.msgs[0].type, CHAKAI_MSG_KEY);
    CT_CHECK_EQ(a.msgs[1].type, CHAKAI_MSG_RESIZE);
    CT_CHECK_EQ(a.msgs[2].codepoint, 'q');
}

TEST(only_timeouts_then_closed_input_is_an_io_error)
{
    TestApp a;

    app_reset(&a);
    kuchi_fake_push_timeout();
    kuchi_fake_push_timeout();
    CT_CHECK_EQ(app_run(&a), CHAKAI_ERR_IO);
    CT_CHECK_EQ(a.update_calls, 0);
    CT_CHECK_EQ(kuchi_fake_frame_count(), 1);
    CT_CHECK_EQ(kuchi_fake_poll_count(), 3);
    CT_CHECK_EQ(kuchi_fake_close_count(), 1);
}

TEST(an_event_type_chakai_does_not_forward_is_ignored_like_a_timeout)
{
    TestApp a;
    KuchiEvent ev;

    app_reset(&a);
    memset(&ev, 0, sizeof ev);
    ev.type = KUCHI_EVENT_NONE;
    kuchi_fake_push_event(&ev);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.update_calls, 1);
    CT_CHECK_EQ(kuchi_fake_frame_count(), 1);
}

TEST(every_poll_blocks_until_an_event_arrives)
{
    TestApp a;

    app_reset(&a);
    kuchi_fake_push_timeout();
    CT_CHECK_EQ(app_run(&a), CHAKAI_ERR_IO);
    CT_CHECK_EQ(kuchi_fake_last_poll_timeout(), -1);
}

int main(int argc, char **argv)
{
    static const ct_case cases[] = {
        CT_CASE(a_timeout_causes_neither_update_nor_redraw),
        CT_CASE(a_key_after_a_timeout_is_still_delivered),
        CT_CASE(a_hundred_consecutive_timeouts_change_nothing),
        CT_CASE(timeouts_between_events_keep_the_event_order),
        CT_CASE(only_timeouts_then_closed_input_is_an_io_error),
        CT_CASE(an_event_type_chakai_does_not_forward_is_ignored_like_a_timeout),
        CT_CASE(every_poll_blocks_until_an_event_arrives),
    };
    return ct_main("test_timeout", cases, sizeof cases / sizeof cases[0], argc, argv);
}
