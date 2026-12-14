/* Feature: the quit command ends the loop and the terminal is restored. */
#include "test_app.h"

static int g_entry_types[8];
static int g_entry_n;

/* Records the command it is handed, then sets a command value the runtime does not know. */
static void probing_update(void *model, const ChakaiMsg *msg, ChakaiCmd *out)
{
    (void)model;
    (void)msg;
    if (g_entry_n < 8) {
        g_entry_types[g_entry_n++] = (int)out->type;
    }
    if (g_entry_n == 3) {
        chakai_cmd_quit(out);
    } else {
        out->type = (ChakaiCmdType)99; /* unknown: must behave like "none" */
    }
}

static void probing_view(const void *model, ChakaiView *out)
{
    (void)model;
    (void)chakai_view_puts(out, "v");
}

TEST(quit_ends_the_loop_with_ok)
{
    TestApp a;

    app_reset(&a);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
}

TEST(quit_restores_the_terminal)
{
    TestApp a;

    app_reset(&a);
    kuchi_fake_push_char('a');
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(kuchi_fake_is_open(), 0);
    CT_CHECK_EQ(kuchi_fake_in_alt(), 0);
    CT_CHECK_EQ(kuchi_fake_leave_alt_count(), 1);
    CT_CHECK_EQ(kuchi_fake_close_count(), 1);
}

TEST(no_frame_is_drawn_after_the_quit_update)
{
    TestApp a;

    app_reset(&a);
    kuchi_fake_push_char('a');
    kuchi_fake_push_char('a');
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(kuchi_fake_frame_count(), 3); /* first frame + one per 'a', none for 'q' */
}

TEST(events_after_the_quit_are_not_consumed)
{
    TestApp a;

    app_reset(&a);
    kuchi_fake_push_char('q');
    kuchi_fake_push_char('a');
    kuchi_fake_push_char('a');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.update_calls, 1);
    CT_CHECK_EQ(kuchi_fake_pending(), 2);
}

TEST(each_update_starts_with_a_fresh_none_command)
{
    ChakaiProgram p;

    kuchi_fake_reset();
    g_entry_n = 0;
    memset(&p, 0, sizeof p);
    p.update = probing_update;
    p.view = probing_view;
    kuchi_fake_push_char('a');
    kuchi_fake_push_char('a');
    kuchi_fake_push_char('a');
    CT_CHECK_EQ(chakai_run(&p, NULL), CHAKAI_OK);
    CT_CHECK_EQ(g_entry_n, 3);
    CT_CHECK_EQ(g_entry_types[0], CHAKAI_CMD_NONE);
    CT_CHECK_EQ(g_entry_types[1], CHAKAI_CMD_NONE); /* update 1 left an unknown value behind */
    CT_CHECK_EQ(g_entry_types[2], CHAKAI_CMD_NONE);
}

TEST(quit_can_be_issued_from_a_resize_message)
{
    TestApp a;

    app_reset(&a);
    a.quit_after = 1; /* quit on the first update, whatever the message */
    kuchi_fake_push_resize(60, 20);
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.msgs[0].type, CHAKAI_MSG_RESIZE);
    CT_CHECK_EQ(kuchi_fake_close_count(), 1);
}

TEST(quit_calls_free_model_exactly_once_after_the_terminal_is_restored)
{
    TestApp a;

    app_reset(&a);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.free_calls, 1);
}

TEST(an_explicit_none_command_does_not_stop_the_loop)
{
    TestApp a;

    app_reset(&a);
    a.explicit_none = 1;
    kuchi_fake_push_char('a');
    kuchi_fake_push_char('a');
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.update_calls, 3);
}

int main(int argc, char **argv)
{
    static const ct_case cases[] = {
        CT_CASE(quit_ends_the_loop_with_ok),
        CT_CASE(quit_restores_the_terminal),
        CT_CASE(no_frame_is_drawn_after_the_quit_update),
        CT_CASE(events_after_the_quit_are_not_consumed),
        CT_CASE(each_update_starts_with_a_fresh_none_command),
        CT_CASE(quit_can_be_issued_from_a_resize_message),
        CT_CASE(quit_calls_free_model_exactly_once_after_the_terminal_is_restored),
        CT_CASE(an_explicit_none_command_does_not_stop_the_loop),
    };
    return ct_main("test_quit", cases, sizeof cases / sizeof cases[0], argc, argv);
}
