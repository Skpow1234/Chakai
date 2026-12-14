/*
 * The real monotonic clock (src/chakai_clock.c). This is the only unit test that links it;
 * the others use the fake's virtual clock. Only properties that hold on any machine are
 * checked (no sleeping, no timing assumptions).
 */
#include "chakai_test.h"

#include "chakai_internal.h"

TEST(the_clock_never_goes_backwards)
{
    int64_t prev = chakai_clock_ms();
    int i;

    for (i = 0; i < 100000; i++) {
        int64_t now = chakai_clock_ms();

        if (now < prev) {
            CT_CHECK(now >= prev);
            return;
        }
        prev = now;
    }
}

TEST(the_clock_is_not_negative)
{
    CT_CHECK(chakai_clock_ms() >= 0);
}

TEST(the_clock_advances_by_whole_milliseconds_given_enough_work)
{
    int64_t start = chakai_clock_ms();
    long spins = 0;

    while (chakai_clock_ms() == start && spins < 2000000000L) {
        spins++;
    }
    CT_CHECK(chakai_clock_ms() > start); /* ~1 ms of spinning is enough on any machine */
}

int main(int argc, char **argv)
{
    static const ct_case cases[] = {
        CT_CASE(the_clock_never_goes_backwards),
        CT_CASE(the_clock_is_not_negative),
        CT_CASE(the_clock_advances_by_whole_milliseconds_given_enough_work),
    };
    return ct_main("test_clock", cases, sizeof cases / sizeof cases[0], argc, argv);
}
