/* Feature: translating a Kuchi event into a ChakaiMsg (internal chakai_msg_from_event). */
#include "chakai_test.h"

#include "chakai_internal.h"

#include <stdint.h>

static KuchiEvent make_key(KuchiKey key, uint32_t cp, unsigned mods)
{
    KuchiEvent ev;

    memset(&ev, 0, sizeof ev);
    ev.type = KUCHI_EVENT_KEY;
    ev.key = key;
    ev.codepoint = cp;
    ev.mods = mods;
    return ev;
}

TEST(a_key_event_becomes_a_key_message)
{
    KuchiEvent ev = make_key(KUCHI_KEY_CHAR, 'z', KUCHI_MOD_ALT);
    ChakaiMsg m;

    CT_CHECK_EQ(chakai_msg_from_event(&m, &ev), 1);
    CT_CHECK_EQ(m.type, CHAKAI_MSG_KEY);
    CT_CHECK_EQ(m.key, KUCHI_KEY_CHAR);
    CT_CHECK_EQ(m.codepoint, 'z');
    CT_CHECK_EQ(m.mods, KUCHI_MOD_ALT);
}

TEST(a_resize_event_becomes_a_resize_message)
{
    KuchiEvent ev;
    ChakaiMsg m;

    memset(&ev, 0, sizeof ev);
    ev.type = KUCHI_EVENT_RESIZE;
    ev.cols = 120;
    ev.rows = 40;
    CT_CHECK_EQ(chakai_msg_from_event(&m, &ev), 1);
    CT_CHECK_EQ(m.type, CHAKAI_MSG_RESIZE);
    CT_CHECK_EQ(m.cols, 120);
    CT_CHECK_EQ(m.rows, 40);
}

TEST(the_none_event_is_not_forwarded_and_the_message_is_zeroed)
{
    KuchiEvent ev;
    ChakaiMsg m;

    memset(&ev, 0, sizeof ev);
    ev.type = KUCHI_EVENT_NONE;
    memset(&m, 0xAB, sizeof m);
    CT_CHECK_EQ(chakai_msg_from_event(&m, &ev), 0);
    CT_CHECK_EQ(m.type, 0);
    CT_CHECK_EQ(m.cols, 0);
    CT_CHECK_EQ(m.codepoint, 0);
}

TEST(null_arguments_are_rejected)
{
    KuchiEvent ev = make_key(KUCHI_KEY_ENTER, 0, 0);
    ChakaiMsg m;

    CT_CHECK_EQ(chakai_msg_from_event(NULL, &ev), CHAKAI_ERR_ARG);
    CT_CHECK_EQ(chakai_msg_from_event(&m, NULL), CHAKAI_ERR_ARG);
    CT_CHECK_EQ(chakai_msg_from_event(NULL, NULL), CHAKAI_ERR_ARG);
}

TEST(an_out_of_range_event_type_is_not_forwarded)
{
    KuchiEvent ev = make_key(KUCHI_KEY_CHAR, 'a', 0);
    ChakaiMsg m;

    ev.type = (KuchiEventType)99;
    CT_CHECK_EQ(chakai_msg_from_event(&m, &ev), 0);
    ev.type = (KuchiEventType)-1;
    CT_CHECK_EQ(chakai_msg_from_event(&m, &ev), 0);
}

TEST(a_previous_message_is_fully_overwritten)
{
    KuchiEvent resize;
    KuchiEvent key = make_key(KUCHI_KEY_UP, 0, 0);
    ChakaiMsg m;

    memset(&resize, 0, sizeof resize);
    resize.type = KUCHI_EVENT_RESIZE;
    resize.cols = 50;
    resize.rows = 15;
    CT_CHECK_EQ(chakai_msg_from_event(&m, &resize), 1);
    CT_CHECK_EQ(chakai_msg_from_event(&m, &key), 1); /* reuse the same struct */
    CT_CHECK_EQ(m.type, CHAKAI_MSG_KEY);
    CT_CHECK_EQ(m.cols, 0);
    CT_CHECK_EQ(m.rows, 0);
}

TEST(message_types_have_distinct_nonzero_values)
{
    const int key = (int)CHAKAI_MSG_KEY;
    const int resize = (int)CHAKAI_MSG_RESIZE;

    CT_CHECK(key != 0); /* so a zeroed message is never a valid one */
    CT_CHECK(resize != 0);
    CT_CHECK(key != resize);
}

int main(int argc, char **argv)
{
    static const ct_case cases[] = {
        CT_CASE(a_key_event_becomes_a_key_message),
        CT_CASE(a_resize_event_becomes_a_resize_message),
        CT_CASE(the_none_event_is_not_forwarded_and_the_message_is_zeroed),
        CT_CASE(null_arguments_are_rejected),
        CT_CASE(an_out_of_range_event_type_is_not_forwarded),
        CT_CASE(a_previous_message_is_fully_overwritten),
        CT_CASE(message_types_have_distinct_nonzero_values),
    };
    return ct_main("test_msg", cases, sizeof cases / sizeof cases[0], argc, argv);
}
