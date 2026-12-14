#include "chakai_internal.h"

#include <string.h>

const char *chakai_strerror(int code)
{
    switch (code) {
    case CHAKAI_OK:           return "ok";
    case CHAKAI_ERR_ARG:      return "invalid argument or program definition";
    case CHAKAI_ERR_TERM:     return "cannot open the terminal";
    case CHAKAI_ERR_NOMEM:    return "out of memory";
    case CHAKAI_ERR_IO:       return "terminal input or output failed";
    case CHAKAI_ERR_TOO_LONG: return "frame too long";
    case CHAKAI_ERR_FULL:     return "too many pending commands or ticks";
    default:                  return "unknown error";
    }
}

/* view -> present. Returns CHAKAI_OK or the error that ends the run. */
static int draw(const ChakaiProgram *prog, ChakaiView *view, KuchiTerm *t)
{
    chakai_view_reset(view);
    /* reserve the frame memory here, outside view(), so a small frame never allocates in it */
    if (chakai_view_prealloc(view) != CHAKAI_OK) {
        return CHAKAI_ERR_NOMEM;
    }
    prog->view(prog->model, view);
    if (view->err != 0) {
        return view->err;
    }
    if (kuchi_present(t, view->data != NULL ? view->data : "", view->len) < 0) {
        return CHAKAI_ERR_IO;
    }
    return CHAKAI_OK;
}

int64_t chakai_now_ms(void)
{
    return chakai_clock_ms();
}

/* Open the terminal Chakai owns, in the given mode. Returns the terminal or NULL. */
static KuchiTerm *open_term(ChakaiTermMode mode)
{
    KuchiTerm *t = NULL;
    int rc;

    if (mode == CHAKAI_TERM_CONTROLLING_TTY) {
        KuchiOpenOptions o;

        memset(&o, 0, sizeof o);
        o.flags = KUCHI_OPEN_CONTROLLING_TTY;
        rc = kuchi_open_ex(&t, &o);
    } else {
        rc = kuchi_open(&t);
    }
    return rc == KUCHI_OK ? t : NULL;
}

/* The one run path behind chakai_run, chakai_run_with_init_cmd and chakai_run_ex.
   `mode` only matters when `term` is NULL (Chakai opens the terminal). */
static int run_impl(const ChakaiProgram *prog, ChakaiInitCmdFn init_cmd, KuchiTerm *term,
                    ChakaiTermMode mode)
{
    KuchiTerm *t = term;
    const int owns_term = (term == NULL);
    ChakaiView view;
    ChakaiTicks ticks;
    ChakaiMsg msg;
    ChakaiCmd cmd;
    KuchiEvent ev;
    int last_was_tick = 0; /* the previous message was a tick: let input go first */
    int quit = 0;
    int rc = CHAKAI_OK;

    if (prog == NULL || prog->update == NULL || prog->view == NULL) {
        return CHAKAI_ERR_ARG;
    }

    if (owns_term) {
        t = open_term(mode);
        if (t == NULL) {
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
    chakai_ticks_init(&ticks);
    if (prog->init != NULL) {
        prog->init(prog->model);
    }

    if (init_cmd != NULL) {
        chakai_cmd_none(&cmd);
        init_cmd(prog->model, &cmd);
        rc = chakai_cmd_execute(&cmd, &ticks, chakai_clock_ms(), &quit);
    }
    if (rc == CHAKAI_OK && !quit) {
        rc = draw(prog, &view, t); /* first frame before waiting for input */
    }
    while (rc == CHAKAI_OK && !quit) {
        int tick_id = 0;
        int is_tick = 0;

        if (!last_was_tick && chakai_ticks_pop_due(&ticks, chakai_clock_ms(), &tick_id)) {
            is_tick = 1; /* already due: no need to wait */
        } else {
            /* sleep until input or the earliest pending tick (-1 = block forever) */
            int timeout = chakai_ticks_timeout(&ticks, chakai_clock_ms());
            int pr = kuchi_poll(t, &ev, timeout);

            if (pr < 0) {
                rc = CHAKAI_ERR_IO;
                break;
            }
            if (pr == 0) {
                /* timeout: nothing to do unless a tick came due while waiting */
                if (!chakai_ticks_pop_due(&ticks, chakai_clock_ms(), &tick_id)) {
                    last_was_tick = 0;
                    continue;
                }
                is_tick = 1;
            }
        }
        last_was_tick = is_tick;

        if (is_tick) {
            memset(&msg, 0, sizeof msg);
            msg.type = CHAKAI_MSG_TICK;
            msg.id = tick_id;
        } else if (chakai_msg_from_event(&msg, &ev) != 1) {
            continue; /* an event type Chakai does not forward */
        }
        msg.time_ms = chakai_clock_ms(); /* delivery time, for every message type */
        chakai_cmd_none(&cmd);
        prog->update(prog->model, &msg, &cmd);
        quit = 0;
        rc = chakai_cmd_execute(&cmd, &ticks, chakai_clock_ms(), &quit);
        if (rc != CHAKAI_OK || quit) {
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

int chakai_run(const ChakaiProgram *prog, KuchiTerm *term)
{
    return run_impl(prog, NULL, term, CHAKAI_TERM_DEFAULT);
}

int chakai_run_with_init_cmd(const ChakaiProgram *prog, ChakaiInitCmdFn init_cmd, KuchiTerm *term)
{
    return run_impl(prog, init_cmd, term, CHAKAI_TERM_DEFAULT);
}

int chakai_run_ex(const ChakaiProgram *prog, const ChakaiOptions *opts)
{
    ChakaiTermMode mode = CHAKAI_TERM_DEFAULT;
    ChakaiInitCmdFn init_cmd = NULL;

    if (opts != NULL) {
        mode = opts->term_mode;
        init_cmd = opts->init_cmd;
    }
    if (mode != CHAKAI_TERM_DEFAULT && mode != CHAKAI_TERM_CONTROLLING_TTY) {
        return CHAKAI_ERR_ARG; /* nothing runs; the app still owns the model */
    }
    return run_impl(prog, init_cmd, NULL, mode);
}
