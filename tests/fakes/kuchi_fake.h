/*
 * kuchi_fake - in-memory Kuchi for Chakai's unit tests.
 *
 * Implements the Kuchi functions Chakai calls, with the signatures from the real
 * <kuchi/kuchi.h> (which is always included from the fetched Kuchi tag). The
 * test side scripts events in and inspects what came out:
 *
 *   - a queue of poll results: key / resize / raw events, timeouts and errors;
 *     once it is empty kuchi_poll fails with KUCHI_ERR_IO ("input closed"), so a
 *     program that forgets to quit ends instead of hanging;
 *   - every presented frame is captured;
 *   - every call is appended to a log string (tests may add their own marks).
 *
 * State is global (like the real "one terminal per process"); call
 * kuchi_fake_reset() at the start of every test case.
 */
#ifndef KUCHI_FAKE_H
#define KUCHI_FAKE_H

#include <kuchi/kuchi.h>

#include <stddef.h>
#include <stdint.h>

void kuchi_fake_reset(void);

/* ---- script: what the next kuchi_poll calls return ---- */
void kuchi_fake_push_key(KuchiKey key, uint32_t codepoint, unsigned mods);
void kuchi_fake_push_char(uint32_t codepoint);       /* KUCHI_KEY_CHAR, no modifiers */
void kuchi_fake_push_resize(int cols, int rows);     /* also changes kuchi_size() when delivered */
void kuchi_fake_push_event(const KuchiEvent *ev);    /* delivered as-is */
void kuchi_fake_push_timeout(void);                  /* kuchi_poll returns 0 */
void kuchi_fake_push_poll_error(int code);           /* kuchi_poll returns code (negative) */
size_t kuchi_fake_pending(void);                     /* script entries not consumed yet */

/* ---- configuration ---- */
void kuchi_fake_set_size(int cols, int rows);        /* default 80x24 */
void kuchi_fake_set_color_level(KuchiColorLevel lvl);
void kuchi_fake_fail_open(int code);                 /* kuchi_open returns code */
void kuchi_fake_fail_enter_alt(int code);            /* kuchi_enter_alt returns code */
void kuchi_fake_fail_present(int nth, int code);     /* nth kuchi_present call (1-based) returns code */

/* ---- inspection ---- */
int  kuchi_fake_open_count(void);
int  kuchi_fake_close_count(void);
int  kuchi_fake_enter_alt_count(void);
int  kuchi_fake_leave_alt_count(void);
int  kuchi_fake_poll_count(void);
int  kuchi_fake_last_poll_timeout(void);             /* timeout_ms of the last kuchi_poll */
int  kuchi_fake_is_open(void);                       /* opened and not closed */
int  kuchi_fake_in_alt(void);                        /* entered and not left */
size_t kuchi_fake_frame_count(void);
const char *kuchi_fake_frame(size_t i);              /* NUL-terminated copy; NULL if out of range */
size_t kuchi_fake_frame_len(size_t i);               /* bytes passed to kuchi_present */

/*
 * Call log: space-separated tags in call order, e.g.
 *   "open alt present poll present poll unalt close"
 * Fake tags: open alt unalt close poll present. Tests append their own with
 * kuchi_fake_note().
 */
const char *kuchi_fake_log(void);
void kuchi_fake_note(const char *tag);

#endif /* KUCHI_FAKE_H */
