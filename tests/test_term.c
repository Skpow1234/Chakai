/* Feature: terminal ownership, restore on every exit path, and error paths of chakai_run. */
#include "test_app.h"

TEST(open_failure_returns_term_error_and_runs_nothing)
{
    TestApp a;

    app_reset(&a);
    kuchi_fake_fail_open(KUCHI_ERR_NOT_TTY);
    CT_CHECK_EQ(app_run(&a), CHAKAI_ERR_TERM);
    CT_CHECK_EQ(a.init_calls, 0);
    CT_CHECK_EQ(a.view_calls, 0);
    CT_CHECK_EQ(a.free_calls, 0);
    CT_CHECK_EQ(kuchi_fake_enter_alt_count(), 0);
    CT_CHECK_EQ(kuchi_fake_close_count(), 0);
}

TEST(enter_alt_failure_closes_the_terminal_it_opened)
{
    TestApp a;

    app_reset(&a);
    kuchi_fake_fail_enter_alt(KUCHI_ERR_UNSUPPORTED);
    CT_CHECK_EQ(app_run(&a), CHAKAI_ERR_TERM);
    CT_CHECK_EQ(kuchi_fake_close_count(), 1);
    CT_CHECK_EQ(kuchi_fake_is_open(), 0);
    CT_CHECK_EQ(a.init_calls, 0);
    CT_CHECK_EQ(a.free_calls, 0);
    CT_CHECK_STR(kuchi_fake_log(), "open alt close");
}

TEST(caller_owned_terminal_is_neither_opened_nor_closed_by_chakai)
{
    TestApp a;
    ChakaiProgram p;
    KuchiTerm *t = NULL;

    app_reset(&a);
    CT_CHECK_EQ(kuchi_open(&t), KUCHI_OK); /* the caller's own open */
    p = app_program(&a);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(chakai_run(&p, t), CHAKAI_OK);
    CT_CHECK_EQ(kuchi_fake_open_count(), 1);  /* only the caller's */
    CT_CHECK_EQ(kuchi_fake_close_count(), 0);
    CT_CHECK_EQ(kuchi_fake_is_open(), 1);
    CT_CHECK_EQ(kuchi_fake_enter_alt_count(), 1);
    CT_CHECK_EQ(kuchi_fake_leave_alt_count(), 1);
    CT_CHECK_EQ(kuchi_fake_in_alt(), 0);
    kuchi_close(t);
    CT_CHECK_EQ(kuchi_fake_is_open(), 0);
}

TEST(caller_owned_terminal_leaves_the_alt_screen_on_error)
{
    TestApp a;
    ChakaiProgram p;
    KuchiTerm *t = NULL;

    app_reset(&a);
    CT_CHECK_EQ(kuchi_open(&t), KUCHI_OK);
    p = app_program(&a);
    kuchi_fake_push_poll_error(KUCHI_ERR_IO);
    CT_CHECK_EQ(chakai_run(&p, t), CHAKAI_ERR_IO);
    CT_CHECK_EQ(kuchi_fake_in_alt(), 0);
    CT_CHECK_EQ(kuchi_fake_close_count(), 0);
    CT_CHECK_EQ(a.free_calls, 1);
    kuchi_close(t);
}

TEST(present_failure_on_the_first_frame_stops_before_polling)
{
    TestApp a;

    app_reset(&a);
    kuchi_fake_fail_present(1, KUCHI_ERR_IO);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_ERR_IO);
    CT_CHECK_EQ(kuchi_fake_poll_count(), 0);
    CT_CHECK_EQ(a.init_calls, 1);
    CT_CHECK_EQ(a.free_calls, 1);
    CT_CHECK_STR(kuchi_fake_log(), "open alt init view present unalt close free");
}

TEST(present_failure_on_a_later_frame_stops_the_loop_and_restores)
{
    TestApp a;

    app_reset(&a);
    kuchi_fake_fail_present(2, KUCHI_ERR_IO);
    kuchi_fake_push_char('a');
    kuchi_fake_push_char('a');
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_ERR_IO);
    CT_CHECK_EQ(a.update_calls, 1);
    CT_CHECK_EQ(kuchi_fake_is_open(), 0);
    CT_CHECK_EQ(kuchi_fake_in_alt(), 0);
    CT_CHECK_EQ(kuchi_fake_pending(), 2); /* the remaining script was not consumed */
}

TEST(poll_error_ends_the_run_with_io_error_and_restores)
{
    TestApp a;

    app_reset(&a);
    kuchi_fake_push_char('a');
    kuchi_fake_push_poll_error(KUCHI_ERR_IO);
    CT_CHECK_EQ(app_run(&a), CHAKAI_ERR_IO);
    CT_CHECK_STR(kuchi_fake_log(),
                 "open alt init view present poll update view present poll unalt close free");
}

TEST(closed_input_is_an_io_error)
{
    TestApp a;

    app_reset(&a);
    CT_CHECK_EQ(app_run(&a), CHAKAI_ERR_IO); /* empty script = input closed */
    CT_CHECK_EQ(kuchi_fake_close_count(), 1);
    CT_CHECK_EQ(a.free_calls, 1);
}

TEST(terminal_is_restored_before_free_model_runs)
{
    TestApp a;
    const char *log;
    size_t n;

    app_reset(&a);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    log = kuchi_fake_log();
    n = strlen(log);
    CT_CHECK(n > 16);
    CT_CHECK_STR(log + n - 16, "unalt close free");
}

TEST(a_run_can_follow_a_failed_open)
{
    TestApp a;

    app_reset(&a);
    kuchi_fake_fail_open(KUCHI_ERR_NOT_TTY);
    CT_CHECK_EQ(app_run(&a), CHAKAI_ERR_TERM);
    kuchi_fake_fail_open(KUCHI_OK);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.init_calls, 1);
    CT_CHECK_EQ(a.free_calls, 1);
    CT_CHECK_EQ(kuchi_fake_is_open(), 0);
}

int main(int argc, char **argv)
{
    static const ct_case cases[] = {
        CT_CASE(open_failure_returns_term_error_and_runs_nothing),
        CT_CASE(enter_alt_failure_closes_the_terminal_it_opened),
        CT_CASE(caller_owned_terminal_is_neither_opened_nor_closed_by_chakai),
        CT_CASE(caller_owned_terminal_leaves_the_alt_screen_on_error),
        CT_CASE(present_failure_on_the_first_frame_stops_before_polling),
        CT_CASE(present_failure_on_a_later_frame_stops_the_loop_and_restores),
        CT_CASE(poll_error_ends_the_run_with_io_error_and_restores),
        CT_CASE(closed_input_is_an_io_error),
        CT_CASE(terminal_is_restored_before_free_model_runs),
        CT_CASE(a_run_can_follow_a_failed_open),
    };
    return ct_main("test_term", cases, sizeof cases / sizeof cases[0], argc, argv);
}
