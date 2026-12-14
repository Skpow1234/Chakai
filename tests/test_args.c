/* Feature: validating the program definition passed to chakai_run. */
#include "test_app.h"

static void nop_update(void *model, const ChakaiMsg *msg, ChakaiCmd *out)
{
    (void)model;
    (void)msg;
    chakai_cmd_quit(out);
}

static void nop_view(const void *model, ChakaiView *out)
{
    (void)model;
    (void)chakai_view_puts(out, "x");
}

static const void *g_seen_view_model = (const void *)1;
static void *g_seen_update_model = (void *)1;

static void spy_update(void *model, const ChakaiMsg *msg, ChakaiCmd *out)
{
    g_seen_update_model = model;
    nop_update(model, msg, out);
}

static void spy_view(const void *model, ChakaiView *out)
{
    g_seen_view_model = model;
    nop_view(model, out);
}

TEST(null_program_is_rejected_without_touching_the_terminal)
{
    kuchi_fake_reset();
    CT_CHECK_EQ(chakai_run(NULL, NULL), CHAKAI_ERR_ARG);
    CT_CHECK_EQ(kuchi_fake_open_count(), 0);
    CT_CHECK_EQ(kuchi_fake_enter_alt_count(), 0);
    CT_CHECK_STR(kuchi_fake_log(), "");
}

TEST(missing_update_is_rejected)
{
    TestApp a;
    ChakaiProgram p;

    app_reset(&a);
    p = app_program(&a);
    p.update = NULL;
    CT_CHECK_EQ(chakai_run(&p, NULL), CHAKAI_ERR_ARG);
    CT_CHECK_EQ(kuchi_fake_open_count(), 0);
    CT_CHECK_EQ(a.init_calls, 0);
}

TEST(missing_view_is_rejected)
{
    TestApp a;
    ChakaiProgram p;

    app_reset(&a);
    p = app_program(&a);
    p.view = NULL;
    CT_CHECK_EQ(chakai_run(&p, NULL), CHAKAI_ERR_ARG);
    CT_CHECK_EQ(kuchi_fake_open_count(), 0);
}

TEST(rejected_program_keeps_model_ownership)
{
    TestApp a;
    ChakaiProgram p;

    app_reset(&a);
    p = app_program(&a);
    p.view = NULL;
    CT_CHECK_EQ(chakai_run(&p, NULL), CHAKAI_ERR_ARG);
    CT_CHECK_EQ(a.free_calls, 0); /* neither init nor free_model ran */
    CT_CHECK_EQ(a.init_calls, 0);
}

TEST(init_and_free_model_are_optional)
{
    TestApp a;
    ChakaiProgram p;

    app_reset(&a);
    p = app_program(&a);
    p.init = NULL;
    p.free_model = NULL;
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(chakai_run(&p, NULL), CHAKAI_OK);
    CT_CHECK_EQ(a.init_calls, 0);
    CT_CHECK_EQ(a.free_calls, 0);
    CT_CHECK_EQ(a.update_calls, 1);
}

TEST(null_model_is_passed_through_to_the_callbacks)
{
    ChakaiProgram p;

    kuchi_fake_reset();
    memset(&p, 0, sizeof p);
    p.update = spy_update;
    p.view = spy_view;
    kuchi_fake_push_char('x');
    CT_CHECK_EQ(chakai_run(&p, NULL), CHAKAI_OK);
    CT_CHECK(g_seen_update_model == NULL);
    CT_CHECK(g_seen_view_model == NULL);
}

TEST(valid_run_after_a_rejected_one_still_works)
{
    TestApp a;
    ChakaiProgram bad;

    app_reset(&a);
    bad = app_program(&a);
    bad.update = NULL;
    CT_CHECK_EQ(chakai_run(&bad, NULL), CHAKAI_ERR_ARG);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(kuchi_fake_open_count(), 1);
}

int main(int argc, char **argv)
{
    static const ct_case cases[] = {
        CT_CASE(null_program_is_rejected_without_touching_the_terminal),
        CT_CASE(missing_update_is_rejected),
        CT_CASE(missing_view_is_rejected),
        CT_CASE(rejected_program_keeps_model_ownership),
        CT_CASE(init_and_free_model_are_optional),
        CT_CASE(null_model_is_passed_through_to_the_callbacks),
        CT_CASE(valid_run_after_a_rejected_one_still_works),
    };
    return ct_main("test_args", cases, sizeof cases / sizeof cases[0], argc, argv);
}
