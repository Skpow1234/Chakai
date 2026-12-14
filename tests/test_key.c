/* Feature: key message delivery (Kuchi key event -> ChakaiMsg -> update). */
#include "test_app.h"

TEST(char_key_is_delivered_with_its_codepoint)
{
    TestApp a;

    app_reset(&a);
    kuchi_fake_push_char('x');
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.nmsgs, 2);
    CT_CHECK_EQ(a.msgs[0].type, CHAKAI_MSG_KEY);
    CT_CHECK_EQ(a.msgs[0].key, KUCHI_KEY_CHAR);
    CT_CHECK_EQ(a.msgs[0].codepoint, 'x');
    CT_CHECK_EQ(a.msgs[0].mods, 0);
}

TEST(special_key_is_delivered_without_a_codepoint)
{
    TestApp a;

    app_reset(&a);
    kuchi_fake_push_key(KUCHI_KEY_UP, 0, 0);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.msgs[0].type, CHAKAI_MSG_KEY);
    CT_CHECK_EQ(a.msgs[0].key, KUCHI_KEY_UP);
    CT_CHECK_EQ(a.msgs[0].codepoint, 0);
}

TEST(modifiers_are_preserved)
{
    TestApp a;

    app_reset(&a);
    kuchi_fake_push_key(KUCHI_KEY_CHAR, 'c', KUCHI_MOD_CTRL); /* how Ctrl+C arrives in raw mode */
    kuchi_fake_push_key(KUCHI_KEY_ENTER, 0, KUCHI_MOD_SHIFT | KUCHI_MOD_ALT);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.msgs[0].codepoint, 'c');
    CT_CHECK_EQ(a.msgs[0].mods, KUCHI_MOD_CTRL);
    CT_CHECK_EQ(a.msgs[1].key, KUCHI_KEY_ENTER);
    CT_CHECK_EQ(a.msgs[1].mods, KUCHI_MOD_SHIFT | KUCHI_MOD_ALT);
}

TEST(largest_unicode_scalar_and_replacement_char_pass_through)
{
    TestApp a;

    app_reset(&a);
    kuchi_fake_push_key(KUCHI_KEY_CHAR, 0x10FFFFu, 0);
    kuchi_fake_push_key(KUCHI_KEY_CHAR, 0xFFFDu, 0);
    kuchi_fake_push_key(KUCHI_KEY_CHAR, 0x1F600u, 0);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.msgs[0].codepoint, 0x10FFFFu);
    CT_CHECK_EQ(a.msgs[1].codepoint, 0xFFFDu);
    CT_CHECK_EQ(a.msgs[2].codepoint, 0x1F600u);
}

TEST(keys_arrive_in_the_order_they_were_typed)
{
    TestApp a;
    const char order[] = "chakai";
    int i;

    app_reset(&a);
    for (i = 0; order[i] != '\0'; i++) {
        kuchi_fake_push_char((uint32_t)order[i]);
    }
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.nmsgs, 7);
    for (i = 0; order[i] != '\0'; i++) {
        CT_CHECK_EQ(a.msgs[i].codepoint, (uint32_t)order[i]);
    }
}

TEST(key_none_is_forwarded_unchanged)
{
    TestApp a;

    app_reset(&a);
    kuchi_fake_push_key(KUCHI_KEY_NONE, 0, 0);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.nmsgs, 2);
    CT_CHECK_EQ(a.msgs[0].type, CHAKAI_MSG_KEY);
    CT_CHECK_EQ(a.msgs[0].key, KUCHI_KEY_NONE);
}

TEST(the_same_key_repeated_is_delivered_every_time)
{
    TestApp a;
    int i;

    app_reset(&a);
    for (i = 0; i < 5; i++) {
        kuchi_fake_push_char('+');
    }
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.nmsgs, 6);
    for (i = 0; i < 5; i++) {
        CT_CHECK_EQ(a.msgs[i].codepoint, '+');
    }
}

TEST(a_key_message_carries_no_resize_data)
{
    TestApp a;
    KuchiEvent ev;

    app_reset(&a);
    memset(&ev, 0, sizeof ev);
    ev.type = KUCHI_EVENT_KEY;
    ev.key = KUCHI_KEY_CHAR;
    ev.codepoint = 'z';
    ev.cols = 99; /* junk in a field that does not belong to a key event */
    ev.rows = 98;
    kuchi_fake_push_event(&ev);
    kuchi_fake_push_char('q');
    CT_CHECK_EQ(app_run(&a), CHAKAI_OK);
    CT_CHECK_EQ(a.msgs[0].cols, 0);
    CT_CHECK_EQ(a.msgs[0].rows, 0);
}

int main(int argc, char **argv)
{
    static const ct_case cases[] = {
        CT_CASE(char_key_is_delivered_with_its_codepoint),
        CT_CASE(special_key_is_delivered_without_a_codepoint),
        CT_CASE(modifiers_are_preserved),
        CT_CASE(largest_unicode_scalar_and_replacement_char_pass_through),
        CT_CASE(keys_arrive_in_the_order_they_were_typed),
        CT_CASE(key_none_is_forwarded_unchanged),
        CT_CASE(the_same_key_repeated_is_delivered_every_time),
        CT_CASE(a_key_message_carries_no_resize_data),
    };
    return ct_main("test_key", cases, sizeof cases / sizeof cases[0], argc, argv);
}
