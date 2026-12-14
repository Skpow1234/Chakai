/* Feature: command constructors chakai_cmd_none / chakai_cmd_quit. */
#include "chakai_test.h"

#include <chakai/chakai.h>

TEST(none_sets_the_none_type)
{
    ChakaiCmd c;

    c.type = CHAKAI_CMD_QUIT;
    chakai_cmd_none(&c);
    CT_CHECK_EQ(c.type, CHAKAI_CMD_NONE);
}

TEST(quit_sets_the_quit_type)
{
    ChakaiCmd c = {CHAKAI_CMD_NONE};

    chakai_cmd_quit(&c);
    CT_CHECK_EQ(c.type, CHAKAI_CMD_QUIT);
}

TEST(null_pointers_are_ignored)
{
    ChakaiCmd untouched = {CHAKAI_CMD_QUIT};

    chakai_cmd_none(NULL); /* must not crash */
    chakai_cmd_quit(NULL);
    CT_CHECK_EQ(untouched.type, CHAKAI_CMD_QUIT); /* and must not write anywhere else */
}

TEST(a_zero_initialized_command_is_none)
{
    ChakaiCmd c = {0};

    CT_CHECK_EQ(c.type, CHAKAI_CMD_NONE);
    CT_CHECK_EQ(CHAKAI_CMD_NONE, 0);
}

TEST(a_command_can_be_overwritten_repeatedly)
{
    ChakaiCmd c = {0};

    chakai_cmd_quit(&c);
    chakai_cmd_none(&c);
    CT_CHECK_EQ(c.type, CHAKAI_CMD_NONE);
    chakai_cmd_quit(&c);
    chakai_cmd_quit(&c); /* idempotent */
    CT_CHECK_EQ(c.type, CHAKAI_CMD_QUIT);
}

int main(int argc, char **argv)
{
    static const ct_case cases[] = {
        CT_CASE(none_sets_the_none_type),
        CT_CASE(quit_sets_the_quit_type),
        CT_CASE(null_pointers_are_ignored),
        CT_CASE(a_zero_initialized_command_is_none),
        CT_CASE(a_command_can_be_overwritten_repeatedly),
    };
    return ct_main("test_cmd", cases, sizeof cases / sizeof cases[0], argc, argv);
}
