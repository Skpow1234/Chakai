#include "chakai_internal.h"

#include <string.h>

int chakai_msg_from_event(ChakaiMsg *out, const KuchiEvent *ev)
{
    if (out == NULL || ev == NULL) {
        return CHAKAI_ERR_ARG;
    }
    memset(out, 0, sizeof *out);
    switch (ev->type) {
    case KUCHI_EVENT_KEY:
        out->type = CHAKAI_MSG_KEY;
        out->key = ev->key;
        out->codepoint = ev->codepoint;
        out->mods = ev->mods;
        return 1;
    case KUCHI_EVENT_RESIZE:
        out->type = CHAKAI_MSG_RESIZE;
        out->cols = ev->cols;
        out->rows = ev->rows;
        return 1;
    default:
        return 0;
    }
}
