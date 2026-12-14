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

int chakai_view_prealloc(ChakaiView *v)
{
    /* the only place besides growth that touches the heap, and it runs outside view() */
    if (v->len >= CHAKAI_VIEW_PREALLOC - 1) {
        return CHAKAI_OK;
    }
    return view_reserve(v, CHAKAI_VIEW_PREALLOC - 1 - v->len);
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

irodori_color_level chakai_color_level_to_irodori(KuchiColorLevel level)
{
    switch (level) {
    case KUCHI_COLOR_16:   return IRODORI_COLOR_16;
    case KUCHI_COLOR_256:  return IRODORI_COLOR_256;
    case KUCHI_COLOR_TRUE: return IRODORI_COLOR_TRUE;
    case KUCHI_COLOR_NONE:
    default:               return IRODORI_COLOR_NONE;
    }
}

irodori_color_level chakai_view_color_level(const ChakaiView *v)
{
    if (v == NULL || v->term == NULL) {
        return IRODORI_COLOR_NONE;
    }
    return chakai_color_level_to_irodori(kuchi_color_level(v->term));
}

int chakai_view_append_styled(ChakaiView *v, const char *text, IrodoriStyle style)
{
    irodori_color_level level;
    int need;
    int got;
    int rc;

    if (v == NULL) {
        return CHAKAI_ERR_ARG;
    }
    if (v->err != 0) {
        return v->err;
    }
    if (text == NULL) {
        v->err = CHAKAI_ERR_ARG;
        return v->err;
    }
    level = chakai_view_color_level(v);
    need = irodori_render(NULL, 0, text, style, level); /* size query */
    if (need < 0) {
        v->err = need == IRODORI_ERR_TOO_LONG ? CHAKAI_ERR_TOO_LONG : CHAKAI_ERR_ARG;
        return v->err;
    }
    if ((size_t)need > CHAKAI_MAX_FRAME_LEN - v->len) {
        v->err = CHAKAI_ERR_TOO_LONG;
        return v->err;
    }
    rc = view_reserve(v, (size_t)need);
    if (rc != CHAKAI_OK) {
        v->err = rc;
        return rc;
    }
    got = irodori_render(v->data + v->len, (size_t)need + 1, text, style, level);
    if (got != need) { /* cannot happen: same inputs, buffer sized by the query */
        v->data[v->len] = '\0';
        v->err = CHAKAI_ERR_ARG;
        return v->err;
    }
    v->len += (size_t)got;
    return CHAKAI_OK;
}
