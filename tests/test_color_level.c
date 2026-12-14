/*
 * Feature: the Kuchi -> Irodori color level mapping that Chakai owns
 * (chakai_color_level_to_irodori and chakai_view_color_level).
 */
#include "test_app.h"

#include "chakai_internal.h"  /* ChakaiView, chakai_view_init (internal) */

/* The level the view saw while it was building the frame. */
static irodori_color_level g_seen;
static void remember_level_view(const void *model, ChakaiView *out)
{
    (void)model;
    g_seen = chakai_view_color_level(out);
    chakai_view_puts(out, "x");
}

static void quit_on_any_key(void *model, const ChakaiMsg *msg, ChakaiCmd *out)
{
    (void)model;
    (void)msg;
    chakai_cmd_quit(out);
}

static irodori_color_level level_seen_by_a_view_at(KuchiColorLevel lvl)
{
    ChakaiProgram p = {NULL, NULL, quit_on_any_key, remember_level_view, NULL};

    kuchi_fake_reset();
    kuchi_fake_set_color_level(lvl);
    kuchi_fake_push_char('q');
    g_seen = (irodori_color_level)-1;
    (void)chakai_run(&p, NULL);
    return g_seen;
}

TEST(each_kuchi_level_maps_to_the_matching_irodori_level)
{
    CT_CHECK_EQ(chakai_color_level_to_irodori(KUCHI_COLOR_NONE), IRODORI_COLOR_NONE);
    CT_CHECK_EQ(chakai_color_level_to_irodori(KUCHI_COLOR_16), IRODORI_COLOR_16);
    CT_CHECK_EQ(chakai_color_level_to_irodori(KUCHI_COLOR_256), IRODORI_COLOR_256);
    CT_CHECK_EQ(chakai_color_level_to_irodori(KUCHI_COLOR_TRUE), IRODORI_COLOR_TRUE);
}

TEST(the_mapping_keeps_the_order_of_the_levels)
{
    CT_CHECK(chakai_color_level_to_irodori(KUCHI_COLOR_NONE) <
             chakai_color_level_to_irodori(KUCHI_COLOR_16));
    CT_CHECK(chakai_color_level_to_irodori(KUCHI_COLOR_16) <
             chakai_color_level_to_irodori(KUCHI_COLOR_256));
    CT_CHECK(chakai_color_level_to_irodori(KUCHI_COLOR_256) <
             chakai_color_level_to_irodori(KUCHI_COLOR_TRUE));
}

TEST(an_unknown_kuchi_level_maps_to_no_color)
{
    CT_CHECK_EQ(chakai_color_level_to_irodori((KuchiColorLevel)99), IRODORI_COLOR_NONE);
    CT_CHECK_EQ(chakai_color_level_to_irodori((KuchiColorLevel)-1), IRODORI_COLOR_NONE);
    CT_CHECK_EQ(chakai_color_level_to_irodori((KuchiColorLevel)KUCHI_COLOR_TRUE + 1), IRODORI_COLOR_NONE);
}

TEST(the_mapped_level_is_accepted_by_irodori_render)
{
    char buf[64];
    KuchiColorLevel l;

    for (l = KUCHI_COLOR_NONE; l <= KUCHI_COLOR_TRUE; l = (KuchiColorLevel)(l + 1)) {
        CT_CHECK(irodori_render(buf, sizeof buf, "hi", irodori_style_plain(),
                                chakai_color_level_to_irodori(l)) >= 0);
    }
    CT_CHECK(irodori_render(buf, sizeof buf, "hi", irodori_style_plain(),
                            chakai_color_level_to_irodori((KuchiColorLevel)42)) >= 0);
}

TEST(a_view_reports_the_level_of_its_terminal)
{
    CT_CHECK_EQ(level_seen_by_a_view_at(KUCHI_COLOR_NONE), IRODORI_COLOR_NONE);
    CT_CHECK_EQ(level_seen_by_a_view_at(KUCHI_COLOR_16), IRODORI_COLOR_16);
    CT_CHECK_EQ(level_seen_by_a_view_at(KUCHI_COLOR_256), IRODORI_COLOR_256);
    CT_CHECK_EQ(level_seen_by_a_view_at(KUCHI_COLOR_TRUE), IRODORI_COLOR_TRUE);
}

TEST(a_null_view_has_no_color)
{
    CT_CHECK_EQ(chakai_view_color_level(NULL), IRODORI_COLOR_NONE);
}

TEST(a_view_without_a_terminal_has_no_color)
{
    ChakaiView v;

    chakai_view_init(&v, NULL);
    CT_CHECK_EQ(chakai_view_color_level(&v), IRODORI_COLOR_NONE);
    chakai_view_release(&v);
}

static irodori_color_level g_levels[8];
static int g_nlevels;
static void record_levels_view(const void *model, ChakaiView *out)
{
    (void)model;
    if (g_nlevels < 8) {
        g_levels[g_nlevels++] = chakai_view_color_level(out);
    }
    chakai_view_puts(out, "x");
}

static void raise_level_update(void *model, const ChakaiMsg *msg, ChakaiCmd *out)
{
    (void)model;
    if (msg->codepoint == 'q') {
        chakai_cmd_quit(out);
    } else {
        kuchi_fake_set_color_level(KUCHI_COLOR_TRUE); /* the terminal's capability changes */
    }
}

TEST(the_level_is_read_again_for_every_frame)
{
    ChakaiProgram p = {NULL, NULL, raise_level_update, record_levels_view, NULL};

    kuchi_fake_reset();
    kuchi_fake_set_color_level(KUCHI_COLOR_16);
    kuchi_fake_push_char('x');
    kuchi_fake_push_char('q');
    g_nlevels = 0;
    CT_CHECK_EQ(chakai_run(&p, NULL), CHAKAI_OK);
    CT_CHECK_EQ(g_nlevels, 2); /* the first frame, and the one after 'x' */
    CT_CHECK_EQ(g_levels[0], IRODORI_COLOR_16);
    CT_CHECK_EQ(g_levels[1], IRODORI_COLOR_TRUE);
}
int main(int argc, char **argv)
{
    static const ct_case cases[] = {
        CT_CASE(each_kuchi_level_maps_to_the_matching_irodori_level),
        CT_CASE(the_mapping_keeps_the_order_of_the_levels),
        CT_CASE(an_unknown_kuchi_level_maps_to_no_color),
        CT_CASE(the_mapped_level_is_accepted_by_irodori_render),
        CT_CASE(a_view_reports_the_level_of_its_terminal),
        CT_CASE(a_null_view_has_no_color),
        CT_CASE(a_view_without_a_terminal_has_no_color),
        CT_CASE(the_level_is_read_again_for_every_frame),
    };
    return ct_main("test_color_level", cases, sizeof cases / sizeof cases[0], argc, argv);
}
