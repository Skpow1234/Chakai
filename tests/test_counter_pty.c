/*
 * Integration test (label: integration, Linux): runs examples/counter inside a
 * pseudo-terminal that this test creates, sends keys and a resize, and checks what
 * the demo drew, its exit status, and that the terminal modes are restored.
 *
 * Deterministic by construction: every step waits for specific output (bounded by
 * a generous timeout) before sending the next input; nothing relies on sleeping.
 *
 * usage: test_counter_pty <path-to-counter> <scenario>
 *   scenarios: keys_and_resize, quit_esc, quit_ctrl_c, not_a_tty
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

static int g_failures;

#define CHECK(cond) \
    do { \
        if (!(cond)) { \
            g_failures++; \
            fprintf(stderr, "%s:%d: CHECK FAILED: %s\n", __FILE__, __LINE__, #cond); \
        } \
    } while (0)

typedef struct {
    int            master;
    int            slave; /* kept open by the parent: stable termios view, no EIO */
    pid_t          pid;
    unsigned char  buf[1 << 18];
    size_t         len;
    size_t         mark;  /* expectations match after this offset, in order */
    struct termios orig;
    int            reaped;
    int            status;
} Session;

static Session S;
static const char *g_demo;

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

static int start(int cols, int rows)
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
        execl(g_demo, g_demo, (char *)NULL);
        _exit(127);
    }
    return 0;
}

static void pump(int ms)
{
    struct pollfd p;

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

/* Wait (bounded) until `needle` shows up after the previous match. */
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
            fprintf(stderr, "  timed out waiting for output: \"%s\"\n", needle);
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

static int wait_exit(void)
{
    const int64_t deadline = now_ms() + EXPECT_TIMEOUT_MS;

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
            return 0;
        }
        pump(20);
    }
    while (S.len < sizeof S.buf) { /* collect output written just before exit */
        size_t before = S.len;

        pump(0);
        if (S.len == before) {
            break;
        }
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

static int termios_is_raw(void)
{
    struct termios now;

    if (tcgetattr(S.slave, &now) != 0) {
        return 0;
    }
    return (now.c_lflag & (ICANON | ECHO | ISIG)) == 0 && (now.c_iflag & ICRNL) == 0;
}

/* Spawn, wait for the alt screen and the first frame, check that input is raw. */
static int start_and_wait_first_frame(void)
{
    if (start(80, 24) != 0) {
        return 0;
    }
    if (!expect(ALT_ENTER) || !expect("Count: 0\x1b[K") || !expect("Size: 80x24\x1b[K")) {
        return 0;
    }
    CHECK(termios_is_raw());
    return 1;
}

static void check_clean_exit(void)
{
    CHECK(wait_exit());
    CHECK(WIFEXITED(S.status) && WEXITSTATUS(S.status) == 0);
    CHECK(termios_restored());
}

static void scenario_keys_and_resize(void)
{
    struct winsize ws;

    if (!start_and_wait_first_frame()) {
        CHECK(0);
        finish_session();
        return;
    }
    send_keys("+");
    CHECK(expect("Count: 1\x1b[K"));
    send_keys("+");
    CHECK(expect("Count: 2\x1b[K"));
    send_keys("-");
    CHECK(expect("Count: 1\x1b[K"));
    send_keys("\x1b[A"); /* Up arrow */
    CHECK(expect("Count: 2\x1b[K"));

    memset(&ws, 0, sizeof ws);
    ws.ws_col = 100;
    ws.ws_row = 30;
    CHECK(ioctl(S.master, TIOCSWINSZ, &ws) == 0); /* the kernel raises SIGWINCH */
    CHECK(expect("Size: 100x30\x1b[K"));

    send_keys("q");
    CHECK(expect(ALT_LEAVE));
    CHECK(expect("counter: final count 2")); /* printed on the main screen after leaving */
    check_clean_exit();
    finish_session();
}

static void scenario_quit_key(const char *keys)
{
    if (!start_and_wait_first_frame()) {
        CHECK(0);
        finish_session();
        return;
    }
    send_keys(keys);
    CHECK(expect(ALT_LEAVE));
    CHECK(expect("counter: final count 0"));
    check_clean_exit();
    finish_session();
}

static void scenario_not_a_tty(void)
{
    int fds[2];
    pid_t pid;
    char out[512];
    size_t len = 0;
    int status = 0;

    if (pipe(fds) != 0) {
        CHECK(0);
        return;
    }
    pid = fork();
    if (pid == 0) {
        int devnull = open("/dev/null", O_RDONLY);

        dup2(devnull, 0);
        dup2(fds[1], 1);
        dup2(fds[1], 2);
        close(fds[0]);
        close(fds[1]);
        execl(g_demo, g_demo, (char *)NULL);
        _exit(127);
    }
    close(fds[1]);
    for (;;) {
        ssize_t n = read(fds[0], out + len, sizeof out - 1 - len);

        if (n <= 0) {
            break;
        }
        len += (size_t)n;
    }
    out[len] = '\0';
    close(fds[0]);
    waitpid(pid, &status, 0);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 1);
    CHECK(strstr(out, "cannot open the terminal") != NULL);
    CHECK(strstr(out, "\x1b[") == NULL); /* no escape sequences written to a non-tty */
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "usage: %s <counter> <scenario>\n", argv[0]);
        return 2;
    }
    g_demo = argv[1];
    if (strcmp(argv[2], "keys_and_resize") == 0) {
        scenario_keys_and_resize();
    } else if (strcmp(argv[2], "quit_esc") == 0) {
        scenario_quit_key("\x1b");
    } else if (strcmp(argv[2], "quit_ctrl_c") == 0) {
        scenario_quit_key("\x03");
    } else if (strcmp(argv[2], "not_a_tty") == 0) {
        scenario_not_a_tty();
    } else {
        fprintf(stderr, "unknown scenario %s\n", argv[2]);
        return 2;
    }
    if (g_failures != 0) {
        fprintf(stderr, "test_counter_pty %s: %d checks FAILED\n", argv[2], g_failures);
        return 1;
    }
    printf("test_counter_pty %s: ok\n", argv[2]);
    return 0;
}
