/*
 * Feature: batch commands (chakai_cmd_batch and their execution by the runtime):
 * several commands returned from one update, run in order. Time is virtual.
 */
#include "test_app.h"

#include <limits.h>

/* ---- hooks ---- */

/* 'a': batch [tick 1 @100, tick 2 @50].  'b': batch [tick 1 @100, cancel 1].
   'c': batch [cancel 1, tick 1 @100].    'd': batch [tick 1 @100, tick 1 @10]. */
static void batch_by_key(TestApp *app, const ChakaiMsg *msg, ChakaiCmd *out)
{
    ChakaiCmd c[2];

    (void)app;
    if (msg->type != CHAKAI_MSG_KEY) {
        return;
    }
    switch (msg->codepoint) {
    case 'a':
        chakai_cmd_tick(&c[0], 1, 100);
        chakai_cmd_tick(&c[1], 2, 50);
        break;
    case 'b':
        chakai_cmd_tick(&c[0], 1, 100);
        chakai_cmd_tick_cancel(&c[1], 1);
        break;
    case 'c':
        chakai_cmd_tick_cancel(&c[0], 1);
        chakai_cmd_tick(&c[1], 1, 100);
        break;
    case 'd':
        chakai_cmd_tick(&c[0], 1, 100);
        chakai_cmd_tick(&c[1], 1, 10);
        break;
    case 'e': /* arm a tick that is due at once, then quit in the same batch */
        chakai_cmd_tick(&c[0], 1, 0);
        chakai_cmd_quit(&c[1]);
        break;
    default:
        return;
    }
    CT_CHECK_EQ(chakai_cmd_batch(out, c, 2), CHAKAI_OK);
}

static ChakaiCmd g_handmade; /* returned as is by handmade_cmd */
static void handmade_cmd(TestApp *app, const ChakaiMsg *msg, ChakaiCmd *out)
{
    (void)app;
    if (msg->type == CHAKAI_MSG_KEY && msg->codepoint == 'x') {
        *out = g_handmade;
    }
}

/* ---- running a batch ---- */

TEST(a_batch_arms_all_its_ticks)
{
    TestApp a;

    app_reset(&a);
    a.on_msg = batch_by_key;
    kuchi_fake_push_char('a');
    kuchi_fake_at(500);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.nticks, 2);
    CT_CHECK_EQ(a.msgs[1].id, 2); /* the 50 ms one first */
    CT_CHECK_EQ(a.msgs[2].id, 1);
    CT_CHECK_EQ(a.msg_time[1], 50);
    CT_CHECK_EQ(a.msg_time[2], 100);
}

TEST(a_batch_runs_its_items_in_order_tick_then_cancel)
{
    TestApp a;

    app_reset(&a);
    a.on_msg = batch_by_key;
    kuchi_fake_push_char('b');
    kuchi_fake_at(500);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.nticks, 0); /* armed, then cancelled */
}

TEST(a_batch_runs_its_items_in_order_cancel_then_tick)
{
    TestApp a;

    app_reset(&a);
    a.on_msg = batch_by_key;
    kuchi_fake_push_char('c');
    kuchi_fake_at(500);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.nticks, 1); /* the cancel found nothing, then the tick was armed */
    CT_CHECK_EQ(a.msg_time[1], 100);
}

TEST(the_same_tick_id_twice_in_a_batch_keeps_the_last_one)
{
    TestApp a;

    app_reset(&a);
    a.on_msg = batch_by_key;
    kuchi_fake_push_char('d');
    kuchi_fake_at(500);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.nticks, 1);
    CT_CHECK_EQ(a.msg_time[1], 10);
}

TEST(a_batch_with_quit_quits_and_pending_ticks_are_dropped)
{
    TestApp a;

    app_reset(&a);
    a.on_msg = batch_by_key;
    kuchi_fake_push_char('e');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.nticks, 0); /* the 0 ms tick never gets delivered */
    CT_CHECK_EQ(a.update_calls, 1);
    CT_CHECK_EQ(kuchi_fake_frame_count(), 1); /* no frame after the quitting update */
    CT_CHECK_EQ(a.free_calls, 1);
    CT_CHECK_EQ(kuchi_fake_close_count(), 1);
}

TEST(one_batch_per_update_can_be_repeated_every_time)
{
    TestApp a;
    int i;

    app_reset(&a);
    a.on_msg = batch_by_key;
    for (i = 0; i < 5; i++) {
        kuchi_fake_at(i * 1000);
        kuchi_fake_push_char('a'); /* each batch is fully handled (100 ms) before the next key */
    }
    kuchi_fake_at(5000);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.nticks, 10);
}

/* ---- the constructor ---- */

TEST(the_batch_constructor_keeps_the_order_of_its_items)
{
    ChakaiCmd in[3];
    ChakaiCmd out;

    chakai_cmd_tick(&in[0], 1, 10);
    chakai_cmd_tick_cancel(&in[1], 2);
    chakai_cmd_quit(&in[2]);
    CT_CHECK_EQ(chakai_cmd_batch(&out, in, 3), CHAKAI_OK);
    CT_CHECK_EQ(out.type, CHAKAI_CMD_BATCH);
    CT_CHECK_EQ(out.batch.count, 3);
    CT_CHECK_EQ(out.batch.items[0].type, CHAKAI_CMD_TICK);
    CT_CHECK_EQ(out.batch.items[0].id, 1);
    CT_CHECK_EQ(out.batch.items[0].after_ms, 10);
    CT_CHECK_EQ(out.batch.items[1].type, CHAKAI_CMD_TICK_CANCEL);
    CT_CHECK_EQ(out.batch.items[1].id, 2);
    CT_CHECK_EQ(out.batch.items[2].type, CHAKAI_CMD_QUIT);
}

TEST(an_empty_batch_or_a_batch_of_nones_is_none)
{
    ChakaiCmd none[2] = {{CHAKAI_CMD_NONE}, {CHAKAI_CMD_NONE}};
    ChakaiCmd out;

    chakai_cmd_quit(&out);
    CT_CHECK_EQ(chakai_cmd_batch(&out, NULL, 0), CHAKAI_OK); /* NULL is fine for n == 0 */
    CT_CHECK_EQ(out.type, CHAKAI_CMD_NONE);
    chakai_cmd_quit(&out);
    CT_CHECK_EQ(chakai_cmd_batch(&out, none, 2), CHAKAI_OK);
    CT_CHECK_EQ(out.type, CHAKAI_CMD_NONE);
    CT_CHECK_EQ(out.batch.count, 0);
}

TEST(none_entries_are_dropped_from_a_batch)
{
    ChakaiCmd in[3];
    ChakaiCmd out;

    chakai_cmd_none(&in[0]);
    chakai_cmd_tick(&in[1], 4, 4);
    chakai_cmd_none(&in[2]);
    CT_CHECK_EQ(chakai_cmd_batch(&out, in, 3), CHAKAI_OK);
    CT_CHECK_EQ(out.batch.count, 1);
    CT_CHECK_EQ(out.batch.items[0].id, 4);
}

TEST(nested_batches_are_flattened)
{
    ChakaiCmd inner_in[2];
    ChakaiCmd inner;
    ChakaiCmd outer_in[2];
    ChakaiCmd outer;

    chakai_cmd_tick(&inner_in[0], 1, 1);
    chakai_cmd_tick(&inner_in[1], 2, 2);
    CT_CHECK_EQ(chakai_cmd_batch(&inner, inner_in, 2), CHAKAI_OK);
    outer_in[0] = inner;
    chakai_cmd_quit(&outer_in[1]);
    CT_CHECK_EQ(chakai_cmd_batch(&outer, outer_in, 2), CHAKAI_OK);
    CT_CHECK_EQ(outer.batch.count, 3);
    CT_CHECK_EQ(outer.batch.items[0].id, 1);
    CT_CHECK_EQ(outer.batch.items[1].id, 2);
    CT_CHECK_EQ(outer.batch.items[2].type, CHAKAI_CMD_QUIT);
}

TEST(the_output_may_be_one_of_the_inputs)
{
    ChakaiCmd in[2];

    chakai_cmd_tick(&in[0], 1, 5);
    chakai_cmd_tick(&in[1], 2, 6);
    CT_CHECK_EQ(chakai_cmd_batch(&in[0], in, 2), CHAKAI_OK); /* in[0] = batch(in[0], in[1]) */
    CT_CHECK_EQ(in[0].type, CHAKAI_CMD_BATCH);
    CT_CHECK_EQ(in[0].batch.count, 2);
    CT_CHECK_EQ(in[0].batch.items[0].id, 1);
    CT_CHECK_EQ(in[0].batch.items[1].id, 2);
}

TEST(exactly_the_maximum_number_of_items_fits_one_more_does_not)
{
    ChakaiCmd in[CHAKAI_CMD_BATCH_MAX + 1];
    ChakaiCmd out;
    int i;

    for (i = 0; i <= CHAKAI_CMD_BATCH_MAX; i++) {
        chakai_cmd_tick(&in[i], i, 10);
    }
    CT_CHECK_EQ(chakai_cmd_batch(&out, in, CHAKAI_CMD_BATCH_MAX), CHAKAI_OK);
    CT_CHECK_EQ(out.batch.count, CHAKAI_CMD_BATCH_MAX);
    CT_CHECK_EQ(chakai_cmd_batch(&out, in, CHAKAI_CMD_BATCH_MAX + 1), CHAKAI_ERR_FULL);
    CT_CHECK_EQ(out.type, CHAKAI_CMD_NONE); /* an error leaves "none" */
}

TEST(batch_rejects_bad_arguments)
{
    ChakaiCmd in[1];
    ChakaiCmd out;
    ChakaiCmd bad;

    chakai_cmd_quit(&in[0]);
    CT_CHECK_EQ(chakai_cmd_batch(NULL, in, 1), CHAKAI_ERR_ARG);
    chakai_cmd_quit(&out);
    CT_CHECK_EQ(chakai_cmd_batch(&out, NULL, 1), CHAKAI_ERR_ARG);
    CT_CHECK_EQ(out.type, CHAKAI_CMD_NONE);
    memset(&bad, 0, sizeof bad);
    bad.type = CHAKAI_CMD_BATCH;
    bad.batch.count = CHAKAI_CMD_BATCH_MAX + 1; /* hand-made, corrupt */
    CT_CHECK_EQ(chakai_cmd_batch(&out, &bad, 1), CHAKAI_ERR_ARG);
    bad.batch.count = -1;
    CT_CHECK_EQ(chakai_cmd_batch(&out, &bad, 1), CHAKAI_ERR_ARG);
    CT_CHECK_EQ(out.type, CHAKAI_CMD_NONE);
}

TEST(a_batch_of_batches_that_overflows_is_a_full_error)
{
    ChakaiCmd one[CHAKAI_CMD_BATCH_MAX];
    ChakaiCmd full;
    ChakaiCmd two[2];
    ChakaiCmd out;
    int i;

    for (i = 0; i < CHAKAI_CMD_BATCH_MAX; i++) {
        chakai_cmd_tick(&one[i], i, 1);
    }
    CT_CHECK_EQ(chakai_cmd_batch(&full, one, CHAKAI_CMD_BATCH_MAX), CHAKAI_OK);
    two[0] = full;
    chakai_cmd_quit(&two[1]);
    CT_CHECK_EQ(chakai_cmd_batch(&out, two, 2), CHAKAI_ERR_FULL);
}

/* ---- what the runtime does with commands it cannot trust ---- */

TEST(a_malformed_batch_from_update_is_ignored)
{
    TestApp a;

    app_reset(&a);
    a.on_msg = handmade_cmd;
    memset(&g_handmade, 0, sizeof g_handmade);
    g_handmade.type = CHAKAI_CMD_BATCH;
    g_handmade.batch.count = INT_MAX;
    kuchi_fake_push_char('x');
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.update_calls, 2);
    CT_CHECK_EQ(a.nticks, 0);
}

TEST(an_unknown_command_type_from_update_is_treated_as_none)
{
    TestApp a;

    app_reset(&a);
    a.on_msg = handmade_cmd;
    memset(&g_handmade, 0, sizeof g_handmade);
    g_handmade.type = (ChakaiCmdType)12345;
    kuchi_fake_push_char('x');
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.update_calls, 2);
    CT_CHECK_EQ(kuchi_fake_frame_count(), 2);
}

TEST(a_handmade_tick_with_a_negative_delay_is_ignored)
{
    TestApp a;

    app_reset(&a);
    a.on_msg = handmade_cmd;
    memset(&g_handmade, 0, sizeof g_handmade);
    g_handmade.type = CHAKAI_CMD_TICK;
    g_handmade.tick.id = 1;
    g_handmade.tick.after_ms = -5;
    kuchi_fake_push_char('x');
    kuchi_fake_at(100);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.nticks, 0);
}

int main(int argc, char **argv)
{
    static const ct_case cases[] = {
        CT_CASE(a_batch_arms_all_its_ticks),
        CT_CASE(a_batch_runs_its_items_in_order_tick_then_cancel),
        CT_CASE(a_batch_runs_its_items_in_order_cancel_then_tick),
        CT_CASE(the_same_tick_id_twice_in_a_batch_keeps_the_last_one),
        CT_CASE(a_batch_with_quit_quits_and_pending_ticks_are_dropped),
        CT_CASE(one_batch_per_update_can_be_repeated_every_time),
        CT_CASE(the_batch_constructor_keeps_the_order_of_its_items),
        CT_CASE(an_empty_batch_or_a_batch_of_nones_is_none),
        CT_CASE(none_entries_are_dropped_from_a_batch),
        CT_CASE(nested_batches_are_flattened),
        CT_CASE(the_output_may_be_one_of_the_inputs),
        CT_CASE(exactly_the_maximum_number_of_items_fits_one_more_does_not),
        CT_CASE(batch_rejects_bad_arguments),
        CT_CASE(a_batch_of_batches_that_overflows_is_a_full_error),
        CT_CASE(a_malformed_batch_from_update_is_ignored),
        CT_CASE(an_unknown_command_type_from_update_is_treated_as_none),
        CT_CASE(a_handmade_tick_with_a_negative_delay_is_ignored),
    };
    return ct_main("test_batch", cases, sizeof cases / sizeof cases[0], argc, argv);
}
