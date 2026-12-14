#include "chakai_internal.h"

/* No ticks in M0: wait for input as long as it takes. */
#define CHAKAI_POLL_FOREVER (-1)

const char *chakai_strerror(int code)
{
    switch (code) {
    case CHAKAI_OK:           return "ok";
    case CHAKAI_ERR_ARG:      return "invalid argument or program definition";
    case CHAKAI_ERR_TERM:     return "cannot open the terminal";
    case CHAKAI_ERR_NOMEM:    return "out of memory";
    case CHAKAI_ERR_IO:       return "terminal input or output failed";
    case CHAKAI_ERR_TOO_LONG: return "frame too long";
    default:                  return "unknown error";
    }
}

/* view -> present. Returns CHAKAI_OK or the error that ends the run. */
static int draw(const ChakaiProgram *prog, ChakaiView *view, KuchiTerm *t)
{
    chakai_view_reset(view);
    prog->view(prog->model, view);
    if (view->err != 0) {
        return view->err;
    }
    if (kuchi_present(t, view->data != NULL ? view->data : "", view->len) < 0) {
        return CHAKAI_ERR_IO;
    }
    return CHAKAI_OK;
}

int chakai_run(const ChakaiProgram *prog, KuchiTerm *term)
{
    KuchiTerm *t = term;
    const int owns_term = (term == NULL);
    ChakaiView view;
    ChakaiMsg msg;
    ChakaiCmd cmd;
    KuchiEvent ev;
    int rc;

    if (prog == NULL || prog->update == NULL || prog->view == NULL) {
        return CHAKAI_ERR_ARG;
    }

    if (owns_term) {
        t = NULL;
        if (kuchi_open(&t) != KUCHI_OK || t == NULL) {
            return CHAKAI_ERR_TERM;
        }
    }
    if (kuchi_enter_alt(t) != KUCHI_OK) {
        if (owns_term) {
            kuchi_close(t);
        }
        return CHAKAI_ERR_TERM;
    }

    chakai_view_init(&view, t);
    if (prog->init != NULL) {
        prog->init(prog->model);
    }

    rc = draw(prog, &view, t); /* first frame before waiting for input */
    while (rc == CHAKAI_OK) {
        int pr = kuchi_poll(t, &ev, CHAKAI_POLL_FOREVER);

        if (pr < 0) {
            rc = CHAKAI_ERR_IO;
            break;
        }
        if (pr == 0) {
            continue; /* timeout: nothing happened, nothing to redraw */
        }
        if (chakai_msg_from_event(&msg, &ev) != 1) {
            continue; /* an event type Chakai does not forward */
        }
        chakai_cmd_none(&cmd);
        prog->update(prog->model, &msg, &cmd);
        if (cmd.type == CHAKAI_CMD_QUIT) {
            break;
        }
        rc = draw(prog, &view, t);
    }

    kuchi_leave_alt(t);
    if (owns_term) {
        kuchi_close(t);
    }
    chakai_view_release(&view);
    if (prog->free_model != NULL) {
        prog->free_model(prog->model);
    }
    return rc;
}
