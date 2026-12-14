/*
 * Feature (v0.3.1): run options and chakai_run_ex (ChakaiOptions: terminal mode and start-up
 * command). The default mode must be exactly chakai_run; the controlling-tty mode opens the
 * terminal through kuchi_open_ex(KUCHI_OPEN_CONTROLLING_TTY). All against kuchi_fake (it models
 * "stdin / stdout are pipes" with kuchi_fake_set_stdio_is_tty(0)); no real terminal, no sleeping.
 */
#include "test_app.h"

static int g_init_cmd_calls;
static int g_init_cmd_saw_none;

static void init_cmd_tick(void *model, ChakaiCmd *out)
{
    (void)model;
    g_init_cmd_calls++;
    g_init_cmd_saw_none = (out->type == CHAKAI_CMD_NONE);
    kuchi_fake_note("initcmd");
    chakai_cmd_tick(out, 7, 25);
}

static void init_cmd_quit(void *model, ChakaiCmd *out)
{
    (void)model;
    g_init_cmd_calls++;
    kuchi_fake_note("initcmd");
    chakai_cmd_quit(out);
}

static void quit_on_tick(TestApp *app, const ChakaiMsg *msg, ChakaiCmd *out)
{
    (void)app;
    if (msg->type == CHAKAI_MSG_TICK) {
        chakai_cmd_quit(out);
    }
}

static void reset(TestApp *a)
{
    app_reset(a);
    g_init_cmd_calls = 0;
    g_init_cmd_saw_none = 0;
}

static int run_ex(TestApp *a, ChakaiTermMode mode, ChakaiInitCmdFn init_cmd)
{
    ChakaiProgram p = app_program(a);
    ChakaiOptions o;

    memset(&o, 0, sizeof o);
    o.term_mode = mode;
    o.init_cmd = init_cmd;
    return chakai_run_ex(&p, &o);
}

/* nothing of the program ran and the terminal is not left open */
static void check_nothing_ran(const TestApp *a)
{
    CT_CHECK_EQ(a->init_calls, 0);
    CT_CHECK_EQ(a->update_calls, 0);
    CT_CHECK_EQ(a->view_calls, 0);
    CT_CHECK_EQ(a->free_calls, 0); /* the app still owns the model */
    CT_CHECK_EQ(kuchi_fake_enter_alt_count(), 0);
    CT_CHECK_EQ(kuchi_fake_frame_count(), 0);
    CT_CHECK_EQ(kuchi_fake_poll_count(), 0);
    CT_CHECK(!kuchi_fake_is_open());
}

TEST(zero_options_behave_exactly_like_chakai_run)
{
    TestApp a;
    TestApp b;
    ChakaiProgram p;
    ChakaiOptions zero = {0};
    char log_a[512];
    size_t i;

    reset(&a);
    kuchi_fake_push_char('x');
    kuchi_fake_push_resize(100, 30);
    kuchi_fake_push_char('q');
    p = app_program(&a);
    CT_CHECK_EQ(chakai_run(&p, NULL), CHAKAI_OK);
    snprintf(log_a, sizeof log_a, "%s", kuchi_fake_log());
    CT_CHECK_STR(log_a, "open alt init view present poll update view present poll update view present "
                        "poll update unalt close free");
    CT_CHECK_EQ(kuchi_fake_open_ex_count(), 0);

    reset(&b);
    kuchi_fake_push_char('x');
    kuchi_fake_push_resize(100, 30);
    kuchi_fake_push_char('q');
    p = app_program(&b);
    CT_CHECK_EQ(chakai_run_ex(&p, &zero), CHAKAI_OK);
    CT_CHECK_STR(kuchi_fake_log(), log_a);
    CT_CHECK_EQ(kuchi_fake_open_ex_count(), 0);
    CT_CHECK_EQ(b.nmsgs, a.nmsgs);
    for (i = 0; i < (size_t)b.nmsgs && i < (size_t)a.nmsgs; i++) {
        CT_CHECK_EQ(b.msgs[i].type, a.msgs[i].type);
        CT_CHECK_EQ(b.msgs[i].cols, a.msgs[i].cols);
    }
    CT_CHECK_EQ(kuchi_fake_frame_count(), 3);
    CT_CHECK_STR(kuchi_fake_frame(2), "count=2");
    CT_CHECK_EQ(b.free_calls, 1);
}

TEST(a_zero_option_struct_means_the_default_terminal_and_no_start_up_command)
{
    ChakaiOptions zero = {0};

    CT_CHECK_EQ(zero.term_mode, CHAKAI_TERM_DEFAULT);
    CT_CHECK_EQ(CHAKAI_TERM_DEFAULT, 0);
    CT_CHECK(zero.init_cmd == NULL);
    CT_CHECK(CHAKAI_TERM_CONTROLLING_TTY != CHAKAI_TERM_DEFAULT);
}

TEST(default_mode_opens_with_kuchi_open_and_not_open_ex)
{
    TestApp a;

    reset(&a);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(run_ex(&a, CHAKAI_TERM_DEFAULT, NULL), CHAKAI_OK);
    CT_CHECK_EQ(kuchi_fake_open_count(), 1);
    CT_CHECK_EQ(kuchi_fake_open_ex_count(), 0);
    CT_CHECK_EQ(kuchi_fake_close_count(), 1);
    CT_CHECK_STR(kuchi_fake_log(), "open alt init view present poll update unalt close free");
}

TEST(default_mode_still_needs_stdin_and_stdout_to_be_terminals)
{
    TestApp a;

    reset(&a);
    kuchi_fake_set_stdio_is_tty(0);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(run_ex(&a, CHAKAI_TERM_DEFAULT, NULL), CHAKAI_ERR_TERM);
    check_nothing_ran(&a);
}

TEST(controlling_tty_mode_opens_through_open_ex_with_the_controlling_tty_flag)
{
    TestApp a;

    reset(&a);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(run_ex(&a, CHAKAI_TERM_CONTROLLING_TTY, NULL), CHAKAI_OK);
    CT_CHECK_EQ(kuchi_fake_open_ex_count(), 1);
    CT_CHECK_EQ(kuchi_fake_last_open_flags(), (int)KUCHI_OPEN_CONTROLLING_TTY);
    CT_CHECK_EQ(kuchi_fake_open_count(), 0); /* kuchi_open is not called */
    CT_CHECK_EQ(kuchi_fake_close_count(), 1);
    CT_CHECK_EQ(kuchi_fake_leave_alt_count(), 1);
    CT_CHECK(!kuchi_fake_is_open());
    CT_CHECK_STR(kuchi_fake_log(), "open_ex alt init view present poll update unalt close free");
}

TEST(controlling_tty_mode_runs_when_stdin_and_stdout_are_pipes)
{
    TestApp a;

    reset(&a);
    kuchi_fake_set_stdio_is_tty(0);
    kuchi_fake_push_char('a');
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(run_ex(&a, CHAKAI_TERM_CONTROLLING_TTY, NULL), CHAKAI_OK);
    CT_CHECK_EQ(a.nmsgs, 2);
    CT_CHECK_EQ(kuchi_fake_frame_count(), 2);
    CT_CHECK_EQ(a.free_calls, 1);
}

TEST(a_failed_controlling_terminal_open_returns_the_error_and_runs_nothing)
{
    TestApp a;

    reset(&a);
    kuchi_fake_fail_open_ex(KUCHI_ERR_NO_TTY);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(run_ex(&a, CHAKAI_TERM_CONTROLLING_TTY, init_cmd_tick), CHAKAI_ERR_TERM);
    check_nothing_ran(&a);
    CT_CHECK_EQ(g_init_cmd_calls, 0); /* not even the start-up command */
    CT_CHECK_EQ(kuchi_fake_open_ex_count(), 1);
    CT_CHECK_EQ(kuchi_fake_close_count(), 0);
    CT_CHECK_EQ(kuchi_fake_pending(), 1); /* the scripted key was never read */
    CT_CHECK_STR(kuchi_fake_log(), "open_ex");
}

TEST(any_controlling_terminal_open_failure_maps_to_the_term_error)
{
    static const int codes[] = {KUCHI_ERR_NO_TTY, KUCHI_ERR_IO, KUCHI_ERR_STATE, KUCHI_ERR_NOMEM,
                                KUCHI_ERR_UNSUPPORTED, KUCHI_ERR_ARG};
    size_t i;

    for (i = 0; i < sizeof codes / sizeof codes[0]; i++) {
        TestApp a;

        reset(&a);
        kuchi_fake_fail_open_ex(codes[i]);
        CT_CHECK_EQ(run_ex(&a, CHAKAI_TERM_CONTROLLING_TTY, NULL), CHAKAI_ERR_TERM);
        check_nothing_ran(&a);
    }
}

TEST(a_failed_controlling_open_does_not_poison_the_next_run)
{
    TestApp a;

    reset(&a);
    kuchi_fake_fail_open_ex(KUCHI_ERR_NO_TTY);
    CT_CHECK_EQ(run_ex(&a, CHAKAI_TERM_CONTROLLING_TTY, NULL), CHAKAI_ERR_TERM);
    kuchi_fake_fail_open_ex(KUCHI_OK);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(run_ex(&a, CHAKAI_TERM_CONTROLLING_TTY, NULL), CHAKAI_OK);
    CT_CHECK_EQ(a.init_calls, 1);
    CT_CHECK_EQ(a.free_calls, 1);
    CT_CHECK_EQ(kuchi_fake_open_ex_count(), 2);
}

TEST(enter_alt_failure_in_controlling_mode_closes_the_terminal_and_returns_the_term_error)
{
    TestApp a;

    reset(&a);
    kuchi_fake_fail_enter_alt(KUCHI_ERR_IO);
    CT_CHECK_EQ(run_ex(&a, CHAKAI_TERM_CONTROLLING_TTY, init_cmd_tick), CHAKAI_ERR_TERM);
    CT_CHECK_EQ(kuchi_fake_close_count(), 1);
    CT_CHECK(!kuchi_fake_is_open());
    CT_CHECK_EQ(a.init_calls, 0);
    CT_CHECK_EQ(a.free_calls, 0);
    CT_CHECK_EQ(g_init_cmd_calls, 0);
}

TEST(the_terminal_is_restored_on_every_controlling_tty_exit_path)
{
    TestApp a;

    reset(&a); /* input closed: the script is empty and the poll blocks forever */
    CT_CHECK_EQ(run_ex(&a, CHAKAI_TERM_CONTROLLING_TTY, NULL), CHAKAI_ERR_IO);
    CT_CHECK_EQ(kuchi_fake_leave_alt_count(), 1);
    CT_CHECK_EQ(kuchi_fake_close_count(), 1);
    CT_CHECK_EQ(a.free_calls, 1);

    reset(&a); /* the first present fails */
    kuchi_fake_fail_present(1, KUCHI_ERR_IO);
    CT_CHECK_EQ(run_ex(&a, CHAKAI_TERM_CONTROLLING_TTY, NULL), CHAKAI_ERR_IO);
    CT_CHECK_EQ(kuchi_fake_leave_alt_count(), 1);
    CT_CHECK_EQ(kuchi_fake_close_count(), 1);
    CT_CHECK_EQ(a.free_calls, 1);
    CT_CHECK(!kuchi_fake_is_open());
}

TEST(the_start_up_command_is_called_once_between_init_and_the_first_frame)
{
    TestApp a;

    reset(&a);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(run_ex(&a, CHAKAI_TERM_DEFAULT, init_cmd_tick), CHAKAI_OK);
    CT_CHECK_EQ(g_init_cmd_calls, 1);
    CT_CHECK(g_init_cmd_saw_none);
    CT_CHECK_STR(kuchi_fake_log(), "open alt init initcmd view present poll update unalt close free");
}

TEST(the_start_up_command_is_called_once_in_controlling_tty_mode_too)
{
    TestApp a;

    reset(&a);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(run_ex(&a, CHAKAI_TERM_CONTROLLING_TTY, init_cmd_tick), CHAKAI_OK);
    CT_CHECK_EQ(g_init_cmd_calls, 1);
    CT_CHECK_STR(kuchi_fake_log(), "open_ex alt init initcmd view present poll update unalt close free");
}

TEST(a_tick_from_the_options_start_up_command_fires_without_any_input)
{
    TestApp a;

    reset(&a);
    a.on_msg = quit_on_tick;
    CT_CHECK_EQ(run_ex(&a, CHAKAI_TERM_CONTROLLING_TTY, init_cmd_tick), CHAKAI_OK);
    CT_CHECK_EQ(a.nmsgs, 1);
    CT_CHECK_EQ(a.msgs[0].type, CHAKAI_MSG_TICK);
    CT_CHECK_EQ(a.msgs[0].id, 7);
    CT_CHECK_EQ(a.msg_time[0], 25);
    CT_CHECK_EQ(g_init_cmd_calls, 1);
}

TEST(a_quit_from_the_options_start_up_command_ends_the_run_before_any_frame)
{
    TestApp a;

    reset(&a);
    CT_CHECK_EQ(run_ex(&a, CHAKAI_TERM_CONTROLLING_TTY, init_cmd_quit), CHAKAI_OK);
    CT_CHECK_EQ(a.view_calls, 0);
    CT_CHECK_EQ(a.free_calls, 1);
    CT_CHECK_STR(kuchi_fake_log(), "open_ex alt init initcmd unalt close free");
}

TEST(no_start_up_command_in_the_options_is_chakai_run_with_a_null_callback)
{
    TestApp a;

    reset(&a);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(run_ex(&a, CHAKAI_TERM_DEFAULT, NULL), CHAKAI_OK);
    CT_CHECK_EQ(g_init_cmd_calls, 0);
    CT_CHECK_EQ(kuchi_fake_poll_timeout_at(0), -1); /* nothing armed: block for input */
}

TEST(null_options_are_the_zero_options)
{
    TestApp a;
    ChakaiProgram p;

    reset(&a);
    kuchi_fake_push_char('q');
    p = app_program(&a);
    CT_CHECK_EQ(chakai_run_ex(&p, NULL), CHAKAI_OK);
    CT_CHECK_STR(kuchi_fake_log(), "open alt init view present poll update unalt close free");
    CT_CHECK_EQ(kuchi_fake_open_ex_count(), 0);
}

TEST(an_unknown_terminal_mode_is_rejected_before_anything_is_opened)
{
    static const int modes[] = {-1, 2, 3, 99, 1 << 20};
    size_t i;

    for (i = 0; i < sizeof modes / sizeof modes[0]; i++) {
        TestApp a;
        ChakaiProgram p;
        ChakaiOptions o;

        reset(&a);
        memset(&o, 0, sizeof o);
        o.term_mode = (ChakaiTermMode)modes[i];
        o.init_cmd = init_cmd_tick;
        p = app_program(&a);
        CT_CHECK_EQ(chakai_run_ex(&p, &o), CHAKAI_ERR_ARG);
        check_nothing_ran(&a);
        CT_CHECK_EQ(kuchi_fake_open_count(), 0);
        CT_CHECK_EQ(kuchi_fake_open_ex_count(), 0);
        CT_CHECK_EQ(g_init_cmd_calls, 0);
        CT_CHECK_STR(kuchi_fake_log(), "");
    }
}

TEST(an_invalid_program_is_rejected_in_both_modes_without_opening_the_terminal)
{
    TestApp a;
    ChakaiProgram p;
    ChakaiOptions o = {0};

    reset(&a);
    CT_CHECK_EQ(chakai_run_ex(NULL, &o), CHAKAI_ERR_ARG);
    CT_CHECK_EQ(chakai_run_ex(NULL, NULL), CHAKAI_ERR_ARG);
    p = app_program(&a);
    p.update = NULL;
    CT_CHECK_EQ(chakai_run_ex(&p, &o), CHAKAI_ERR_ARG);
    p = app_program(&a);
    p.view = NULL;
    o.term_mode = CHAKAI_TERM_CONTROLLING_TTY;
    CT_CHECK_EQ(chakai_run_ex(&p, &o), CHAKAI_ERR_ARG);
    CT_CHECK_EQ(kuchi_fake_open_count(), 0);
    CT_CHECK_EQ(kuchi_fake_open_ex_count(), 0);
    CT_CHECK_STR(kuchi_fake_log(), "");
    CT_CHECK_EQ(a.free_calls, 0);
}

TEST(designated_initializers_build_the_options_without_naming_every_field)
{
    TestApp a;
    ChakaiProgram p;
    ChakaiOptions o = {.term_mode = CHAKAI_TERM_CONTROLLING_TTY};

    reset(&a);
    kuchi_fake_push_char('q');
    p = app_program(&a);
    CT_CHECK(o.init_cmd == NULL);
    CT_CHECK_EQ(chakai_run_ex(&p, &o), CHAKAI_OK);
    CT_CHECK_EQ(kuchi_fake_last_open_flags(), (int)KUCHI_OPEN_CONTROLLING_TTY);
}

TEST(the_options_are_read_only_and_reusable_across_runs)
{
    TestApp a;
    ChakaiProgram p;
    const ChakaiOptions o = {.term_mode = CHAKAI_TERM_CONTROLLING_TTY, .init_cmd = init_cmd_tick};

    reset(&a);
    a.on_msg = quit_on_tick;
    p = app_program(&a);
    CT_CHECK_EQ(chakai_run_ex(&p, &o), CHAKAI_OK);
    CT_CHECK_EQ(chakai_run_ex(&p, &o), CHAKAI_OK);
    CT_CHECK_EQ(g_init_cmd_calls, 2);
    CT_CHECK_EQ(a.init_calls, 2);
    CT_CHECK_EQ(a.free_calls, 2);
    CT_CHECK_EQ(kuchi_fake_open_ex_count(), 2);
    CT_CHECK_EQ(kuchi_fake_close_count(), 2);
    CT_CHECK(!kuchi_fake_is_open());
}

TEST(the_existing_entry_points_never_use_open_ex)
{
    TestApp a;
    TestApp b;
    ChakaiProgram p;
    KuchiTerm *t = NULL;

    reset(&a);
    a.on_msg = quit_on_tick;
    kuchi_fake_push_char('q');
    p = app_program(&a);
    CT_CHECK_EQ(chakai_run(&p, NULL), CHAKAI_OK);
    CT_CHECK_EQ(chakai_run_with_init_cmd(&p, init_cmd_tick, NULL), CHAKAI_OK); /* ends on its tick */
    CT_CHECK_EQ(kuchi_fake_open_ex_count(), 0);

    reset(&b); /* a caller-owned terminal is used as given, whatever the mode would be */
    CT_CHECK_EQ(kuchi_open(&t), KUCHI_OK);
    kuchi_fake_push_char('q');
    p = app_program(&b);
    CT_CHECK_EQ(chakai_run(&p, t), CHAKAI_OK);
    CT_CHECK(kuchi_fake_is_open());
    kuchi_close(t);
    CT_CHECK_EQ(kuchi_fake_open_ex_count(), 0);
}

int main(int argc, char **argv)
{
    static const ct_case cases[] = {
        CT_CASE(zero_options_behave_exactly_like_chakai_run),
        CT_CASE(a_zero_option_struct_means_the_default_terminal_and_no_start_up_command),
        CT_CASE(default_mode_opens_with_kuchi_open_and_not_open_ex),
        CT_CASE(default_mode_still_needs_stdin_and_stdout_to_be_terminals),
        CT_CASE(controlling_tty_mode_opens_through_open_ex_with_the_controlling_tty_flag),
        CT_CASE(controlling_tty_mode_runs_when_stdin_and_stdout_are_pipes),
        CT_CASE(a_failed_controlling_terminal_open_returns_the_error_and_runs_nothing),
        CT_CASE(any_controlling_terminal_open_failure_maps_to_the_term_error),
        CT_CASE(a_failed_controlling_open_does_not_poison_the_next_run),
        CT_CASE(enter_alt_failure_in_controlling_mode_closes_the_terminal_and_returns_the_term_error),
        CT_CASE(the_terminal_is_restored_on_every_controlling_tty_exit_path),
        CT_CASE(the_start_up_command_is_called_once_between_init_and_the_first_frame),
        CT_CASE(the_start_up_command_is_called_once_in_controlling_tty_mode_too),
        CT_CASE(a_tick_from_the_options_start_up_command_fires_without_any_input),
        CT_CASE(a_quit_from_the_options_start_up_command_ends_the_run_before_any_frame),
        CT_CASE(no_start_up_command_in_the_options_is_chakai_run_with_a_null_callback),
        CT_CASE(null_options_are_the_zero_options),
        CT_CASE(an_unknown_terminal_mode_is_rejected_before_anything_is_opened),
        CT_CASE(an_invalid_program_is_rejected_in_both_modes_without_opening_the_terminal),
        CT_CASE(designated_initializers_build_the_options_without_naming_every_field),
        CT_CASE(the_options_are_read_only_and_reusable_across_runs),
        CT_CASE(the_existing_entry_points_never_use_open_ex),
    };
    return ct_main("test_run_ex", cases, sizeof cases / sizeof cases[0], argc, argv);
}
