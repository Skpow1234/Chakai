/*
 * Feature (M2): the update-only mutation rule, checked on the pure paths of the loop:
 * update(model, msg, &cmd) is the only code that changes the model, view only reads it, and
 * what update returns is plain data the runtime executes afterwards. Everything here runs
 * against kuchi_fake (virtual time, no terminal).
 */
#include "test_app.h"

/* ---- a model with a content hash, so "view did not touch it" can be checked ---- */

typedef struct {
    /* app state: only update() writes these */
    int   counter;
    char  name[16];
    long  history[8];
    int   hist_len;
    /* test bookkeeping (not app state; written through an explicit cast, like test_app.h) */
    unsigned long hash_after_update;
    int   views_with_changed_model;
    int   updates;
    int   not_none_on_entry;
    int   ticks_armed;
} PureModel;

static unsigned long hash_state(const PureModel *m)
{
    unsigned long h = 5381;
    size_t i;

    h = h * 33 + (unsigned long)m->counter;
    for (i = 0; i < sizeof m->name; i++) {
        h = h * 33 + (unsigned char)m->name[i];
    }
    for (i = 0; i < 8; i++) {
        h = h * 33 + (unsigned long)m->history[i];
    }
    return h * 33 + (unsigned long)m->hist_len;
}

static void pure_update(void *model, const ChakaiMsg *msg, ChakaiCmd *out)
{
    PureModel *m = (PureModel *)model;

    m->updates++;
    if (out->type != CHAKAI_CMD_NONE) {
        m->not_none_on_entry++;
    }
    if (msg->type == CHAKAI_MSG_KEY && msg->key == KUCHI_KEY_CHAR) {
        m->counter++;
        if (m->hist_len < 8) {
            m->history[m->hist_len++] = (long)msg->codepoint;
        }
        m->name[0] = (char)msg->codepoint;
        if (msg->codepoint == 'q') {
            chakai_cmd_quit(out);
        } else if (msg->codepoint == 't') {
            m->ticks_armed++;
            chakai_cmd_tick(out, 4, 10); /* the command is plain data returned to the runtime */
        } else if (msg->codepoint == 'w') {
            chakai_cmd_tick(out, 4, 10); /* written twice: only the last one counts */
            chakai_cmd_quit(out);
        }
    }
    m->hash_after_update = hash_state(m);
}

static void pure_view(const void *model, ChakaiView *out)
{
    const PureModel *m = (const PureModel *)model; /* const: the compiler rejects writes through it */
    char text[32];

    if (m->updates != 0 && hash_state(m) != m->hash_after_update) {
        ((PureModel *)model)->views_with_changed_model++;
    }
    snprintf(text, sizeof text, "n=%d h=%d", m->counter, m->hist_len);
    chakai_view_puts(out, text);
}

static int run_pure(PureModel *m)
{
    ChakaiProgram p;

    p.model = m;
    p.init = NULL;
    p.update = pure_update;
    p.view = pure_view;
    p.free_model = NULL;
    return chakai_run(&p, NULL);
}

static void clear_all(PureModel *m)
{
    memset(m, 0, sizeof *m);
    kuchi_fake_reset();
}

/* a stateless program: the model pointer is NULL and update quits on any key */
static int g_null_model_updates;
static void null_update(void *model, const ChakaiMsg *msg, ChakaiCmd *out)
{
    if (model == NULL) {
        g_null_model_updates++;
    }
    if (msg->type == CHAKAI_MSG_KEY) {
        chakai_cmd_quit(out);
    }
}

static void null_view(const void *model, ChakaiView *out)
{
    chakai_view_puts(out, model == NULL ? "null model" : "model?");
}

TEST(a_conforming_view_leaves_the_model_exactly_as_update_left_it)
{
    PureModel m;
    int i;

    clear_all(&m);
    for (i = 0; i < 10; i++) {
        kuchi_fake_push_char((uint32_t)('a' + i));
    }
    kuchi_fake_push_resize(90, 30);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(run_pure(&m), CHAKAI_OK);
    CT_CHECK_EQ(m.updates, 12);
    CT_CHECK_EQ(m.views_with_changed_model, 0);
    CT_CHECK_EQ(m.counter, 11); /* the resize changed nothing: only update decides what a message means */
}

TEST(every_update_starts_from_a_none_command_even_after_a_command_was_returned)
{
    PureModel m;

    clear_all(&m);
    kuchi_fake_push_char('t'); /* update 1 returns a tick */
    kuchi_fake_push_char('x'); /* update 2 must see "none" again, not the tick */
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(run_pure(&m), CHAKAI_OK);
    CT_CHECK_EQ(m.updates, 3);
    CT_CHECK_EQ(m.not_none_on_entry, 0);
}

TEST(the_returned_command_is_data_executed_after_update_returns)
{
    PureModel m;

    clear_all(&m);
    kuchi_fake_push_char('t');
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(run_pure(&m), CHAKAI_OK);
    /* poll 0 is the wait for 't' (no tick yet: block). The tick armed by update 1 makes the next
       wait finite, bounded by its 10 ms. */
    CT_CHECK_EQ(kuchi_fake_poll_timeout_at(0), -1);
    CT_CHECK(kuchi_fake_poll_timeout_at(1) >= 0);
    CT_CHECK(kuchi_fake_poll_timeout_at(1) <= 10);
    CT_CHECK_EQ(m.ticks_armed, 1);
}

TEST(the_same_script_gives_the_same_model_and_frames_every_time)
{
    PureModel a;
    PureModel b;
    size_t n;
    size_t i;
    char first[16][32];

    clear_all(&a);
    kuchi_fake_push_char('t');
    kuchi_fake_push_char('u');
    kuchi_fake_push_resize(100, 40);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(run_pure(&a), CHAKAI_OK);
    n = kuchi_fake_frame_count();
    CT_CHECK(n >= 4 && n <= 16);
    for (i = 0; i < n && i < 16; i++) {
        snprintf(first[i], sizeof first[i], "%s", kuchi_fake_frame(i));
    }

    clear_all(&b);
    kuchi_fake_push_char('t');
    kuchi_fake_push_char('u');
    kuchi_fake_push_resize(100, 40);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(run_pure(&b), CHAKAI_OK);
    CT_CHECK_EQ(kuchi_fake_frame_count(), n);
    for (i = 0; i < n && i < 16; i++) {
        CT_CHECK_STR(kuchi_fake_frame(i), first[i]);
    }
    CT_CHECK_EQ(a.hash_after_update, b.hash_after_update);
    CT_CHECK_EQ(a.counter, b.counter);
}

TEST(a_stateless_program_with_a_null_model_works)
{
    ChakaiProgram p;

    kuchi_fake_reset();
    g_null_model_updates = 0;
    p.model = NULL;
    p.init = NULL;
    p.update = null_update;
    p.view = null_view;
    p.free_model = NULL;
    kuchi_fake_push_resize(70, 20); /* a message that does not quit */
    kuchi_fake_push_char('k');
    CT_CHECK_EQ(chakai_run(&p, NULL), CHAKAI_OK);
    CT_CHECK_EQ(g_null_model_updates, 2);
    CT_CHECK_STR(kuchi_fake_frame(0), "null model");
}

TEST(a_command_written_twice_keeps_only_the_last_one)
{
    PureModel m;

    clear_all(&m);
    kuchi_fake_push_char('w'); /* tick, then quit: the quit wins and no tick stays pending */
    CT_CHECK_EQ(run_pure(&m), CHAKAI_OK);
    CT_CHECK_EQ(m.updates, 1);
    CT_CHECK_EQ(kuchi_fake_frame_count(), 1); /* only the first frame: no frame after the quit */
    CT_CHECK_EQ(kuchi_fake_poll_count(), 1);
}

TEST(timeouts_and_unforwarded_events_never_reach_update_or_view)
{
    PureModel m;
    KuchiEvent none;

    clear_all(&m);
    memset(&none, 0, sizeof none);
    none.type = KUCHI_EVENT_NONE;
    kuchi_fake_push_timeout();
    kuchi_fake_push_early_wake();
    kuchi_fake_push_event(&none);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(run_pure(&m), CHAKAI_OK);
    CT_CHECK_EQ(m.updates, 1);
    CT_CHECK_EQ(kuchi_fake_frame_count(), 1);
    CT_CHECK_EQ(m.counter, 1);
}

int main(int argc, char **argv)
{
    static const ct_case cases[] = {
        CT_CASE(a_conforming_view_leaves_the_model_exactly_as_update_left_it),
        CT_CASE(every_update_starts_from_a_none_command_even_after_a_command_was_returned),
        CT_CASE(the_returned_command_is_data_executed_after_update_returns),
        CT_CASE(the_same_script_gives_the_same_model_and_frames_every_time),
        CT_CASE(a_stateless_program_with_a_null_model_works),
        CT_CASE(a_command_written_twice_keeps_only_the_last_one),
        CT_CASE(timeouts_and_unforwarded_events_never_reach_update_or_view),
    };
    return ct_main("test_update_pure", cases, sizeof cases / sizeof cases[0], argc, argv);
}
