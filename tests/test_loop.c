/* Feature: the runtime loop (chakai_run): open -> init -> view -> present -> poll -> update -> ... */
#include "test_app.h"

TEST(order_open_init_view_present_then_events)
{
    TestApp a;

    app_reset(&a);
    kuchi_fake_push_char('a');
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_STR(kuchi_fake_log(),
                 "open alt init view present poll update view present poll update unalt close free");
}

TEST(quit_on_first_event_draws_only_the_first_frame)
{
    TestApp a;

    app_reset(&a);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(kuchi_fake_frame_count(), 1);
    CT_CHECK_EQ(a.init_calls, 1);
    CT_CHECK_EQ(a.update_calls, 1);
    CT_CHECK_EQ(a.view_calls, 1);
    CT_CHECK_STR(kuchi_fake_log(), "open alt init view present poll update unalt close free");
}

TEST(two_hundred_events_give_two_hundred_and_one_frames)
{
    TestApp a;
    int i;

    app_reset(&a);
    for (i = 0; i < 200; i++) {
        kuchi_fake_push_char('a');
    }
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.update_calls, 201);
    CT_CHECK_EQ(a.view_calls, 201); /* first frame + one per non-quit event */
    CT_CHECK_EQ(kuchi_fake_frame_count(), 201);
    CT_CHECK_EQ(kuchi_fake_poll_count(), 201);
}

TEST(presented_bytes_are_exactly_what_view_appended)
{
    static const char text[] = {'a', '\0', 'b', '\x1b', '[', 'K'};
    TestApp a;

    app_reset(&a);
    a.view_text = text;
    a.view_text_len = sizeof text;
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(kuchi_fake_frame_len(0), sizeof text);
    CT_CHECK(memcmp(kuchi_fake_frame(0), text, sizeof text) == 0);
}

TEST(view_sees_the_model_changes_made_by_update)
{
    TestApp a;

    app_reset(&a);
    kuchi_fake_push_char('a');
    kuchi_fake_push_char('a');
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_STR(kuchi_fake_frame(0), "count=0");
    CT_CHECK_STR(kuchi_fake_frame(1), "count=1");
    CT_CHECK_STR(kuchi_fake_frame(2), "count=2");
    CT_CHECK_EQ(a.count, 3);
}

TEST(run_twice_in_a_row_opens_and_closes_each_time)
{
    TestApp a;

    app_reset(&a);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(kuchi_fake_open_count(), 2);
    CT_CHECK_EQ(kuchi_fake_close_count(), 2);
    CT_CHECK_EQ(a.init_calls, 2);
    CT_CHECK_EQ(a.free_calls, 2);
    CT_CHECK_EQ(kuchi_fake_is_open(), 0);
}

TEST(poll_waits_without_a_timeout)
{
    TestApp a;

    app_reset(&a);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(kuchi_fake_last_poll_timeout(), -1); /* negative = block until an event */
}

TEST(first_frame_is_presented_before_any_poll)
{
    TestApp a;

    app_reset(&a);
    CT_CHECK_EQ(app_run(&a), CHAKAI_ERR_IO); /* empty script: the first poll fails */
    CT_CHECK_EQ(kuchi_fake_frame_count(), 1);
    CT_CHECK_EQ(kuchi_fake_poll_count(), 1);
    CT_CHECK_STR(kuchi_fake_frame(0), "count=0");
}

int main(int argc, char **argv)
{
    static const ct_case cases[] = {
        CT_CASE(order_open_init_view_present_then_events),
        CT_CASE(quit_on_first_event_draws_only_the_first_frame),
        CT_CASE(two_hundred_events_give_two_hundred_and_one_frames),
        CT_CASE(presented_bytes_are_exactly_what_view_appended),
        CT_CASE(view_sees_the_model_changes_made_by_update),
        CT_CASE(run_twice_in_a_row_opens_and_closes_each_time),
        CT_CASE(poll_waits_without_a_timeout),
        CT_CASE(first_frame_is_presented_before_any_poll),
    };
    return ct_main("test_loop", cases, sizeof cases / sizeof cases[0], argc, argv);
}
