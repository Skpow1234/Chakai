/*
 * A recording test program shared by the loop-level unit tests: it logs init /
 * update / view / free into the kuchi_fake call log (so ordering can be checked
 * against open / poll / present), keeps copies of the messages it received, and
 * quits on a configurable key.
 */
#ifndef CHAKAI_TEST_APP_H
#define CHAKAI_TEST_APP_H

#include "chakai_test.h"
#include "kuchi_fake.h"

#include <chakai/chakai.h>

#include <stdio.h>
#include <string.h>

#define APP_MAX_MSGS 256

typedef struct TestApp_ {
    int       init_calls, update_calls, view_calls, free_calls;
    uint32_t  quit_cp;      /* plain char that issues the quit command (0 = none) */
    int       quit_after;   /* issue quit on the Nth update, 1-based (0 = never) */
    int       explicit_none;/* call chakai_cmd_none(out_cmd) in every update */
    ChakaiMsg msgs[APP_MAX_MSGS];
    int       nmsgs;
    int       view_cols, view_rows;  /* size seen by the last view() */
    const char *view_text;  /* appended instead of the default text if set */
    size_t    view_text_len;
    int       view_append_rc; /* result of the last chakai_view_* call in view() */
    int       count;        /* mutated by update only: number of messages seen */
    int       count_seen_by_view;
    /* M1: optional hook run inside update (after the bookkeeping, before the quit rules),
       so a test can return tick / batch commands; msg_time[i] is the virtual time (ms
       since the start of the test) at which msgs[i] was delivered. */
    void    (*on_msg)(struct TestApp_ *app, const ChakaiMsg *msg, ChakaiCmd *out);
    int64_t   msg_time[APP_MAX_MSGS];
    int       nticks; /* TICK messages seen */
} TestApp;

static inline void app_init_cb(void *model)
{
    ((TestApp *)model)->init_calls++;
    kuchi_fake_note("init");
}

static inline void app_update_cb(void *model, const ChakaiMsg *msg, ChakaiCmd *out)
{
    TestApp *a = (TestApp *)model;

    a->update_calls++;
    a->count++;
    kuchi_fake_note("update");
    if (a->nmsgs < APP_MAX_MSGS) {
        a->msg_time[a->nmsgs] = kuchi_fake_now();
        a->msgs[a->nmsgs++] = *msg;
    }
    if (msg->type == CHAKAI_MSG_TICK) {
        a->nticks++;
    }
    if (a->on_msg != NULL) {
        a->on_msg(a, msg, out);
    }
    if (a->explicit_none) {
        chakai_cmd_none(out);
    }
    if ((a->quit_cp != 0 && msg->type == CHAKAI_MSG_KEY && msg->key == KUCHI_KEY_CHAR &&
         msg->mods == 0 && msg->codepoint == a->quit_cp) ||
        (a->quit_after != 0 && a->update_calls == a->quit_after)) {
        chakai_cmd_quit(out);
    }
}

static inline void app_view_cb(const void *model, ChakaiView *out)
{
    /* view() gets a const model; the test keeps its bookkeeping through an explicit cast */
    TestApp *a = (TestApp *)model;
    char text[64];

    a->view_calls++;
    kuchi_fake_note("view");
    chakai_view_size(out, &a->view_cols, &a->view_rows);
    a->count_seen_by_view = a->count;
    if (a->view_text != NULL) {
        a->view_append_rc = chakai_view_append(out, a->view_text, a->view_text_len);
    } else {
        snprintf(text, sizeof text, "count=%d", a->count);
        a->view_append_rc = chakai_view_puts(out, text);
    }
}

static inline void app_free_cb(void *model)
{
    ((TestApp *)model)->free_calls++;
    kuchi_fake_note("free");
}

/* Resets the fake and the app; the app quits on 'q'. */
static inline void app_reset(TestApp *a)
{
    kuchi_fake_reset();
    memset(a, 0, sizeof *a);
    a->quit_cp = 'q';
}

static inline ChakaiProgram app_program(TestApp *a)
{
    ChakaiProgram p;

    p.model = a;
    p.init = app_init_cb;
    p.update = app_update_cb;
    p.view = app_view_cb;
    p.free_model = app_free_cb;
    return p;
}

/* chakai_run() on the test program with a Chakai-owned terminal. */
static inline int app_run(TestApp *a)
{
    ChakaiProgram p = app_program(a);

    return chakai_run(&p, NULL);
}

#endif /* CHAKAI_TEST_APP_H */
