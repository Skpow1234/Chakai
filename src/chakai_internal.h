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

/*
 * Translate a Kuchi event into a message.
 * Returns 1 and fills *out for key / resize events, 0 for event types Chakai
 * does not forward (*out is zeroed), CHAKAI_ERR_ARG if an argument is NULL.
 */
int chakai_msg_from_event(ChakaiMsg *out, const KuchiEvent *ev);

#endif /* CHAKAI_INTERNAL_H */
