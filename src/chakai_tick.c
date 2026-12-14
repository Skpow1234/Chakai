#include "chakai_internal.h"

#include <limits.h>

void chakai_ticks_init(ChakaiTicks *t)
{
    t->count = 0;
    t->next_seq = 0;
}

static int find_id(const ChakaiTicks *t, int id)
{
    int i;

    for (i = 0; i < t->count; i++) {
        if (t->slot[i].id == id) {
            return i;
        }
    }
    return -1;
}

int chakai_ticks_arm(ChakaiTicks *t, int id, int64_t deadline)
{
    int i = find_id(t, id);

    if (i < 0) {
        if (t->count >= CHAKAI_MAX_TICKS) {
            return CHAKAI_ERR_FULL;
        }
        i = t->count++;
    }
    t->slot[i].id = id;
    t->slot[i].deadline = deadline;
    t->slot[i].seq = t->next_seq++; /* a replaced tick goes behind the older ones on a tie */
    return CHAKAI_OK;
}

int chakai_ticks_cancel(ChakaiTicks *t, int id)
{
    int i = find_id(t, id);

    if (i < 0) {
        return 0;
    }
    t->slot[i] = t->slot[--t->count];
    return 1;
}

/* Index of the earliest tick (deadline, then arming order), or -1 if none is pending. */
static int earliest(const ChakaiTicks *t)
{
    int best = -1;
    int i;

    for (i = 0; i < t->count; i++) {
        if (best < 0 || t->slot[i].deadline < t->slot[best].deadline ||
            (t->slot[i].deadline == t->slot[best].deadline && t->slot[i].seq < t->slot[best].seq)) {
            best = i;
        }
    }
    return best;
}

int chakai_ticks_pop_due(ChakaiTicks *t, int64_t now, int *id)
{
    int i = earliest(t);

    if (i < 0 || t->slot[i].deadline > now) {
        return 0;
    }
    *id = t->slot[i].id;
    t->slot[i] = t->slot[--t->count];
    return 1;
}

int chakai_ticks_timeout(const ChakaiTicks *t, int64_t now)
{
    int i = earliest(t);
    int64_t left;

    if (i < 0) {
        return -1;
    }
    left = t->slot[i].deadline - now;
    if (left <= 0) {
        return 0;
    }
    return left > INT_MAX ? INT_MAX : (int)left;
}
