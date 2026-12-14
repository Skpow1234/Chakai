/*
 * Feature: the view allocation policy (M2). The runtime owns one reusable frame buffer,
 * reserves CHAKAI_VIEW_PREALLOC bytes for it *outside* view(), grows it only when a frame
 * exceeds the high-water mark, and never allocates anywhere else on the update -> view path.
 *
 * Enforced with an allocation-counting interposer: the test executable is linked with
 * `-Wl,--wrap=malloc,calloc,realloc,free` (see tests/CMakeLists.txt), so every heap call made
 * by Chakai, Irodori, the fake and this file goes through the counters below while counting
 * is switched on. libc-internal allocations (stdio buffers, ...) are not seen, which is why the
 * test programs here never call stdio inside the windows they measure.
 */
#include "test_app.h"

#include <stdlib.h>

/* ---- the interposer ---- */

void *__real_malloc(size_t n);
void *__real_calloc(size_t n, size_t m);
void *__real_realloc(void *p, size_t n);
void __real_free(void *p);

static int g_counting;
static long g_allocs; /* malloc + calloc + realloc calls while counting */
static long g_frees;

void *__wrap_malloc(size_t n)
{
    if (g_counting) {
        g_allocs++;
    }
    return __real_malloc(n);
}

void *__wrap_calloc(size_t n, size_t m)
{
    if (g_counting) {
        g_allocs++;
    }
    return __real_calloc(n, m);
}

void *__wrap_realloc(void *p, size_t n)
{
    if (g_counting) {
        g_allocs++;
    }
    return __real_realloc(p, n);
}

void __wrap_free(void *p)
{
    if (g_counting && p != NULL) {
        g_frees++;
    }
    __real_free(p);
}

static void count_begin(void)
{
    g_allocs = 0;
    g_frees = 0;
    g_counting = 1;
}

static void count_end(void)
{
    g_counting = 0;
}

/* ---- the program under test ---- */

#define MAX_FRAMES 128

typedef struct {
    size_t  frame_len;        /* bytes the next view() appends (plain text) */
    int     styled;           /* also append styled text */
    int     chunk;            /* append in chunks of this many bytes (0 = one append) */
    int     views;
    long    view_allocs[MAX_FRAMES]; /* heap calls made inside each view() */
    int     view_rc[MAX_FRAMES];     /* the last append result of each view() */
    long    update_allocs[MAX_FRAMES]; /* heap calls from the start of an update to the next view */
    int     updates;
    int     cmd_mode;         /* update returns: 0 none, 1 tick+cancel batch */
    size_t  next_len[MAX_FRAMES]; /* frame_len for view i (0 = keep frame_len) */
} AllocApp;

static char g_fill[CHAKAI_MAX_FRAME_LEN + 4096];

static void alloc_update(void *model, const ChakaiMsg *msg, ChakaiCmd *out)
{
    AllocApp *a = (AllocApp *)model;

    count_begin(); /* from here to the start of the next view() */
    if (a->cmd_mode == 1) {
        ChakaiCmd two[2];

        chakai_cmd_tick(&two[0], 3, 1000);
        chakai_cmd_tick_cancel(&two[1], 4);
        chakai_cmd_batch(out, two, 2);
    }
    if (msg->type == CHAKAI_MSG_KEY && msg->codepoint == 'q') {
        chakai_cmd_quit(out);
    }
    a->updates++;
    if (a->updates - 1 < MAX_FRAMES) {
        a->update_allocs[a->updates - 1] = -1; /* filled in by the next view */
    }
}

static void alloc_view(const void *model, ChakaiView *out)
{
    AllocApp *a = (AllocApp *)model;
    int i = a->views;
    size_t len = (i < MAX_FRAMES && a->next_len[i] != 0) ? a->next_len[i] : a->frame_len;
    int rc = CHAKAI_OK;

    if (g_counting && a->updates >= 1 && a->updates - 1 < MAX_FRAMES) {
        a->update_allocs[a->updates - 1] = g_allocs;
    }
    count_begin();
    if (a->chunk > 0) {
        size_t done = 0;

        while (done < len && rc == CHAKAI_OK) {
            size_t n = len - done < (size_t)a->chunk ? len - done : (size_t)a->chunk;

            rc = chakai_view_append(out, g_fill, n);
            done += n;
        }
    } else {
        rc = chakai_view_append(out, g_fill, len);
    }
    if (a->styled && rc == CHAKAI_OK) {
        IrodoriStyle st = irodori_style_with_attrs(irodori_style_plain(), IRODORI_ATTR_BOLD);

        rc = chakai_view_append_styled(out, "styled text", st);
        if (rc == CHAKAI_OK) {
            rc = chakai_view_append_styled(out, "more", irodori_style_with_fg(st, irodori_color_rgb(1, 2, 3)));
        }
    }
    count_end();
    if (i < MAX_FRAMES) {
        a->view_allocs[i] = g_allocs;
        a->view_rc[i] = rc;
    }
    a->views++;
}

static int alloc_run(AllocApp *a)
{
    ChakaiProgram p;

    p.model = a;
    p.init = NULL;
    p.update = alloc_update;
    p.view = alloc_view;
    p.free_model = NULL;
    return chakai_run(&p, NULL);
}

static void setup(AllocApp *a, size_t frame_len)
{
    kuchi_fake_reset();
    memset(a, 0, sizeof *a);
    a->frame_len = frame_len;
    memset(g_fill, 'x', sizeof g_fill);
}

static void push_keys(int n)
{
    int i;

    for (i = 0; i < n; i++) {
        kuchi_fake_push_char('a');
    }
    kuchi_fake_push_char('q');
}

/* ---- tests ---- */

/* Calls through volatile pointers cannot be removed by the optimizer (a plain malloc/free pair can). */
static void *(*volatile call_malloc)(size_t) = malloc;
static void *(*volatile call_realloc)(void *, size_t) = realloc;
static void (*volatile call_free)(void *) = free;

TEST(the_interposer_really_sees_heap_calls)
{
    void *p;

    count_begin();
    p = call_malloc(8);
    p = call_realloc(p, 16);
    call_free(p);
    count_end();
    CT_CHECK_EQ(g_allocs, 2);
    CT_CHECK_EQ(g_frees, 1);
}

TEST(a_small_first_frame_does_not_allocate_inside_view)
{
    AllocApp a;

    setup(&a, 2000);
    push_keys(0);
    CT_CHECK_EQ(alloc_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.views, 1);
    CT_CHECK_EQ(a.view_rc[0], CHAKAI_OK);
    CT_CHECK_EQ(a.view_allocs[0], 0); /* the buffer was reserved before view() */
}

TEST(steady_state_frames_allocate_nothing_inside_view)
{
    AllocApp a;
    int i;
    long total = 0;

    setup(&a, 3000);
    a.styled = 1;
    push_keys(60);
    CT_CHECK_EQ(alloc_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.views, 61);
    for (i = 0; i < a.views; i++) {
        total += a.view_allocs[i];
        CT_CHECK_EQ(a.view_rc[i], CHAKAI_OK);
    }
    CT_CHECK_EQ(total, 0);
}

TEST(styled_appends_use_the_frame_buffer_and_nothing_else)
{
    AllocApp a;

    setup(&a, 100);
    a.styled = 1;
    push_keys(3);
    CT_CHECK_EQ(alloc_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.view_allocs[0], 0);
    CT_CHECK_EQ(a.view_allocs[3], 0);
    CT_CHECK(kuchi_fake_frame_count() == 4);
    CT_CHECK(strstr(kuchi_fake_frame(0), "styled text") != NULL);
    CT_CHECK(strstr(kuchi_fake_frame(0), "\x1b[") != NULL); /* real Irodori output went through */
}

TEST(update_and_command_execution_allocate_nothing)
{
    AllocApp a;
    int i;

    setup(&a, 500);
    a.cmd_mode = 1; /* every update returns a batch of tick + cancel */
    push_keys(20);
    CT_CHECK_EQ(alloc_run(&a), CHAKAI_OK);
    for (i = 0; i < 20; i++) {
        CT_CHECK_EQ(a.update_allocs[i], 0); /* update, message building, tick table, batch */
    }
}

TEST(a_frame_above_the_reserve_grows_once_then_stays_flat)
{
    AllocApp a;

    setup(&a, 100);
    a.next_len[1] = 100000; /* second frame: bigger than the reserve */
    a.next_len[2] = 100000; /* same size again */
    a.next_len[3] = 50;     /* smaller: the buffer is kept, not shrunk */
    a.next_len[4] = 100000;
    push_keys(4);
    CT_CHECK_EQ(alloc_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.views, 5);
    CT_CHECK_EQ(a.view_allocs[0], 0);
    CT_CHECK_EQ(a.view_allocs[1], 1); /* one append: exactly one growth */
    CT_CHECK_EQ(a.view_allocs[2], 0);
    CT_CHECK_EQ(a.view_allocs[3], 0);
    CT_CHECK_EQ(a.view_allocs[4], 0); /* the high-water mark was kept */
}

TEST(growth_in_small_chunks_is_bounded_by_the_doubling_steps)
{
    AllocApp a;

    setup(&a, 100);
    a.chunk = 700;
    a.next_len[1] = 300000; /* 16 KiB -> 512 KiB takes 5 doublings at most */
    push_keys(2);
    CT_CHECK_EQ(alloc_run(&a), CHAKAI_OK);
    CT_CHECK(a.view_allocs[1] >= 1);
    CT_CHECK(a.view_allocs[1] <= 5);
    CT_CHECK_EQ(a.view_allocs[2], 0); /* the same frame again reuses the memory */
}

TEST(the_reserve_boundary_is_exact)
{
    AllocApp a;

    /* the NUL takes one byte: PREALLOC - 1 bytes of text fit, one more byte grows the buffer */
    setup(&a, CHAKAI_VIEW_PREALLOC - 1);
    a.next_len[1] = CHAKAI_VIEW_PREALLOC;
    push_keys(2);
    CT_CHECK_EQ(alloc_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.view_allocs[0], 0);
    CT_CHECK_EQ(a.view_allocs[1], 1);
    CT_CHECK_EQ(a.view_allocs[2], 0);
}

TEST(an_over_long_frame_fails_without_allocating)
{
    AllocApp a;

    setup(&a, 100);
    a.next_len[0] = CHAKAI_MAX_FRAME_LEN + 1;
    push_keys(0);
    CT_CHECK_EQ(alloc_run(&a), CHAKAI_ERR_TOO_LONG);
    CT_CHECK_EQ(a.view_rc[0], CHAKAI_ERR_TOO_LONG);
    CT_CHECK_EQ(a.view_allocs[0], 0); /* rejected before any growth */
    CT_CHECK_EQ(kuchi_fake_frame_count(), 0);
}

TEST(a_frame_of_exactly_the_maximum_size_is_accepted)
{
    AllocApp a;

    setup(&a, 100);
    a.next_len[1] = CHAKAI_MAX_FRAME_LEN;
    a.next_len[2] = CHAKAI_MAX_FRAME_LEN;
    push_keys(2);
    CT_CHECK_EQ(alloc_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.view_rc[1], CHAKAI_OK);
    CT_CHECK_EQ(kuchi_fake_frame_len(1), CHAKAI_MAX_FRAME_LEN);
    CT_CHECK_EQ(a.view_allocs[1], 1);
    CT_CHECK_EQ(a.view_allocs[2], 0);
}

TEST(each_run_starts_with_a_fresh_reserve)
{
    AllocApp a;
    AllocApp b;

    setup(&a, 100);
    a.next_len[1] = 100000;
    push_keys(1);
    CT_CHECK_EQ(alloc_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.view_allocs[1], 1);

    setup(&b, 100); /* the buffer died with the first run: a second run grows again */
    b.next_len[1] = 100000;
    push_keys(1);
    CT_CHECK_EQ(alloc_run(&b), CHAKAI_OK);
    CT_CHECK_EQ(b.view_allocs[0], 0);
    CT_CHECK_EQ(b.view_allocs[1], 1);
}

int main(int argc, char **argv)
{
    static const ct_case cases[] = {
        CT_CASE(the_interposer_really_sees_heap_calls),
        CT_CASE(a_small_first_frame_does_not_allocate_inside_view),
        CT_CASE(steady_state_frames_allocate_nothing_inside_view),
        CT_CASE(styled_appends_use_the_frame_buffer_and_nothing_else),
        CT_CASE(update_and_command_execution_allocate_nothing),
        CT_CASE(a_frame_above_the_reserve_grows_once_then_stays_flat),
        CT_CASE(growth_in_small_chunks_is_bounded_by_the_doubling_steps),
        CT_CASE(the_reserve_boundary_is_exact),
        CT_CASE(an_over_long_frame_fails_without_allocating),
        CT_CASE(a_frame_of_exactly_the_maximum_size_is_accepted),
        CT_CASE(each_run_starts_with_a_fresh_reserve),
    };
    return ct_main("test_view_alloc", cases, sizeof cases / sizeof cases[0], argc, argv);
}
