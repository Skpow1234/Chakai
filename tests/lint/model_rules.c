/*
 * Compile-time checks of the update-only mutation rule (see docs/review-checklist.md).
 * This file is only syntax-checked, never linked: tests/compile_expect.cmake compiles it once
 * as-is (must succeed) and once per -D switch below (each must be rejected, for the reason
 * named in the CMake test):
 *
 *   -DVIEW_WRITES_MODEL        view() assigns to the model it only has a const pointer to
 *   -DVIEW_TAKES_MUTABLE_MODEL view() declared with a non-const model pointer
 *   -DUPDATE_WRITES_MSG        update() writes into the message (messages are const)
 */
#include <chakai/chakai.h>

typedef struct {
    int count;
} Model;

static void update(void *model, const ChakaiMsg *msg, ChakaiCmd *out_cmd)
{
    Model *m = (Model *)model; /* update is the one place that may write the model */

    (void)out_cmd;
    if (msg->type == CHAKAI_MSG_KEY) {
        m->count++;
    }
#ifdef UPDATE_WRITES_MSG
    msg->time_ms = 0;
#endif
}

#ifdef VIEW_TAKES_MUTABLE_MODEL
static void view(void *model, ChakaiView *out)
{
    ((Model *)model)->count = 0;
    (void)out;
}
#else
static void view(const void *model, ChakaiView *out)
{
    const Model *m = (const Model *)model;

#ifdef VIEW_WRITES_MODEL
    m->count = 0;
#endif
    (void)m;
    (void)chakai_view_puts(out, "x");
}
#endif

int lint_sample(void)
{
    Model model = {0};
    ChakaiProgram prog = {&model, NULL, update, view, NULL};

    return chakai_run(&prog, NULL);
}
