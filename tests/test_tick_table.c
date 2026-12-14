/*
 * Feature: the pending-tick table behind the tick command (internal ChakaiTicks).
 * Pure data structure tests: no loop, no fake.
 */
#include "chakai_test.h"

#include "chakai_internal.h"

#include <limits.h>

TEST(an_empty_table_has_nothing_due_and_blocks_forever)
{
    ChakaiTicks t;
    int id = -99;

    chakai_ticks_init(&t);
    CT_CHECK_EQ(chakai_ticks_pop_due(&t, 1000000, &id), 0);
    CT_CHECK_EQ(id, -99);
    CT_CHECK_EQ(chakai_ticks_timeout(&t, 0), -1);
}

TEST(a_tick_is_due_exactly_at_its_deadline)
{
    ChakaiTicks t;
    int id = 0;

    chakai_ticks_init(&t);
    CT_CHECK_EQ(chakai_ticks_arm(&t, 5, 100), CHAKAI_OK);
    CT_CHECK_EQ(chakai_ticks_timeout(&t, 99), 1);
    CT_CHECK_EQ(chakai_ticks_pop_due(&t, 99, &id), 0);
    CT_CHECK_EQ(chakai_ticks_timeout(&t, 100), 0);
    CT_CHECK_EQ(chakai_ticks_pop_due(&t, 100, &id), 1);
    CT_CHECK_EQ(id, 5);
    CT_CHECK_EQ(chakai_ticks_pop_due(&t, 100, &id), 0); /* popped: gone */
}

TEST(the_timeout_is_capped_for_far_deadlines_and_zero_when_overdue)
{
    ChakaiTicks t;

    chakai_ticks_init(&t);
    chakai_ticks_arm(&t, 1, (int64_t)INT_MAX * 10);
    CT_CHECK_EQ(chakai_ticks_timeout(&t, 0), INT_MAX);
    CT_CHECK_EQ(chakai_ticks_timeout(&t, (int64_t)INT_MAX * 20), 0);
}

TEST(popping_returns_ticks_in_deadline_then_arming_order)
{
    ChakaiTicks t;
    int id = 0;

    chakai_ticks_init(&t);
    chakai_ticks_arm(&t, 1, 50);
    chakai_ticks_arm(&t, 2, 10);
    chakai_ticks_arm(&t, 3, 50);
    chakai_ticks_arm(&t, 4, 30);
    CT_CHECK_EQ(chakai_ticks_pop_due(&t, 1000, &id), 1);
    CT_CHECK_EQ(id, 2);
    CT_CHECK_EQ(chakai_ticks_pop_due(&t, 1000, &id), 1);
    CT_CHECK_EQ(id, 4);
    CT_CHECK_EQ(chakai_ticks_pop_due(&t, 1000, &id), 1);
    CT_CHECK_EQ(id, 1); /* tie at 50: armed first */
    CT_CHECK_EQ(chakai_ticks_pop_due(&t, 1000, &id), 1);
    CT_CHECK_EQ(id, 3);
    CT_CHECK_EQ(chakai_ticks_pop_due(&t, 1000, &id), 0);
}

TEST(arming_an_existing_id_replaces_it_and_goes_behind_on_a_tie)
{
    ChakaiTicks t;
    int id = 0;

    chakai_ticks_init(&t);
    chakai_ticks_arm(&t, 1, 50);
    chakai_ticks_arm(&t, 2, 50);
    chakai_ticks_arm(&t, 1, 50); /* re-armed: still one tick with id 1, now armed after 2 */
    CT_CHECK_EQ(t.count, 2);
    chakai_ticks_pop_due(&t, 50, &id);
    CT_CHECK_EQ(id, 2);
    chakai_ticks_pop_due(&t, 50, &id);
    CT_CHECK_EQ(id, 1);
    CT_CHECK_EQ(chakai_ticks_pop_due(&t, 50, &id), 0);
}

TEST(cancel_removes_only_the_named_tick_and_reports_whether_it_existed)
{
    ChakaiTicks t;
    int id = 0;

    chakai_ticks_init(&t);
    chakai_ticks_arm(&t, 1, 10);
    chakai_ticks_arm(&t, 2, 20);
    chakai_ticks_arm(&t, 3, 30);
    CT_CHECK_EQ(chakai_ticks_cancel(&t, 2), 1);
    CT_CHECK_EQ(chakai_ticks_cancel(&t, 2), 0);
    CT_CHECK_EQ(chakai_ticks_cancel(&t, 99), 0);
    CT_CHECK_EQ(t.count, 2);
    chakai_ticks_pop_due(&t, 100, &id);
    CT_CHECK_EQ(id, 1);
    chakai_ticks_pop_due(&t, 100, &id);
    CT_CHECK_EQ(id, 3);
}

TEST(a_full_table_rejects_a_new_id_but_still_accepts_a_replacement)
{
    ChakaiTicks t;
    int i;

    chakai_ticks_init(&t);
    for (i = 0; i < CHAKAI_MAX_TICKS; i++) {
        CT_CHECK_EQ(chakai_ticks_arm(&t, i, 100 + i), CHAKAI_OK);
    }
    CT_CHECK_EQ(chakai_ticks_arm(&t, 1000, 5), CHAKAI_ERR_FULL);
    CT_CHECK_EQ(chakai_ticks_arm(&t, 7, 5), CHAKAI_OK); /* an id already in the table */
    CT_CHECK_EQ(t.count, CHAKAI_MAX_TICKS);
    CT_CHECK_EQ(chakai_ticks_timeout(&t, 0), 5);
    CT_CHECK_EQ(chakai_ticks_cancel(&t, 0), 1); /* room again */
    CT_CHECK_EQ(chakai_ticks_arm(&t, 1000, 5), CHAKAI_OK);
}

TEST(a_table_can_be_reinitialized_and_reused)
{
    ChakaiTicks t;
    int id = 0;

    chakai_ticks_init(&t);
    chakai_ticks_arm(&t, 1, 10);
    chakai_ticks_init(&t);
    CT_CHECK_EQ(t.count, 0);
    CT_CHECK_EQ(chakai_ticks_pop_due(&t, 1000, &id), 0);
    CT_CHECK_EQ(chakai_ticks_arm(&t, 1, 10), CHAKAI_OK);
    CT_CHECK_EQ(chakai_ticks_pop_due(&t, 10, &id), 1);
}

int main(int argc, char **argv)
{
    static const ct_case cases[] = {
        CT_CASE(an_empty_table_has_nothing_due_and_blocks_forever),
        CT_CASE(a_tick_is_due_exactly_at_its_deadline),
        CT_CASE(the_timeout_is_capped_for_far_deadlines_and_zero_when_overdue),
        CT_CASE(popping_returns_ticks_in_deadline_then_arming_order),
        CT_CASE(arming_an_existing_id_replaces_it_and_goes_behind_on_a_tie),
        CT_CASE(cancel_removes_only_the_named_tick_and_reports_whether_it_existed),
        CT_CASE(a_full_table_rejects_a_new_id_but_still_accepts_a_replacement),
        CT_CASE(a_table_can_be_reinitialized_and_reused),
    };
    return ct_main("test_tick_table", cases, sizeof cases / sizeof cases[0], argc, argv);
}
