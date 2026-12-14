/* Feature: resize message delivery and the size the view sees afterwards. */
#include "test_app.h"

TEST(resize_is_delivered_with_the_new_size)
{
    TestApp a;

    app_reset(&a);
    kuchi_fake_push_resize(100, 30);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.msgs[0].type, CHAKAI_MSG_RESIZE);
    CT_CHECK_EQ(a.msgs[0].cols, 100);
    CT_CHECK_EQ(a.msgs[0].rows, 30);
    CT_CHECK_EQ(a.msgs[0].key, KUCHI_KEY_NONE);
    CT_CHECK_EQ(a.msgs[0].codepoint, 0);
}

TEST(view_sees_the_updated_size_after_a_resize)
{
    TestApp a;

    app_reset(&a);
    kuchi_fake_set_size(80, 24);
    kuchi_fake_push_resize(132, 43);
    kuchi_fake_push_char('a'); /* one more frame after the resize */
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.view_cols, 132);
    CT_CHECK_EQ(a.view_rows, 43);
}

TEST(first_view_sees_the_initial_size)
{
    TestApp a;

    app_reset(&a);
    kuchi_fake_set_size(57, 19);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.view_cols, 57); /* the only view() call was the first frame */
    CT_CHECK_EQ(a.view_rows, 19);
}

TEST(smallest_and_zero_sizes_are_delivered_as_reported)
{
    TestApp a;

    app_reset(&a);
    kuchi_fake_push_resize(1, 1);
    kuchi_fake_push_resize(0, 0);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.msgs[0].cols, 1);
    CT_CHECK_EQ(a.msgs[0].rows, 1);
    CT_CHECK_EQ(a.msgs[1].cols, 0);
    CT_CHECK_EQ(a.msgs[1].rows, 0);
}

TEST(very_large_sizes_are_delivered_as_reported)
{
    TestApp a;

    app_reset(&a);
    kuchi_fake_push_resize(32767, 32767);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.msgs[0].cols, 32767);
    CT_CHECK_EQ(a.msgs[0].rows, 32767);
}

TEST(a_resize_triggers_a_redraw)
{
    TestApp a;

    app_reset(&a);
    kuchi_fake_push_resize(90, 25);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(kuchi_fake_frame_count(), 2); /* first frame + the one after the resize */
}

TEST(resizes_and_keys_keep_their_relative_order)
{
    TestApp a;

    app_reset(&a);
    kuchi_fake_push_char('a');
    kuchi_fake_push_resize(70, 20);
    kuchi_fake_push_char('b');
    kuchi_fake_push_resize(71, 21);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.nmsgs, 5);
    CT_CHECK_EQ(a.msgs[0].type, CHAKAI_MSG_KEY);
    CT_CHECK_EQ(a.msgs[1].type, CHAKAI_MSG_RESIZE);
    CT_CHECK_EQ(a.msgs[2].type, CHAKAI_MSG_KEY);
    CT_CHECK_EQ(a.msgs[3].type, CHAKAI_MSG_RESIZE);
    CT_CHECK_EQ(a.msgs[3].cols, 71);
}

TEST(a_resize_message_carries_no_key_data)
{
    TestApp a;
    KuchiEvent ev;

    app_reset(&a);
    memset(&ev, 0, sizeof ev);
    ev.type = KUCHI_EVENT_RESIZE;
    ev.cols = 64;
    ev.rows = 16;
    ev.key = KUCHI_KEY_UP; /* junk in fields that do not belong to a resize */
    ev.codepoint = 'k';
    ev.mods = KUCHI_MOD_CTRL;
    kuchi_fake_push_event(&ev);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.msgs[0].key, KUCHI_KEY_NONE);
    CT_CHECK_EQ(a.msgs[0].codepoint, 0);
    CT_CHECK_EQ(a.msgs[0].mods, 0);
}

int main(int argc, char **argv)
{
    static const ct_case cases[] = {
        CT_CASE(resize_is_delivered_with_the_new_size),
        CT_CASE(view_sees_the_updated_size_after_a_resize),
        CT_CASE(first_view_sees_the_initial_size),
        CT_CASE(smallest_and_zero_sizes_are_delivered_as_reported),
        CT_CASE(very_large_sizes_are_delivered_as_reported),
        CT_CASE(a_resize_triggers_a_redraw),
        CT_CASE(resizes_and_keys_keep_their_relative_order),
        CT_CASE(a_resize_message_carries_no_key_data),
    };
    return ct_main("test_resize", cases, sizeof cases / sizeof cases[0], argc, argv);
}
