/*
 * Integration test (label: integration, Linux) for the controlling-terminal option (v0.3.1):
 * runs tests/pipe_app.c through chakai_run_ex on the REAL Kuchi, with stdin and stdout
 * redirected from / to pipes (the `cmd | app` case) and a pseudo-terminal as the process's
 * controlling terminal. It checks that the UI appears on the pty, that input comes from the pty,
 * that stdout carries nothing but the app's own result line, and that the terminal modes are
 * restored. Two more scenarios cover the failure paths (default mode on pipes; no controlling
 * terminal at all).
 *
 * Deterministic by construction: every step waits for specific output (bounded by a generous
 * timeout) before sending the next input; nothing relies on sleeping.
 *
 * usage: test_pipe_pty <path-to-pipe_app> <scenario>
 *   scenarios: ui_on_the_controlling_terminal, default_mode_fails_on_pipes, no_controlling_terminal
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

#define EXPECT_TIMEOUT_MS 8000
#define ALT_ENTER "\x1b[?1049h"
#define ALT_LEAVE "\x1b[?1049l"
#define PIPED_TEXT "hello pipe\n" /* 11 bytes */

static int g_failures;

#define CHECK(cond) \
    do { \
        if (!(cond)) { \
            g_failures++; \
            fprintf(stderr, "%s:%d: CHECK FAILED: %s\n", __FILE__, __LINE__, #cond); \
        } \
    } while (0)

typedef struct {
    int            master;   /* -1 when the scenario has no pty */
    int            slave;    /* kept open by the parent: stable termios view, no EIO */
    pid_t          pid;
    unsigned char  buf[1 << 16];
    size_t         len;
    size_t         mark;     /* expectations match after this offset, in order */
    struct termios orig;
    int            reaped;
    int            status;
    char           out[1024]; /* what the app wrote to its stdout (a pipe) */
    char           err[1024]; /* ... and to its stderr (another pipe) */
} Session;

static Session S;
static const char *g_app;
static int g_out_fd = -1; /* read ends of the app's stdout / stderr pipes, until collected */
static int g_err_fd = -1;

static int64_t now_ms(void)
{
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static void dump_tail(void)
{
    size_t i = S.len > 400 ? S.len - 400 : 0;

    fprintf(stderr, "  last output bytes: ");
    for (; i < S.len; i++) {
        unsigned char c = S.buf[i];

        if (c >= 0x20 && c < 0x7F) {
            fputc(c, stderr);
        } else {
            fprintf(stderr, "\\x%02x", c);
        }
    }
    fputc('\n', stderr);
}

/*
 * Spawn the app in a new session with stdin = a pipe that already holds `input` (closed, so EOF
 * follows), stdout and stderr = pipes the parent reads at the end. With `with_pty` the slave side
 * of a new pty becomes the controlling terminal; without it the session has none.
 */
static int start(const char *mode, int with_pty, const char *input)
{
    int in_p[2];
    int out_p[2];
    int err_p[2];
    size_t ilen = strlen(input);
    struct winsize ws;

    memset(&S, 0, sizeof S);
    S.master = -1;
    S.slave = -1;
    memset(&ws, 0, sizeof ws);
    ws.ws_col = 80;
    ws.ws_row = 24;
    if (with_pty) {
        if (openpty(&S.master, &S.slave, NULL, NULL, &ws) != 0) {
            perror("openpty");
            return -1;
        }
        if (tcgetattr(S.slave, &S.orig) != 0) {
            perror("tcgetattr");
            return -1;
        }
    }
    if (pipe(in_p) != 0 || pipe(out_p) != 0 || pipe(err_p) != 0) {
        perror("pipe");
        return -1;
    }
    if (write(in_p[1], input, ilen) != (ssize_t)ilen) {
        perror("write stdin pipe");
        return -1;
    }
    close(in_p[1]); /* EOF after the data */

    S.pid = fork();
    if (S.pid < 0) {
        perror("fork");
        return -1;
    }
    if (S.pid == 0) {
        struct rlimit nocore = {0, 0};
        sigset_t none;

        if (S.master >= 0) {
            close(S.master);
        }
        setsid();
        if (S.slave >= 0 && ioctl(S.slave, TIOCSCTTY, 0) != 0) {
            _exit(125);
        }
        dup2(in_p[0], 0);
        dup2(out_p[1], 1);
        dup2(err_p[1], 2);
        close(in_p[0]);
        close(out_p[0]);
        close(out_p[1]);
        close(err_p[0]);
        close(err_p[1]);
        if (S.slave >= 0) {
            close(S.slave);
        }
        sigemptyset(&none);
        sigprocmask(SIG_SETMASK, &none, NULL);
        setrlimit(RLIMIT_CORE, &nocore);
        setenv("TERM", "xterm-256color", 1);
        setenv("COLORTERM", "truecolor", 1);
        unsetenv("NO_COLOR");
        execl(g_app, g_app, mode, (char *)NULL);
        _exit(127);
    }
    close(in_p[0]);
    close(out_p[1]);
    close(err_p[1]);
    /* keep the read ends: the output is collected after the app exits */
    S.out[0] = '\0';
    S.err[0] = '\0';
    g_out_fd = out_p[0];
    g_err_fd = err_p[0];
    return 0;
}

static void pump(int ms)
{
    struct pollfd p;

    if (S.master < 0) {
        return;
    }
    p.fd = S.master;
    p.events = POLLIN;
    p.revents = 0;
    if (poll(&p, 1, ms) > 0 && (p.revents & POLLIN) && S.len < sizeof S.buf) {
        ssize_t n = read(S.master, S.buf + S.len, sizeof S.buf - S.len);

        if (n > 0) {
            S.len += (size_t)n;
        }
    }
}

static int find_from(const char *needle, size_t from, size_t *pos)
{
    size_t nl = strlen(needle);
    size_t i;

    if (S.len < nl) {
        return 0;
    }
    for (i = from; i + nl <= S.len; i++) {
        if (memcmp(S.buf + i, needle, nl) == 0) {
            *pos = i;
            return 1;
        }
    }
    return 0;
}

/* Wait (bounded) until `needle` shows up on the terminal after the previous match. */
static int expect(const char *needle)
{
    const int64_t deadline = now_ms() + EXPECT_TIMEOUT_MS;
    size_t pos;

    for (;;) {
        if (find_from(needle, S.mark, &pos)) {
            S.mark = pos + strlen(needle);
            return 1;
        }
        if (now_ms() >= deadline) {
            fprintf(stderr, "  timed out waiting for terminal output: \"%s\"\n", needle);
            dump_tail();
            return 0;
        }
        pump(50);
    }
}

static void send_keys(const char *s)
{
    size_t n = strlen(s);

    if (write(S.master, s, n) != (ssize_t)n) {
        perror("write master");
    }
}

static void drain_fd(int fd, char *dst, size_t cap)
{
    size_t len = 0;

    if (fd < 0) {
        return;
    }
    while (len + 1 < cap) {
        ssize_t n = read(fd, dst + len, cap - 1 - len);

        if (n <= 0) {
            break;
        }
        len += (size_t)n;
    }
    dst[len] = '\0';
    close(fd);
}

static int wait_exit(void)
{
    const int64_t deadline = now_ms() + EXPECT_TIMEOUT_MS;
    int ok = 1;

    while (!S.reaped) {
        pid_t r = waitpid(S.pid, &S.status, WNOHANG);

        if (r == S.pid) {
            S.reaped = 1;
            break;
        }
        if (now_ms() >= deadline) {
            fprintf(stderr, "  child did not exit; killing it\n");
            kill(S.pid, SIGKILL);
            waitpid(S.pid, &S.status, 0);
            S.reaped = 1;
            ok = 0;
            break;
        }
        if (S.master >= 0) {
            pump(20);
        } else {
            struct timespec nap = {0, 20 * 1000 * 1000};

            nanosleep(&nap, NULL);
        }
    }
    while (S.master >= 0 && S.len < sizeof S.buf) { /* collect output written just before exit */
        size_t before = S.len;

        pump(0);
        if (S.len == before) {
            break;
        }
    }
    drain_fd(g_out_fd, S.out, sizeof S.out);
    drain_fd(g_err_fd, S.err, sizeof S.err);
    g_out_fd = g_err_fd = -1;
    return ok;
}

static void finish_session(void)
{
    if (!S.reaped && S.pid > 0) {
        kill(S.pid, SIGKILL);
        waitpid(S.pid, &S.status, 0);
        S.reaped = 1;
    }
    if (g_out_fd >= 0) {
        close(g_out_fd);
    }
    if (g_err_fd >= 0) {
        close(g_err_fd);
    }
    g_out_fd = g_err_fd = -1;
    if (S.master >= 0) {
        close(S.master);
    }
    if (S.slave >= 0) {
        close(S.slave);
    }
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

static int termios_is_raw(void)
{
    struct termios now;

    if (tcgetattr(S.slave, &now) != 0) {
        return 0;
    }
    return (now.c_lflag & (ICANON | ECHO | ISIG)) == 0 && (now.c_iflag & ICRNL) == 0;
}

/* `cmd | app`: stdin and stdout are pipes, the UI must use the pty (the controlling terminal). */
static void scenario_ui_on_the_controlling_terminal(void)
{
    if (start("tty", 1, PIPED_TEXT) != 0) {
        CHECK(0);
        finish_session();
        return;
    }
    if (!expect(ALT_ENTER) || !expect("Piped bytes: 11\x1b[K") || !expect("Keys: 0\x1b[K")) {
        CHECK(0);
        finish_session();
        return;
    }
    CHECK(termios_is_raw()); /* Kuchi put the pty (not stdin) in raw mode */
    CHECK(expect("Ticks: 1\x1b[K")); /* the start-up command's tick arrived with no key pressed */
    send_keys("x"); /* input comes from the pty even though stdin is a pipe at EOF */
    CHECK(expect("Keys: 1\x1b[K"));
    send_keys("q");
    CHECK(expect(ALT_LEAVE));
    CHECK(wait_exit());
    CHECK(WIFEXITED(S.status) && WEXITSTATUS(S.status) == 0);
    CHECK(termios_restored());
    CHECK(strcmp(S.out, "pipe_app: bytes=11 keys=1 ticks=1\n") == 0); /* the app's own output only */
    CHECK(strchr(S.out, '\x1b') == NULL);                              /* no UI on stdout */
    CHECK(S.err[0] == '\0');
    finish_session();
}

/* The default mode keeps needing stdin and stdout to be terminals: with pipes it fails cleanly. */
static void scenario_default_mode_fails_on_pipes(void)
{
    size_t where = 0;

    if (start("default", 1, PIPED_TEXT) != 0) {
        CHECK(0);
        finish_session();
        return;
    }
    CHECK(wait_exit());
    CHECK(WIFEXITED(S.status) && WEXITSTATUS(S.status) == 1);
    CHECK(strstr(S.err, "cannot open the terminal") != NULL);
    CHECK(S.out[0] == '\0');
    CHECK(find_from(ALT_ENTER, 0, &where) == 0); /* nothing was drawn on the pty */
    CHECK(termios_restored());
    finish_session();
}

/* No controlling terminal at all: chakai_run_ex returns the error, the process is not exited by Chakai. */
static void scenario_no_controlling_terminal(void)
{
    if (start("tty", 0, PIPED_TEXT) != 0) {
        CHECK(0);
        finish_session();
        return;
    }
    CHECK(wait_exit());
    CHECK(WIFEXITED(S.status) && WEXITSTATUS(S.status) == 1); /* the app saw the error and chose to exit */
    CHECK(strstr(S.err, "cannot open the terminal") != NULL);
    CHECK(S.out[0] == '\0');
    CHECK(strchr(S.out, '\x1b') == NULL);
    finish_session();
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "usage: %s <pipe_app> <scenario>\n", argv[0]);
        return 2;
    }
    g_app = argv[1];
    if (strcmp(argv[2], "ui_on_the_controlling_terminal") == 0) {
        scenario_ui_on_the_controlling_terminal();
    } else if (strcmp(argv[2], "default_mode_fails_on_pipes") == 0) {
        scenario_default_mode_fails_on_pipes();
    } else if (strcmp(argv[2], "no_controlling_terminal") == 0) {
        scenario_no_controlling_terminal();
    } else {
        fprintf(stderr, "unknown scenario %s\n", argv[2]);
        return 2;
    }
    if (g_failures != 0) {
        fprintf(stderr, "test_pipe_pty %s: %d checks FAILED\n", argv[2], g_failures);
        return 1;
    }
    printf("test_pipe_pty %s: ok\n", argv[2]);
    return 0;
}
