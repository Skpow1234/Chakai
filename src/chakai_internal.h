/* Internal to Chakai (not installed). Shared between the runtime sources and the unit tests. */
#ifndef CHAKAI_INTERNAL_H
#define CHAKAI_INTERNAL_H

#include <chakai/chakai.h>

/* The frame buffer behind ChakaiView. */
struct ChakaiView {
    const KuchiTerm *term;
    char            *data; /* NUL-terminated; NULL until the first append */
    size_t           len;  /* bytes used, excluding the NUL */
    size_t           cap;  /* bytes allocated */
    int              err;  /* first failure (sticky), 0 if none */
};

void chakai_view_init(ChakaiView *v, const KuchiTerm *term);
void chakai_view_reset(ChakaiView *v);   /* empty the frame, clear the error, keep the memory */
void chakai_view_release(ChakaiView *v); /* free the memory */
/* Reserve CHAKAI_VIEW_PREALLOC bytes (no-op once the buffer is at least that big), so that
   small frames never allocate inside view(). CHAKAI_OK or CHAKAI_ERR_NOMEM. */
int  chakai_view_prealloc(ChakaiView *v);

/*
 * Translate a Kuchi event into a message.
 * Returns 1 and fills *out for key / resize events, 0 for event types Chakai
 * does not forward (*out is zeroed), CHAKAI_ERR_ARG if an argument is NULL.
 */
int chakai_msg_from_event(ChakaiMsg *out, const KuchiEvent *ev);

/*
 * Monotonic clock in milliseconds (arbitrary origin, never goes backwards).
 * Defined in chakai_clock.c for the real library; the unit tests link a
 * controllable one from tests/fakes/kuchi_fake.c instead.
 */
int64_t chakai_clock_ms(void);

/* The pending tick commands of one chakai_run (no allocation, no global state). */
typedef struct ChakaiTickSlot {
    int      id;
    int64_t  deadline; /* chakai_clock_ms() value at which it is due */
    uint64_t seq;      /* arming order, breaks deadline ties */
} ChakaiTickSlot;

typedef struct ChakaiTicks {
    ChakaiTickSlot slot[CHAKAI_MAX_TICKS];
    int            count;
    uint64_t       next_seq;
} ChakaiTicks;

void chakai_ticks_init(ChakaiTicks *t);
/* Arm `id` to fire at `deadline`; an id that is already pending is replaced.
   CHAKAI_ERR_FULL if a new id does not fit. */
int  chakai_ticks_arm(ChakaiTicks *t, int id, int64_t deadline);
/* Returns 1 if `id` was pending and is now removed, else 0. */
int  chakai_ticks_cancel(ChakaiTicks *t, int id);
/* Removes the earliest tick with deadline <= now, stores its id, returns 1; else 0. */
int  chakai_ticks_pop_due(ChakaiTicks *t, int64_t now, int *id);
/* Poll timeout for the next wait: -1 = no tick pending, 0 = one is due, else ms left
   (capped at INT_MAX). */
int  chakai_ticks_timeout(const ChakaiTicks *t, int64_t now);

/*
 * Execute a command returned by update(): arms / cancels ticks (deadline =
 * now + after_ms) and sets *quit to 1 for a quit command. Unknown command
 * types, malformed batches and tick commands with a negative interval are
 * ignored. Returns CHAKAI_OK or CHAKAI_ERR_FULL (tick table full).
 */
int  chakai_cmd_execute(const ChakaiCmd *cmd, ChakaiTicks *ticks, int64_t now, int *quit);

#endif /* CHAKAI_INTERNAL_H */
