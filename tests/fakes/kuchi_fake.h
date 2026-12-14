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
void kuchi_fake_push_early_wake(void);               /* kuchi_poll returns 0 at once, no time passes */
void kuchi_fake_push_poll_error(int code);           /* kuchi_poll returns code (negative) */
size_t kuchi_fake_pending(void);                     /* script entries not consumed yet */

/*
 * ---- virtual time (for tick tests; no sleeping anywhere) ----
 * The fake owns a virtual clock in milliseconds that starts at 0 for the test
 * (internally offset so that Chakai never sees 0) and replaces the real
 * chakai_clock_ms(). Time only moves when a test or the fake moves it:
 *   - kuchi_poll(timeout) with nothing to deliver within `timeout` advances the clock
 *     by `timeout` and returns 0; an event that arrives within the timeout advances
 *     the clock to its arrival time; timeout < 0 waits for the next event however long;
 *   - a scripted timeout step returns 0 at once and advances the clock by the timeout.
 * Events pushed after kuchi_fake_at(ms) arrive at that time (default 0 = already there);
 * the script stays a FIFO, so arrival times should not decrease. Once the script is
 * exhausted, a finite-timeout poll just lets time pass (returns 0), but at most 2000
 * times, then it fails with KUCHI_ERR_IO; an infinite wait fails at once.
 */
void kuchi_fake_at(int ms);                          /* events pushed from now on arrive at `ms` */
void kuchi_fake_advance(int ms);                     /* time passes while the program runs */
int64_t kuchi_fake_now(void);                        /* the virtual time in ms */
int  kuchi_fake_poll_timeout_at(size_t i);           /* timeout_ms of the i-th kuchi_poll (-2 if none) */

/* ---- configuration ---- */
void kuchi_fake_set_size(int cols, int rows);        /* default 80x24 */
void kuchi_fake_set_color_level(KuchiColorLevel lvl);
void kuchi_fake_fail_open(int code);                 /* kuchi_open returns code */
void kuchi_fake_fail_open_ex(int code);               /* kuchi_open_ex with KUCHI_OPEN_CONTROLLING_TTY returns code */
void kuchi_fake_set_stdio_is_tty(int is_tty);        /* default 1; 0 = stdin / stdout are pipes: kuchi_open (and kuchi_open_ex with no flags) fail with KUCHI_ERR_NOT_TTY, the controlling-tty open does not */
void kuchi_fake_fail_enter_alt(int code);            /* kuchi_enter_alt returns code */
void kuchi_fake_fail_present(int nth, int code);     /* nth kuchi_present call (1-based) returns code */

/* ---- inspection ---- */
int  kuchi_fake_open_count(void);
int  kuchi_fake_close_count(void);
int  kuchi_fake_open_ex_count(void);               /* kuchi_open_ex calls (kuchi_fake_open_count counts only kuchi_open) */
int  kuchi_fake_last_open_flags(void);              /* flags of the last kuchi_open_ex (0 for NULL options), -1 if none */
int  kuchi_fake_enter_alt_count(void);
int  kuchi_fake_leave_alt_count(void);
int  kuchi_fake_poll_count(void);
int  kuchi_fake_last_poll_timeout(void);             /* timeout_ms of the last kuchi_poll */
int  kuchi_fake_is_open(void);                       /* opened and not closed */
int  kuchi_fake_in_alt(void);                        /* entered and not left */
size_t kuchi_fake_frame_count(void);
const char *kuchi_fake_frame(size_t i);              /* NUL-terminated copy; NULL if out of range */
size_t kuchi_fake_frame_len(size_t i);               /* bytes passed to kuchi_present */

/* The clock Chakai reads (internal, see src/chakai_internal.h): the fake's virtual time. */
int64_t chakai_clock_ms(void);

/*
 * Call log: space-separated tags in call order, e.g.
 *   "open alt present poll present poll unalt close"
 * Fake tags: open open_ex alt unalt close poll present. Tests append their own with
 * kuchi_fake_note().
 */
const char *kuchi_fake_log(void);
void kuchi_fake_note(const char *tag);

#endif /* KUCHI_FAKE_H */
