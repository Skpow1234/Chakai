/*
 * Feature (M2): a start-up command (chakai_run_with_init_cmd). The callback runs once, right
 * after init and before the first frame; the command it returns is executed like one returned
 * by update. Time is virtual (kuchi_fake), nothing sleeps.
 */
#include "test_app.h"

static int  g_init_cmd_calls;
static int  g_saw_none;      /* the command was "none" on entry */
static int  g_mode;          /* which command init_cmd writes (see below) */

enum { MODE_NONE = 0, MODE_TICK, MODE_TICK_ZERO, MODE_QUIT, MODE_BATCH, MODE_CANCEL };

static void init_cmd(void *model, ChakaiCmd *out)
{
    (void)model;
    g_init_cmd_calls++;
    g_saw_none = (out->type == CHAKAI_CMD_NONE);
    kuchi_fake_note("initcmd");
    switch (g_mode) {
    case MODE_TICK:
        chakai_cmd_tick(out, 5, 50);
        break;
    case MODE_TICK_ZERO:
        chakai_cmd_tick(out, 6, 0);
        break;
    case MODE_QUIT:
        chakai_cmd_quit(out);
        break;
    case MODE_BATCH: {
        ChakaiCmd c[3];

        chakai_cmd_tick(&c[0], 1, 10);
        chakai_cmd_tick(&c[1], 2, 20);
        chakai_cmd_tick(&c[2], 3, 30);
        chakai_cmd_batch(out, c, 3);
        break;
    }
    case MODE_CANCEL:
        chakai_cmd_tick_cancel(out, 99);
        break;
    default:
        break;
    }
}

static void reset(TestApp *a, int mode)
{
    app_reset(a);
    g_init_cmd_calls = 0;
    g_saw_none = 0;
    g_mode = mode;
}

/* quit on the first tick (instead of waiting for a 'q') */
static void quit_on_tick(TestApp *app, const ChakaiMsg *msg, ChakaiCmd *out)
{
    (void)app;
    if (msg->type == CHAKAI_MSG_TICK) {
        chakai_cmd_quit(out);
    }
}

/* quit on the third tick */
static void quit_on_third_tick(TestApp *app, const ChakaiMsg *msg, ChakaiCmd *out)
{
    if (msg->type == CHAKAI_MSG_TICK && app->nticks == 3) {
        chakai_cmd_quit(out);
    }
}

static int run_with(TestApp *a, ChakaiInitCmdFn fn)
{
    ChakaiProgram p = app_program(a);

    return chakai_run_with_init_cmd(&p, fn, NULL);
}

TEST(a_tick_from_the_start_up_command_fires_without_any_input)
{
    TestApp a;

    reset(&a, MODE_TICK);
    a.on_msg = quit_on_tick;
    CT_CHECK_EQ(run_with(&a, init_cmd), CHAKAI_OK);
    CT_CHECK_EQ(a.nmsgs, 1);
    CT_CHECK_EQ(a.msgs[0].type, CHAKAI_MSG_TICK);
    CT_CHECK_EQ(a.msgs[0].id, 5);
    CT_CHECK_EQ(a.msg_time[0], 50); /* armed at start-up time (virtual 0) for 50 ms */
    CT_CHECK_EQ(kuchi_fake_frame_count(), 1); /* the first frame; none after the quitting update */
}

TEST(the_start_up_command_runs_once_between_init_and_the_first_frame)
{
    TestApp a;

    reset(&a, MODE_NONE);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(run_with(&a, init_cmd), CHAKAI_OK);
    CT_CHECK_EQ(g_init_cmd_calls, 1);
    CT_CHECK_STR(kuchi_fake_log(),
                 "open alt init initcmd view present poll update unalt close free");
}

TEST(the_start_up_command_starts_out_as_none)
{
    TestApp a;

    reset(&a, MODE_NONE);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(run_with(&a, init_cmd), CHAKAI_OK);
    CT_CHECK(g_saw_none);
    CT_CHECK_EQ(kuchi_fake_poll_timeout_at(0), -1); /* "none" arms nothing: block for input */
}

TEST(a_null_start_up_command_is_exactly_chakai_run)
{
    TestApp a;
    TestApp b;
    char log_a[512];
    ChakaiProgram p;

    reset(&a, MODE_NONE);
    kuchi_fake_push_char('x');
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(run_with(&a, NULL), CHAKAI_OK);
    snprintf(log_a, sizeof log_a, "%s", kuchi_fake_log());

    reset(&b, MODE_NONE);
    kuchi_fake_push_char('x');
    kuchi_fake_push_char('q');
    p = app_program(&b);
    CT_CHECK_EQ(chakai_run(&p, NULL), CHAKAI_OK);
    CT_CHECK_STR(kuchi_fake_log(), log_a);
    CT_CHECK_EQ(a.nmsgs, b.nmsgs);
}

TEST(a_quit_from_the_start_up_command_ends_the_run_before_any_frame)
{
    TestApp a;

    reset(&a, MODE_QUIT);
    CT_CHECK_EQ(run_with(&a, init_cmd), CHAKAI_OK);
    CT_CHECK_EQ(a.view_calls, 0);
    CT_CHECK_EQ(a.update_calls, 0);
    CT_CHECK_EQ(kuchi_fake_frame_count(), 0);
    CT_CHECK_EQ(kuchi_fake_poll_count(), 0);
    CT_CHECK_EQ(a.free_calls, 1); /* the model is still released, after the terminal */
    CT_CHECK_STR(kuchi_fake_log(), "open alt init initcmd unalt close free");
}

TEST(a_batch_from_the_start_up_command_arms_every_tick_in_order)
{
    TestApp a;

    reset(&a, MODE_BATCH);
    a.on_msg = quit_on_third_tick;
    CT_CHECK_EQ(run_with(&a, init_cmd), CHAKAI_OK);
    CT_CHECK_EQ(a.nticks, 3);
    CT_CHECK_EQ(a.msgs[0].id, 1);
    CT_CHECK_EQ(a.msgs[1].id, 2);
    CT_CHECK_EQ(a.msgs[2].id, 3);
    CT_CHECK_EQ(a.msg_time[2], 30);
}

TEST(a_zero_ms_start_up_tick_is_delivered_before_waiting_for_input)
{
    TestApp a;

    reset(&a, MODE_TICK_ZERO);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(run_with(&a, init_cmd), CHAKAI_OK);
    CT_CHECK_EQ(a.nmsgs, 2);
    CT_CHECK_EQ(a.msgs[0].type, CHAKAI_MSG_TICK); /* the key was already waiting, the tick still goes first */
    CT_CHECK_EQ(a.msgs[1].type, CHAKAI_MSG_KEY);
}

TEST(a_cancel_for_a_tick_that_is_not_pending_is_harmless)
{
    TestApp a;

    reset(&a, MODE_CANCEL);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(run_with(&a, init_cmd), CHAKAI_OK);
    CT_CHECK_EQ(a.nmsgs, 1);
    CT_CHECK_EQ(kuchi_fake_poll_timeout_at(0), -1);
}

TEST(nothing_runs_when_the_program_is_invalid_or_the_terminal_does_not_open)
{
    TestApp a;
    ChakaiProgram p;

    reset(&a, MODE_TICK);
    CT_CHECK_EQ(chakai_run_with_init_cmd(NULL, init_cmd, NULL), CHAKAI_ERR_ARG);
    p = app_program(&a);
    p.update = NULL;
    CT_CHECK_EQ(chakai_run_with_init_cmd(&p, init_cmd, NULL), CHAKAI_ERR_ARG);
    CT_CHECK_EQ(g_init_cmd_calls, 0);

    reset(&a, MODE_TICK);
    kuchi_fake_fail_open(KUCHI_ERR_IO);
    CT_CHECK_EQ(run_with(&a, init_cmd), CHAKAI_ERR_TERM);
    CT_CHECK_EQ(g_init_cmd_calls, 0);
    CT_CHECK_EQ(a.init_calls, 0);
    CT_CHECK_EQ(a.free_calls, 0); /* the app still owns the model, as for chakai_run */
}

TEST(a_start_up_command_works_with_a_caller_owned_terminal)
{
    TestApp a;
    KuchiTerm *t = NULL;
    ChakaiProgram p;

    reset(&a, MODE_TICK);
    a.on_msg = quit_on_tick;
    CT_CHECK_EQ(kuchi_open(&t), KUCHI_OK);
    p = app_program(&a);
    CT_CHECK_EQ(chakai_run_with_init_cmd(&p, init_cmd, t), CHAKAI_OK);
    CT_CHECK(kuchi_fake_is_open()); /* the caller closes it */
    CT_CHECK_EQ(a.nticks, 1);
    kuchi_close(t);
}

int main(int argc, char **argv)
{
    static const ct_case cases[] = {
        CT_CASE(a_tick_from_the_start_up_command_fires_without_any_input),
        CT_CASE(the_start_up_command_runs_once_between_init_and_the_first_frame),
        CT_CASE(the_start_up_command_starts_out_as_none),
        CT_CASE(a_null_start_up_command_is_exactly_chakai_run),
        CT_CASE(a_quit_from_the_start_up_command_ends_the_run_before_any_frame),
        CT_CASE(a_batch_from_the_start_up_command_arms_every_tick_in_order),
        CT_CASE(a_zero_ms_start_up_tick_is_delivered_before_waiting_for_input),
        CT_CASE(a_cancel_for_a_tick_that_is_not_pending_is_harmless),
        CT_CASE(nothing_runs_when_the_program_is_invalid_or_the_terminal_does_not_open),
        CT_CASE(a_start_up_command_works_with_a_caller_owned_terminal),
    };
    return ct_main("test_init_cmd", cases, sizeof cases / sizeof cases[0], argc, argv);
}
