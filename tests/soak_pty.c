/*
 * Soak harness (Linux): runs tests/soak_app (a real Chakai program on the real Kuchi) inside a
 * pseudo-terminal for a configurable time, keeps it busy, samples the process's memory from
 * /proc/<pid>/status at a fixed interval and decides whether the memory curve is flat.
 *
 *   usage: soak_pty <soak_app> <seconds> [--sample S] [--tick-ms N] [--tolerance-kb K]
 *                   [--csv path] [--leak-bytes N --expect-leak]
 *
 * What it does for `seconds`: reads (and discards) everything the app draws so the app never
 * blocks on a full pty; sends a key every 100 ms; every `period` seconds (seconds/10, 3..60)
 * switches the app's big-frame mode on for one second and resizes the terminal (a cycle of three
 * sizes). Every S seconds (default 1 for runs up to 60 s, else 10) it records VmRSS, VmHWM and
 * VmData. At the end it asks the app to quit and checks that it exits 0 with the terminal modes
 * restored.
 *
 * Verdict: after a warm-up (the larger of 3 s and 10 % of the run) the samples are split in
 * thirds; the run is "flat" if median(RSS of the last third) - median(RSS of the first third) is
 * at most the tolerance (default 512 kB). The curve, the least-squares slope and the range are
 * always printed, so a human can judge the shape too. It also fails if the app stopped ticking
 * (fewer than a quarter of the expected frame ticks) or died early.
 *
 * Control run: `--leak-bytes N --expect-leak` makes the app leak N bytes per frame tick on purpose and
 * passes (exit 0) only if the memory-growth check, and nothing else, fails; it shows that the
 * harness can see a leak at all.
 *
 * Exit status: 0 pass, 1 fail, 2 usage / setup error.
 */
#define _DEFAULT_SOURCE
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pty.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/resource.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#define TAIL_KEEP (512u * 1024u)
#define MAX_SAMPLES 8192
#define FIRST_FRAME_TIMEOUT_MS 10000

typedef struct {
    double t_s;
    long   rss_kb, hwm_kb, data_kb;
    long   ticks;
    unsigned long long bytes;
} Sample;

static struct {
    int            master, slave;
    pid_t          pid;
    unsigned char  buf[2 * TAIL_KEEP];
    size_t         len;
    unsigned long long total;
    struct termios orig;
    int            reaped, status;
} S;

static Sample g_samples[MAX_SAMPLES];
static int    g_nsamples;
static int    g_failures;
static int    g_growth_failed; /* the memory-growth check failed (the only failure --expect-leak accepts) */

#define CHECK(cond, ...) \
    do { \
        if (!(cond)) { \
            g_failures++; \
            fprintf(stderr, "soak: CHECK FAILED: %s: ", #cond); \
            fprintf(stderr, "" __VA_ARGS__); \
            fputc('\n', stderr); \
        } \
    } while (0)

static int64_t now_ms(void)
{
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

/* ---- the pty ---- */

static int start_session(const char *app, const char *tick_arg, const char *leak_arg, int cols, int rows)
{
    struct winsize ws;

    memset(&S, 0, sizeof S);
    memset(&ws, 0, sizeof ws);
    ws.ws_col = (unsigned short)cols;
    ws.ws_row = (unsigned short)rows;
    if (openpty(&S.master, &S.slave, NULL, NULL, &ws) != 0) {
        perror("openpty");
        return -1;
    }
    if (tcgetattr(S.slave, &S.orig) != 0) {
        perror("tcgetattr");
        return -1;
    }
    S.pid = fork();
    if (S.pid < 0) {
        perror("fork");
        return -1;
    }
    if (S.pid == 0) {
        struct rlimit nocore = {0, 0};
        sigset_t none;

        close(S.master);
        setsid();
        if (ioctl(S.slave, TIOCSCTTY, 0) != 0) {
            _exit(125);
        }
        dup2(S.slave, 0);
        dup2(S.slave, 1);
        dup2(S.slave, 2);
        if (S.slave > 2) {
            close(S.slave);
        }
        sigemptyset(&none);
        sigprocmask(SIG_SETMASK, &none, NULL);
        setrlimit(RLIMIT_CORE, &nocore);
        setenv("TERM", "xterm-256color", 1);
        setenv("COLORTERM", "truecolor", 1);
        unsetenv("NO_COLOR");
        if (leak_arg != NULL) {
            setenv("ASAN_OPTIONS", "detect_leaks=0", 1); /* the leak is the point of this run */
        }
        execl(app, app, tick_arg, leak_arg != NULL ? leak_arg : "0", (char *)NULL);
        _exit(127);
    }
    return 0;
}

static void append_output(const unsigned char *p, size_t n)
{
    S.total += n;
    if (S.len + n > sizeof S.buf) { /* keep only the newest TAIL_KEEP bytes */
        size_t keep = S.len < TAIL_KEEP ? S.len : TAIL_KEEP;

        memmove(S.buf, S.buf + S.len - keep, keep);
        S.len = keep;
    }
    memcpy(S.buf + S.len, p, n);
    S.len += n;
}

/* Wait up to `ms` for output, then drain what is there (bounded work per call). */
static void pump(int ms)
{
    struct pollfd p;
    unsigned char tmp[65536];
    int rounds = 0;

    p.fd = S.master;
    p.events = POLLIN;
    while (rounds++ < 64) {
        p.revents = 0;
        if (poll(&p, 1, rounds == 1 ? ms : 0) <= 0 || !(p.revents & POLLIN)) {
            break;
        }
        {
            ssize_t n = read(S.master, tmp, sizeof tmp);

            if (n <= 0) {
                break;
            }
            append_output(tmp, (size_t)n);
        }
    }
}

/* The number after the last "ticks=" in the retained output, or -1. */
static long last_ticks(void)
{
    static const char key[] = "ticks=";
    size_t i;

    if (S.len < sizeof key) {
        return -1;
    }
    for (i = S.len - sizeof key + 1; i-- > 0;) {
        if (memcmp(S.buf + i, key, sizeof key - 1) == 0) {
            long v = 0;
            size_t j = i + sizeof key - 1;
            int digits = 0;

            while (j < S.len && S.buf[j] >= '0' && S.buf[j] <= '9') {
                v = v * 10 + (S.buf[j] - '0');
                j++;
                digits++;
            }
            if (digits > 0 && j < S.len) { /* a complete number, not cut at the buffer end */
                return v;
            }
        }
    }
    return -1;
}

static int output_contains(const char *needle)
{
    size_t nl = strlen(needle);
    size_t i;

    for (i = 0; i + nl <= S.len; i++) {
        if (memcmp(S.buf + i, needle, nl) == 0) {
            return 1;
        }
    }
    return 0;
}

static void send_keys(const char *s)
{
    size_t n = strlen(s);

    if (write(S.master, s, n) != (ssize_t)n) {
        perror("write master");
    }
}

static void set_size(int cols, int rows)
{
    struct winsize ws;

    memset(&ws, 0, sizeof ws);
    ws.ws_col = (unsigned short)cols;
    ws.ws_row = (unsigned short)rows;
    if (ioctl(S.master, TIOCSWINSZ, &ws) != 0) {
        perror("TIOCSWINSZ");
    }
}

static int child_alive(void)
{
    pid_t r;

    if (S.reaped) {
        return 0;
    }
    r = waitpid(S.pid, &S.status, WNOHANG);
    if (r == S.pid) {
        S.reaped = 1;
        return 0;
    }
    return 1;
}

static void finish_session(void)
{
    if (!S.reaped && S.pid > 0) {
        kill(S.pid, SIGKILL);
        waitpid(S.pid, &S.status, 0);
        S.reaped = 1;
    }
    close(S.master);
    close(S.slave);
}

static int termios_restored(void)
{
    struct termios now;

    if (tcgetattr(S.slave, &now) != 0) {
        return 0;
    }
    return now.c_iflag == S.orig.c_iflag && now.c_oflag == S.orig.c_oflag &&
           now.c_cflag == S.orig.c_cflag && now.c_lflag == S.orig.c_lflag &&
           memcmp(now.c_cc, S.orig.c_cc, sizeof now.c_cc) == 0;
}

/* ---- /proc sampling ---- */

static long status_field(const char *text, const char *name)
{
    const char *p = strstr(text, name);

    if (p == NULL) {
        return -1;
    }
    return strtol(p + strlen(name), NULL, 10);
}

static int sample_now(double t_s)
{
    char path[64];
    char text[8192];
    FILE *f;
    size_t n;
    Sample *s;

    if (g_nsamples >= MAX_SAMPLES) {
        return -1;
    }
    snprintf(path, sizeof path, "/proc/%ld/status", (long)S.pid);
    f = fopen(path, "r");
    if (f == NULL) {
        return -1;
    }
    n = fread(text, 1, sizeof text - 1, f);
    fclose(f);
    text[n] = '\0';
    s = &g_samples[g_nsamples];
    s->t_s = t_s;
    s->rss_kb = status_field(text, "VmRSS:");
    s->hwm_kb = status_field(text, "VmHWM:");
    s->data_kb = status_field(text, "VmData:");
    s->ticks = last_ticks();
    s->bytes = S.total;
    if (s->rss_kb < 0) {
        return -1;
    }
    printf("t=%7.1fs  rss=%7ld kB  hwm=%7ld kB  data=%7ld kB  ticks=%7ld  output=%10.1f MB\n", s->t_s,
           s->rss_kb, s->hwm_kb, s->data_kb, s->ticks, (double)s->bytes / (1024.0 * 1024.0));
    fflush(stdout);
    g_nsamples++;
    return 0;
}

/* ---- statistics ---- */

static int cmp_long(const void *a, const void *b)
{
    long x = *(const long *)a;
    long y = *(const long *)b;

    return (x > y) - (x < y);
}

static long median_rss(const Sample *s, int n)
{
    long v[MAX_SAMPLES];
    int i;

    for (i = 0; i < n; i++) {
        v[i] = s[i].rss_kb;
    }
    qsort(v, (size_t)n, sizeof v[0], cmp_long);
    return v[n / 2];
}

/* least-squares slope of rss over time, kB per minute */
static double slope_kb_per_min(const Sample *s, int n)
{
    double st = 0, sy = 0, stt = 0, sty = 0, d;
    int i;

    for (i = 0; i < n; i++) {
        st += s[i].t_s;
        sy += (double)s[i].rss_kb;
        stt += s[i].t_s * s[i].t_s;
        sty += s[i].t_s * (double)s[i].rss_kb;
    }
    d = (double)n * stt - st * st;
    return d == 0 ? 0 : 60.0 * ((double)n * sty - st * sy) / d;
}

static void write_csv(const char *path)
{
    FILE *f = fopen(path, "w");
    int i;

    if (f == NULL) {
        perror("csv");
        return;
    }
    fprintf(f, "t_s,rss_kb,hwm_kb,data_kb,ticks,output_bytes\n");
    for (i = 0; i < g_nsamples; i++) {
        fprintf(f, "%.1f,%ld,%ld,%ld,%ld,%llu\n", g_samples[i].t_s, g_samples[i].rss_kb,
                g_samples[i].hwm_kb, g_samples[i].data_kb, g_samples[i].ticks, g_samples[i].bytes);
    }
    fclose(f);
}

static void evaluate(int seconds, int tick_ms, long tolerance_kb)
{
    double warm = seconds / 10.0 > 3.0 ? seconds / 10.0 : 3.0;
    const Sample *post = NULL;
    int npost = 0;
    int third;
    int i;
    long base, fin, minv, maxv;
    long expected_ticks = (long)seconds * 1000 / tick_ms;
    long ticks_end = g_nsamples > 0 ? g_samples[g_nsamples - 1].ticks : -1;

    if (warm > seconds / 3.0) {
        warm = seconds / 3.0;
    }
    for (i = 0; i < g_nsamples; i++) {
        if (g_samples[i].t_s >= warm) {
            post = &g_samples[i];
            npost = g_nsamples - i;
            break;
        }
    }
    printf("soak: duration=%ds samples=%d warm-up=%.1fs measured=%d\n", seconds, g_nsamples, warm,
           npost);
    CHECK(npost >= 6, "only %d samples after the warm-up (need at least 6)", npost);
    if (npost >= 6) {
        third = npost / 3;
        base = median_rss(post, third);
        fin = median_rss(post + npost - third, third);
        minv = maxv = post[0].rss_kb;
        for (i = 1; i < npost; i++) {
            if (post[i].rss_kb < minv) {
                minv = post[i].rss_kb;
            }
            if (post[i].rss_kb > maxv) {
                maxv = post[i].rss_kb;
            }
        }
        printf("soak: RSS first-third median=%ld kB, last-third median=%ld kB, growth=%ld kB "
               "(tolerance %ld kB)\n",
               base, fin, fin - base, tolerance_kb);
        printf("soak: RSS range after warm-up=%ld..%ld kB, slope=%.2f kB/min, VmData first=%ld "
               "last=%ld kB\n",
               minv, maxv, slope_kb_per_min(post, npost), post[0].data_kb, post[npost - 1].data_kb);
        if (fin - base > tolerance_kb) {
            g_growth_failed = 1;
        }
        CHECK(fin - base <= tolerance_kb, "memory grew by %ld kB (limit %ld kB)", fin - base,
              tolerance_kb);
    }
    printf("soak: ticks at the end=%ld (expected about %ld)\n", ticks_end, expected_ticks);
    CHECK(ticks_end >= expected_ticks / 4, "the app stopped ticking (%ld of about %ld)", ticks_end,
          expected_ticks);
    if (g_nsamples >= 4) {
        CHECK(g_samples[g_nsamples - 1].ticks > g_samples[g_nsamples / 2].ticks,
              "no ticks in the second half of the run");
    }
}

static void usage(const char *argv0)
{
    fprintf(stderr,
            "usage: %s <soak_app> <seconds> [--sample S] [--tick-ms N] [--tolerance-kb K] "
            "[--csv path] [--leak-bytes N --expect-leak]\n",
            argv0);
}

int main(int argc, char **argv)
{
    const char *app;
    const char *csv = NULL;
    char tick_arg[16];
    char leak_arg[16];
    int leak_bytes = 0;
    int expect_leak = 0;
    int seconds;
    int sample_s = 0;
    int tick_ms = 20;
    long tolerance_kb = 512;
    int period_s;
    int64_t t0, next_key, next_sample, next_burst_on, burst_off_at = 0, next_resize;
    int size_ix = 0;
    int i;
    static const int sizes[3][2] = {{132, 43}, {100, 30}, {80, 24}};

    if (argc < 3) {
        usage(argv[0]);
        return 2;
    }
    app = argv[1];
    seconds = atoi(argv[2]);
    for (i = 3; i < argc; i++) {
        if (strcmp(argv[i], "--sample") == 0 && i + 1 < argc) {
            sample_s = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--tick-ms") == 0 && i + 1 < argc) {
            tick_ms = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--tolerance-kb") == 0 && i + 1 < argc) {
            tolerance_kb = atol(argv[++i]);
        } else if (strcmp(argv[i], "--leak-bytes") == 0 && i + 1 < argc) {
            leak_bytes = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--expect-leak") == 0) {
            expect_leak = 1;
        } else if (strcmp(argv[i], "--csv") == 0 && i + 1 < argc) {
            csv = argv[++i];
        } else {
            usage(argv[0]);
            return 2;
        }
    }
    if (seconds < 10 || tick_ms < 1 || tolerance_kb < 0) {
        fprintf(stderr, "soak: need seconds >= 10, tick-ms >= 1, tolerance-kb >= 0\n");
        return 2;
    }
    if (sample_s <= 0) {
        sample_s = seconds <= 60 ? 1 : 10;
    }
    period_s = seconds / 10 < 3 ? 3 : (seconds / 10 > 60 ? 60 : seconds / 10);
    snprintf(tick_arg, sizeof tick_arg, "%d", tick_ms);
    snprintf(leak_arg, sizeof leak_arg, "%d", leak_bytes);
    if (expect_leak && leak_bytes <= 0) {
        fprintf(stderr, "soak: --expect-leak needs --leak-bytes N\n");
        return 2;
    }

    printf("soak: %s for %d s, sample every %d s, burst/resize period %d s, tick %d ms\n", app,
           seconds, sample_s, period_s, tick_ms);
    if (start_session(app, tick_arg, leak_bytes > 0 ? leak_arg : NULL, 80, 24) != 0) {
        return 2;
    }

    /* wait for the first frame */
    {
        int64_t deadline = now_ms() + FIRST_FRAME_TIMEOUT_MS;

        while (last_ticks() < 0 && now_ms() < deadline && child_alive()) {
            pump(50);
        }
        if (last_ticks() < 0) {
            fprintf(stderr, "soak: the app drew no frame (is this a tty-capable environment?)\n");
            finish_session();
            return 1;
        }
    }

    t0 = now_ms();
    next_key = t0 + 100;
    next_sample = t0;
    next_burst_on = t0 + (int64_t)period_s * 500; /* first burst inside the warm-up */
    next_resize = t0 + (int64_t)period_s * 1000;
    while (now_ms() - t0 < (int64_t)seconds * 1000) {
        int64_t now = now_ms();

        pump(10);
        if (!child_alive()) {
            fprintf(stderr, "soak: the app exited early (status 0x%x)\n", S.status);
            g_failures++;
            break;
        }
        if (now >= next_key) {
            send_keys("x");
            next_key += 100;
        }
        if (now >= next_sample) {
            if (sample_now((double)(now - t0) / 1000.0) != 0) {
                fprintf(stderr, "soak: could not sample /proc/%ld/status\n", (long)S.pid);
                g_failures++;
                break;
            }
            next_sample += (int64_t)sample_s * 1000;
        }
        if (next_burst_on != 0 && now >= next_burst_on) {
            send_keys("b"); /* big frames on ... */
            burst_off_at = now + 1000;
            next_burst_on += (int64_t)period_s * 1000;
        }
        if (burst_off_at != 0 && now >= burst_off_at) {
            send_keys("b"); /* ... and off again after a second */
            burst_off_at = 0;
        }
        if (now >= next_resize) {
            set_size(sizes[size_ix % 3][0], sizes[size_ix % 3][1]);
            size_ix++;
            next_resize += (int64_t)period_s * 1000;
        }
    }

    if (g_failures == 0 && child_alive()) {
        int64_t end = now_ms();

        if (burst_off_at != 0) {
            send_keys("b"); /* make sure big mode is off for the last sample */
            pump(200);
        }
        sample_now((double)(end - t0) / 1000.0);
        evaluate(seconds, tick_ms, tolerance_kb);

        send_keys("q");
        {
            int64_t deadline = now_ms() + 10000;

            while (child_alive() && now_ms() < deadline) {
                pump(20);
            }
        }
        pump(0);
        CHECK(S.reaped, "the app did not exit after q");
        CHECK(S.reaped && WIFEXITED(S.status) && WEXITSTATUS(S.status) == 0, "exit status 0x%x",
              S.status);
        CHECK(output_contains("\x1b[?1049l"), "the alternate screen was not left");
        CHECK(output_contains("soak_app: ticks="), "no final statistics line from the app");
        CHECK(termios_restored(), "terminal modes were not restored");
        {
            const char *p = NULL;
            size_t k;

            for (k = 0; k + 15 <= S.len; k++) {
                if (memcmp(S.buf + k, "soak_app: ticks", 15) == 0) {
                    p = (const char *)S.buf + k;
                }
            }
            if (p != NULL) {
                printf("%.*s\n", (int)strcspn(p, "\r\n"), p);
            }
        }
    }
    if (csv != NULL) {
        write_csv(csv);
    }
    finish_session();
    if (expect_leak) {
        int saw_leak = g_growth_failed && g_failures == 1;

        printf("soak: control run (leaking %d bytes per tick on purpose): %s\n", leak_bytes,
               saw_leak ? "the leak was detected, as it should be"
                        : "the harness did NOT report exactly the expected leak");
        return saw_leak ? 0 : 1;
    }
    printf("soak: result %s\n", g_failures == 0 ? "PASS" : "FAIL");
    return g_failures == 0 ? 0 : 1;
}
