#include <chakai/chakai.h>

void chakai_cmd_none(ChakaiCmd *c)
{
    if (c != NULL) {
        c->type = CHAKAI_CMD_NONE;
    }
}

void chakai_cmd_quit(ChakaiCmd *c)
{
    if (c != NULL) {
        c->type = CHAKAI_CMD_QUIT;
    }
}
