/*
 * Feature: styled text in a view (chakai_view_append_styled): Irodori rendering at the
 * terminal's color level, appended to the frame like chakai_view_append.
 */
#include "test_app.h"

#include "chakai_internal.h"  /* ChakaiView, chakai_view_init (internal) */

#include <stdlib.h>

#define ESC "\x1b"

static IrodoriStyle bold(void)
{
    return irodori_style_with_attrs(irodori_style_plain(), IRODORI_ATTR_BOLD);
}

/* A view over the fake terminal at a given color level, for direct calls. */
static ChakaiView g_view;
static KuchiTerm *g_term;

static void open_view(KuchiColorLevel lvl)
{
    kuchi_fake_reset();
    kuchi_fake_set_color_level(lvl);
    g_term = NULL;
    CT_CHECK_EQ(kuchi_open(&g_term), KUCHI_OK);
    chakai_view_init(&g_view, g_term);
}

static void close_view(void)
{
    chakai_view_release(&g_view);
    kuchi_close(g_term);
}

TEST(styled_text_is_wrapped_in_sgr_sequences)
{
    open_view(KUCHI_COLOR_TRUE);
    CT_CHECK_EQ(chakai_view_append_styled(&g_view, "hi", bold()), CHAKAI_OK);
    CT_CHECK_STR(g_view.data, ESC "[1mhi" ESC "[0m");
    CT_CHECK_EQ(g_view.len, strlen(ESC "[1mhi" ESC "[0m"));
    close_view();
}

TEST(a_plain_style_adds_no_escape_sequences)
{
    open_view(KUCHI_COLOR_TRUE);
    CT_CHECK_EQ(chakai_view_append_styled(&g_view, "plain", irodori_style_plain()), CHAKAI_OK);
    CT_CHECK_STR(g_view.data, "plain");
    close_view();
}

TEST(a_terminal_without_color_gets_the_bare_text)
{
    open_view(KUCHI_COLOR_NONE);
    CT_CHECK_EQ(chakai_view_append_styled(&g_view, "hi", bold()), CHAKAI_OK);
    CT_CHECK_STR(g_view.data, "hi");
    close_view();
}

TEST(colors_follow_the_terminal_level)
{
    IrodoriStyle idx = irodori_style_with_fg(irodori_style_plain(), irodori_color_indexed(200));
    IrodoriStyle red = irodori_style_with_fg(irodori_style_plain(), irodori_color_indexed(9));
    IrodoriStyle rgb = irodori_style_with_fg(irodori_style_plain(), irodori_color_rgb(1, 2, 3));

    open_view(KUCHI_COLOR_256);
    chakai_view_append_styled(&g_view, "a", idx);
    CT_CHECK_STR(g_view.data, ESC "[38;5;200ma" ESC "[0m");
    close_view();

    open_view(KUCHI_COLOR_16);
    chakai_view_append_styled(&g_view, "b", red);
    CT_CHECK_STR(g_view.data, ESC "[91mb" ESC "[0m"); /* bright red is a 16-color code */
    close_view();

    open_view(KUCHI_COLOR_TRUE);
    chakai_view_append_styled(&g_view, "c", rgb);
    CT_CHECK_STR(g_view.data, ESC "[38;2;1;2;3mc" ESC "[0m");
    close_view();
}

TEST(empty_text_appends_nothing)
{
    open_view(KUCHI_COLOR_TRUE);
    CT_CHECK_EQ(chakai_view_append_styled(&g_view, "", bold()), CHAKAI_OK);
    CT_CHECK_EQ(g_view.len, 0);
    CT_CHECK_STR(g_view.data, ""); /* a valid, empty frame */
    close_view();
}

TEST(styled_and_plain_appends_keep_their_order)
{
    open_view(KUCHI_COLOR_TRUE);
    chakai_view_puts(&g_view, "<");
    chakai_view_append_styled(&g_view, "a", bold());
    chakai_view_puts(&g_view, "|");
    chakai_view_append_styled(&g_view, "b", bold());
    chakai_view_puts(&g_view, ">");
    CT_CHECK_STR(g_view.data, "<" ESC "[1ma" ESC "[0m|" ESC "[1mb" ESC "[0m>");
    close_view();
}

TEST(null_text_or_a_null_view_is_an_argument_error)
{
    CT_CHECK_EQ(chakai_view_append_styled(NULL, "x", bold()), CHAKAI_ERR_ARG);
    open_view(KUCHI_COLOR_TRUE);
    CT_CHECK_EQ(chakai_view_append_styled(&g_view, NULL, bold()), CHAKAI_ERR_ARG);
    CT_CHECK_EQ(chakai_view_append_styled(&g_view, "later", bold()), CHAKAI_ERR_ARG); /* sticky */
    CT_CHECK_EQ(g_view.len, 0);
    close_view();
}

TEST(text_over_the_frame_limit_is_a_too_long_error)
{
    char *big = (char *)malloc(CHAKAI_MAX_FRAME_LEN + 2);

    CT_CHECK(big != NULL);
    if (big == NULL) {
        return;
    }
    memset(big, 'x', CHAKAI_MAX_FRAME_LEN + 1);
    big[CHAKAI_MAX_FRAME_LEN + 1] = '\0';
    open_view(KUCHI_COLOR_NONE);
    CT_CHECK_EQ(chakai_view_append_styled(&g_view, big, bold()), CHAKAI_ERR_TOO_LONG);
    CT_CHECK_EQ(chakai_view_puts(&g_view, "x"), CHAKAI_ERR_TOO_LONG); /* sticky */
    close_view();
    free(big);
}

TEST(styled_text_counts_its_escape_bytes_against_the_frame_limit)
{
    size_t n = CHAKAI_MAX_FRAME_LEN - 4; /* the text alone fits; with ESC[1m ... ESC[0m it does not */
    char *text = (char *)malloc(n + 1);

    CT_CHECK(text != NULL);
    if (text == NULL) {
        return;
    }
    memset(text, 'y', n);
    text[n] = '\0';
    open_view(KUCHI_COLOR_NONE);
    CT_CHECK_EQ(chakai_view_append_styled(&g_view, text, bold()), CHAKAI_OK); /* no escapes at NONE */
    close_view();
    open_view(KUCHI_COLOR_TRUE);
    CT_CHECK_EQ(chakai_view_append_styled(&g_view, text, bold()), CHAKAI_ERR_TOO_LONG);
    close_view();
    free(text);
}

/* ---- end to end through chakai_run ---- */

static void styled_view(const void *model, ChakaiView *out)
{
    (void)model;
    chakai_view_append_styled(out, "title", bold());
    chakai_view_puts(out, ESC "[K");
}

static void quit_update(void *model, const ChakaiMsg *msg, ChakaiCmd *out)
{
    (void)model;
    (void)msg;
    chakai_cmd_quit(out);
}

TEST(a_program_presents_the_styled_frame_and_repeated_frames_do_not_accumulate)
{
    ChakaiProgram p = {NULL, NULL, quit_update, styled_view, NULL};

    kuchi_fake_reset();
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(chakai_run(&p, NULL), CHAKAI_OK);
    CT_CHECK_EQ(kuchi_fake_frame_count(), 1);
    CT_CHECK_STR(kuchi_fake_frame(0), ESC "[1mtitle" ESC "[0m" ESC "[K");

    {
        TestApp a;
        ChakaiProgram q;

        app_reset(&a);
        a.quit_after = 3;
        q = app_program(&a);
        q.view = styled_view; /* the same view drawn three times in one run */
        kuchi_fake_push_char('a');
        kuchi_fake_push_char('b');
        kuchi_fake_push_char('c');
        CT_CHECK_EQ(chakai_run(&q, NULL), CHAKAI_OK);
        CT_CHECK_EQ(kuchi_fake_frame_count(), 3);
        CT_CHECK_STR(kuchi_fake_frame(2), ESC "[1mtitle" ESC "[0m" ESC "[K");
    }
}

int main(int argc, char **argv)
{
    static const ct_case cases[] = {
        CT_CASE(styled_text_is_wrapped_in_sgr_sequences),
        CT_CASE(a_plain_style_adds_no_escape_sequences),
        CT_CASE(a_terminal_without_color_gets_the_bare_text),
        CT_CASE(colors_follow_the_terminal_level),
        CT_CASE(empty_text_appends_nothing),
        CT_CASE(styled_and_plain_appends_keep_their_order),
        CT_CASE(null_text_or_a_null_view_is_an_argument_error),
        CT_CASE(text_over_the_frame_limit_is_a_too_long_error),
        CT_CASE(styled_text_counts_its_escape_bytes_against_the_frame_limit),
        CT_CASE(a_program_presents_the_styled_frame_and_repeated_frames_do_not_accumulate),
    };
    return ct_main("test_view_style", cases, sizeof cases / sizeof cases[0], argc, argv);
}
