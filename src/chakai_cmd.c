#include "chakai_internal.h"

#include <string.h>

void chakai_cmd_none(ChakaiCmd *c)
{
    if (c != NULL) {
        memset(c, 0, sizeof *c);
        c->type = CHAKAI_CMD_NONE;
    }
}

void chakai_cmd_quit(ChakaiCmd *c)
{
    if (c != NULL) {
        memset(c, 0, sizeof *c);
        c->type = CHAKAI_CMD_QUIT;
    }
}

int chakai_cmd_tick(ChakaiCmd *c, int id, int after_ms)
{
    if (c == NULL) {
        return CHAKAI_ERR_ARG;
    }
    if (after_ms < 0) {
        chakai_cmd_none(c);
        return CHAKAI_ERR_ARG;
    }
    memset(c, 0, sizeof *c);
    c->type = CHAKAI_CMD_TICK;
    c->tick.id = id;
    c->tick.after_ms = after_ms;
    return CHAKAI_OK;
}

int chakai_cmd_tick_cancel(ChakaiCmd *c, int id)
{
    if (c == NULL) {
        return CHAKAI_ERR_ARG;
    }
    memset(c, 0, sizeof *c);
    c->type = CHAKAI_CMD_TICK_CANCEL;
    c->tick.id = id;
    return CHAKAI_OK;
}

static int is_leaf(ChakaiCmdType type)
{
    return type == CHAKAI_CMD_QUIT || type == CHAKAI_CMD_TICK || type == CHAKAI_CMD_TICK_CANCEL;
}

static int add_item(ChakaiCmd *acc, ChakaiCmdType type, int id, int after_ms)
{
    ChakaiCmdItem *it;

    if (acc->batch.count >= CHAKAI_CMD_BATCH_MAX) {
        return CHAKAI_ERR_FULL;
    }
    it = &acc->batch.items[acc->batch.count++];
    it->type = type;
    it->id = id;
    it->after_ms = after_ms;
    return CHAKAI_OK;
}

int chakai_cmd_batch(ChakaiCmd *out, const ChakaiCmd *cmds, size_t n)
{
    ChakaiCmd acc; /* built aside so that `out` may alias an entry of cmds */
    size_t i;
    int rc = CHAKAI_OK;

    if (out == NULL) {
        return CHAKAI_ERR_ARG;
    }
    if (cmds == NULL && n != 0) {
        chakai_cmd_none(out);
        return CHAKAI_ERR_ARG;
    }
    memset(&acc, 0, sizeof acc);
    for (i = 0; i < n && rc == CHAKAI_OK; i++) {
        const ChakaiCmd *c = &cmds[i];

        if (is_leaf(c->type)) {
            /* read only the payload that belongs to the type (the rest of a hand-built union is unspecified) */
            rc = add_item(&acc, c->type, c->type == CHAKAI_CMD_QUIT ? 0 : c->tick.id,
                          c->type == CHAKAI_CMD_TICK ? c->tick.after_ms : 0);
        } else if (c->type == CHAKAI_CMD_BATCH) {
            int k;

            if (c->batch.count < 0 || c->batch.count > CHAKAI_CMD_BATCH_MAX) {
                rc = CHAKAI_ERR_ARG;
                break;
            }
            for (k = 0; k < c->batch.count && rc == CHAKAI_OK; k++) {
                const ChakaiCmdItem *it = &c->batch.items[k];

                if (is_leaf(it->type)) {
                    rc = add_item(&acc, it->type, it->id, it->after_ms);
                }
            }
        } /* none and unknown types are dropped */
    }
    if (rc != CHAKAI_OK || acc.batch.count == 0) {
        chakai_cmd_none(out);
        return rc;
    }
    acc.type = CHAKAI_CMD_BATCH;
    *out = acc;
    return CHAKAI_OK;
}

static int execute_item(ChakaiCmdType type, int id, int after_ms, ChakaiTicks *ticks,
                        int64_t now, int *quit)
{
    switch (type) {
    case CHAKAI_CMD_QUIT:
        *quit = 1;
        return CHAKAI_OK;
    case CHAKAI_CMD_TICK:
        if (after_ms < 0) {
            return CHAKAI_OK; /* invalid hand-built command: ignored */
        }
        return chakai_ticks_arm(ticks, id, now + after_ms);
    case CHAKAI_CMD_TICK_CANCEL:
        (void)chakai_ticks_cancel(ticks, id);
        return CHAKAI_OK;
    default:
        return CHAKAI_OK;
    }
}

int chakai_cmd_execute(const ChakaiCmd *cmd, ChakaiTicks *ticks, int64_t now, int *quit)
{
    int rc = CHAKAI_OK;
    int k;

    if (cmd->type == CHAKAI_CMD_BATCH) {
        if (cmd->batch.count < 0 || cmd->batch.count > CHAKAI_CMD_BATCH_MAX) {
            return CHAKAI_OK; /* malformed batch: ignored */
        }
        for (k = 0; k < cmd->batch.count && rc == CHAKAI_OK; k++) {
            const ChakaiCmdItem *it = &cmd->batch.items[k];

            rc = execute_item(it->type, it->id, it->after_ms, ticks, now, quit);
        }
        return rc;
    }
    if (cmd->type == CHAKAI_CMD_TICK) {
        return execute_item(cmd->type, cmd->tick.id, cmd->tick.after_ms, ticks, now, quit);
    }
    return execute_item(cmd->type, cmd->type == CHAKAI_CMD_TICK_CANCEL ? cmd->tick.id : 0, 0, ticks,
                        now, quit);
}
