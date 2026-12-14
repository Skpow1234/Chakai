/* Feature: the view frame buffer (chakai_view_append / _puts / _size). */
#include "chakai_test.h"

#include "chakai_internal.h"
#include "kuchi_fake.h"

#include <stdlib.h>

TEST(appends_are_concatenated_in_order)
{
    ChakaiView v;

    chakai_view_init(&v, NULL);
    CT_CHECK_EQ(chakai_view_append(&v, "ab", 2), CHAKAI_OK);
    CT_CHECK_EQ(chakai_view_puts(&v, "cd"), CHAKAI_OK);
    CT_CHECK_EQ(chakai_view_append(&v, "efXX", 2), CHAKAI_OK); /* only the first 2 bytes */
    CT_CHECK_EQ(v.len, 6);
    CT_CHECK_STR(v.data, "abcdef");
    chakai_view_release(&v);
}

TEST(an_empty_append_is_fine_even_with_a_null_pointer)
{
    ChakaiView v;

    chakai_view_init(&v, NULL);
    CT_CHECK_EQ(chakai_view_append(&v, NULL, 0), CHAKAI_OK);
    CT_CHECK_EQ(chakai_view_puts(&v, ""), CHAKAI_OK);
    CT_CHECK_EQ(v.len, 0);
    CT_CHECK(v.data != NULL); /* a presentable empty string exists after an append */
    CT_CHECK_STR(v.data, "");
    chakai_view_release(&v);
}

TEST(null_arguments_are_rejected)
{
    ChakaiView v;

    CT_CHECK_EQ(chakai_view_append(NULL, "x", 1), CHAKAI_ERR_ARG);
    CT_CHECK_EQ(chakai_view_puts(NULL, "x"), CHAKAI_ERR_ARG);
    chakai_view_init(&v, NULL);
    CT_CHECK_EQ(chakai_view_puts(&v, NULL), CHAKAI_ERR_ARG);
    chakai_view_reset(&v);
    CT_CHECK_EQ(chakai_view_append(&v, NULL, 3), CHAKAI_ERR_ARG);
    chakai_view_release(&v);
}

TEST(the_first_failure_is_sticky_until_reset)
{
    ChakaiView v;

    chakai_view_init(&v, NULL);
    CT_CHECK_EQ(chakai_view_append(&v, NULL, 3), CHAKAI_ERR_ARG);
    CT_CHECK_EQ(chakai_view_puts(&v, "fine"), CHAKAI_ERR_ARG); /* still failing */
    CT_CHECK_EQ(v.err, CHAKAI_ERR_ARG);
    chakai_view_reset(&v);
    CT_CHECK_EQ(chakai_view_puts(&v, "fine"), CHAKAI_OK);
    CT_CHECK_STR(v.data, "fine");
    chakai_view_release(&v);
}

TEST(exactly_the_maximum_frame_length_is_accepted_and_one_more_byte_is_not)
{
    ChakaiView v;
    char *big = (char *)malloc(CHAKAI_MAX_FRAME_LEN);

    CT_CHECK(big != NULL);
    if (big == NULL) {
        return;
    }
    memset(big, 'x', CHAKAI_MAX_FRAME_LEN);
    chakai_view_init(&v, NULL);
    CT_CHECK_EQ(chakai_view_append(&v, big, CHAKAI_MAX_FRAME_LEN), CHAKAI_OK);
    CT_CHECK_EQ(v.len, CHAKAI_MAX_FRAME_LEN);
    CT_CHECK_EQ(chakai_view_append(&v, "y", 1), CHAKAI_ERR_TOO_LONG);
    CT_CHECK_EQ(v.len, CHAKAI_MAX_FRAME_LEN); /* the rejected append changed nothing */
    CT_CHECK_EQ(chakai_view_puts(&v, ""), CHAKAI_ERR_TOO_LONG); /* sticky */
    chakai_view_release(&v);
    free(big);
}

TEST(a_single_oversized_append_is_rejected_without_copying)
{
    ChakaiView v;

    chakai_view_init(&v, NULL);
    CT_CHECK_EQ(chakai_view_append(&v, "abc", CHAKAI_MAX_FRAME_LEN + 1), CHAKAI_ERR_TOO_LONG);
    CT_CHECK_EQ(v.len, 0);
    CT_CHECK(v.data == NULL);
    chakai_view_release(&v);
}

TEST(the_buffer_grows_past_its_initial_capacity_and_keeps_content)
{
    ChakaiView v;
    char chunk[1000];
    int i;

    memset(chunk, 'k', sizeof chunk);
    chakai_view_init(&v, NULL);
    for (i = 0; i < 100; i++) {
        CT_CHECK_EQ(chakai_view_append(&v, chunk, sizeof chunk), CHAKAI_OK);
    }
    CT_CHECK_EQ(v.len, 100000);
    CT_CHECK(v.cap > v.len);
    CT_CHECK(v.data[0] == 'k' && v.data[99999] == 'k' && v.data[100000] == '\0');
    chakai_view_release(&v);
}

TEST(reset_empties_the_frame_but_keeps_the_memory)
{
    ChakaiView v;
    size_t cap;

    chakai_view_init(&v, NULL);
    CT_CHECK_EQ(chakai_view_puts(&v, "frame one"), CHAKAI_OK);
    cap = v.cap;
    chakai_view_reset(&v);
    CT_CHECK_EQ(v.len, 0);
    CT_CHECK_EQ(v.cap, cap);
    CT_CHECK_STR(v.data, "");
    CT_CHECK_EQ(chakai_view_puts(&v, "two"), CHAKAI_OK);
    CT_CHECK_STR(v.data, "two");
    chakai_view_release(&v);
    CT_CHECK(v.data == NULL);
    chakai_view_release(&v); /* releasing twice is harmless */
}

TEST(size_comes_from_kuchi_and_tolerates_missing_pieces)
{
    ChakaiView v;
    KuchiTerm *t = NULL;
    int cols = -1;
    int rows = -1;

    kuchi_fake_reset();
    kuchi_fake_set_size(101, 33);
    CT_CHECK_EQ(kuchi_open(&t), KUCHI_OK);
    chakai_view_init(&v, t);
    chakai_view_size(&v, &cols, &rows);
    CT_CHECK_EQ(cols, 101);
    CT_CHECK_EQ(rows, 33);
    chakai_view_size(&v, &cols, NULL); /* either out pointer may be NULL */
    chakai_view_size(&v, NULL, &rows);
    chakai_view_size(&v, NULL, NULL);

    chakai_view_init(&v, NULL); /* no terminal: 0 x 0 */
    chakai_view_size(&v, &cols, &rows);
    CT_CHECK_EQ(cols, 0);
    CT_CHECK_EQ(rows, 0);
    chakai_view_size(NULL, &cols, &rows);
    CT_CHECK_EQ(cols, 0);
    kuchi_close(t);
}

int main(int argc, char **argv)
{
    static const ct_case cases[] = {
        CT_CASE(appends_are_concatenated_in_order),
        CT_CASE(an_empty_append_is_fine_even_with_a_null_pointer),
        CT_CASE(null_arguments_are_rejected),
        CT_CASE(the_first_failure_is_sticky_until_reset),
        CT_CASE(exactly_the_maximum_frame_length_is_accepted_and_one_more_byte_is_not),
        CT_CASE(a_single_oversized_append_is_rejected_without_copying),
        CT_CASE(the_buffer_grows_past_its_initial_capacity_and_keeps_content),
        CT_CASE(reset_empties_the_frame_but_keeps_the_memory),
        CT_CASE(size_comes_from_kuchi_and_tolerates_missing_pieces),
    };
    return ct_main("test_view", cases, sizeof cases / sizeof cases[0], argc, argv);
}
