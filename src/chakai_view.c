#include "chakai_internal.h"

#include <stdlib.h>
#include <string.h>

#define VIEW_MIN_CAP ((size_t)1024)

void chakai_view_init(ChakaiView *v, const KuchiTerm *term)
{
    memset(v, 0, sizeof *v);
    v->term = term;
}

void chakai_view_reset(ChakaiView *v)
{
    v->len = 0;
    v->err = 0;
    if (v->data != NULL) {
        v->data[0] = '\0';
    }
}

void chakai_view_release(ChakaiView *v)
{
    free(v->data);
    v->data = NULL;
    v->len = 0;
    v->cap = 0;
}

/* Make room for `need` more bytes plus the NUL. need <= CHAKAI_MAX_FRAME_LEN - len. */
static int view_reserve(ChakaiView *v, size_t need)
{
    size_t want = v->len + need + 1;
    size_t cap;
    char *p;

    if (want <= v->cap) {
        return CHAKAI_OK;
    }
    cap = v->cap != 0 ? v->cap : VIEW_MIN_CAP;
    while (cap < want) {
        cap *= 2; /* want <= MAX_FRAME_LEN + 1, so this cannot overflow */
    }
    p = (char *)realloc(v->data, cap);
    if (p == NULL) {
        return CHAKAI_ERR_NOMEM;
    }
    v->data = p;
    v->cap = cap;
    return CHAKAI_OK;
}

int chakai_view_append(ChakaiView *v, const char *s, size_t len)
{
    int rc;

    if (v == NULL) {
        return CHAKAI_ERR_ARG;
    }
    if (v->err != 0) {
        return v->err;
    }
    if (s == NULL && len != 0) {
        v->err = CHAKAI_ERR_ARG;
        return v->err;
    }
    if (len > CHAKAI_MAX_FRAME_LEN - v->len) {
        v->err = CHAKAI_ERR_TOO_LONG;
        return v->err;
    }
    rc = view_reserve(v, len);
    if (rc != CHAKAI_OK) {
        v->err = rc;
        return rc;
    }
    if (len != 0) {
        memcpy(v->data + v->len, s, len);
        v->len += len;
    }
    v->data[v->len] = '\0';
    return CHAKAI_OK;
}

int chakai_view_puts(ChakaiView *v, const char *s)
{
    if (v == NULL) {
        return CHAKAI_ERR_ARG;
    }
    if (s == NULL) {
        if (v->err == 0) {
            v->err = CHAKAI_ERR_ARG;
        }
        return v->err;
    }
    return chakai_view_append(v, s, strlen(s));
}

void chakai_view_size(const ChakaiView *v, int *cols, int *rows)
{
    int c = 0;
    int r = 0;

    if (v != NULL && v->term != NULL) {
        kuchi_size(v->term, &c, &r);
    }
    if (cols != NULL) {
        *cols = c;
    }
    if (rows != NULL) {
        *rows = r;
    }
}
