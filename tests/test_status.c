/* Feature: status codes (ChakaiError, chakai_strerror) and the version macros. */
#include "chakai_test.h"

#include <chakai/chakai.h>

#include <limits.h>

TEST(every_documented_code_has_its_own_description)
{
    const int codes[] = {CHAKAI_OK, CHAKAI_ERR_ARG, CHAKAI_ERR_TERM, CHAKAI_ERR_NOMEM,
                         CHAKAI_ERR_IO, CHAKAI_ERR_TOO_LONG};
    const int n = (int)(sizeof codes / sizeof codes[0]);
    int i;
    int j;

    for (i = 0; i < n; i++) {
        CT_CHECK(strcmp(chakai_strerror(codes[i]), "unknown error") != 0);
        for (j = i + 1; j < n; j++) {
            CT_CHECK(strcmp(chakai_strerror(codes[i]), chakai_strerror(codes[j])) != 0);
        }
    }
}

TEST(success_is_zero_and_every_error_is_negative)
{
    const int errors[] = {CHAKAI_ERR_ARG, CHAKAI_ERR_TERM, CHAKAI_ERR_NOMEM, CHAKAI_ERR_IO,
                          CHAKAI_ERR_TOO_LONG};
    size_t i;

    CT_CHECK_EQ(CHAKAI_OK, 0);
    for (i = 0; i < sizeof errors / sizeof errors[0]; i++) {
        CT_CHECK(errors[i] < 0);
    }
}

TEST(unknown_codes_get_a_generic_description)
{
    CT_CHECK_STR(chakai_strerror(-1000), "unknown error");
    CT_CHECK_STR(chakai_strerror(1), "unknown error");
    CT_CHECK_STR(chakai_strerror(CHAKAI_ERR_FULL - 1), "unknown error"); /* one below the last code */
}

TEST(extreme_integers_never_return_null)
{
    CT_CHECK(chakai_strerror(INT_MIN) != NULL);
    CT_CHECK(chakai_strerror(INT_MAX) != NULL);
    CT_CHECK(chakai_strerror(0) != NULL);
}

TEST(repeated_calls_return_the_same_text)
{
    CT_CHECK(chakai_strerror(CHAKAI_ERR_IO) == chakai_strerror(CHAKAI_ERR_IO)); /* static strings */
    CT_CHECK_STR(chakai_strerror(CHAKAI_OK), "ok");
}

TEST(version_macros_match_the_cmake_project_version)
{
    CT_CHECK_EQ(CHAKAI_VERSION_MAJOR, CHAKAI_EXPECT_MAJOR);
    CT_CHECK_EQ(CHAKAI_VERSION_MINOR, CHAKAI_EXPECT_MINOR);
    CT_CHECK_EQ(CHAKAI_VERSION_PATCH, CHAKAI_EXPECT_PATCH);
}

int main(int argc, char **argv)
{
    static const ct_case cases[] = {
        CT_CASE(every_documented_code_has_its_own_description),
        CT_CASE(success_is_zero_and_every_error_is_negative),
        CT_CASE(unknown_codes_get_a_generic_description),
        CT_CASE(extreme_integers_never_return_null),
        CT_CASE(repeated_calls_return_the_same_text),
        CT_CASE(version_macros_match_the_cmake_project_version),
    };
    return ct_main("test_status", cases, sizeof cases / sizeof cases[0], argc, argv);
}
