/* The Linux half of lx (session/lx.c), which runs a Linux program in the
 * Command Prompt.
 *
 *   lx-run STREAMS COLUMNSxROWS PROGRAM [ARGUMENT...]
 *
 * lx.exe runs it from beside itself, with a socket as its standard input. Wine
 * gives a Linux program neither its pipes (they are not files for Linux) nor
 * its consoles, and tells nobody how the program ended. So this starts PROGRAM,
 * looked up in PATH, and passes everything on in frames (lx.h).
 *
 * STREAMS has a letter each for the program's input, output and errors:
 *   t  the console: a pseudo-terminal, so that echo, Backspace, Ctrl+C and
 *      programs that ask for a password work as in a Linux terminal
 *   p  a file or a pipe: a pipe
 *   n  nothing: /dev/null
 *
 * When PROGRAM ends, so does lx, whatever PROGRAM left running. Keys that it
 * did not read go back to the console, where the next program finds them, as
 * on XP. When lx.exe goes away, PROGRAM gets a hangup, as from a terminal that
 * is closed. bridge-wm/build.sh builds this into .local/bridge/lx-run. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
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
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

#include "lx.h"

struct buffer
{
    char *data;
    size_t start, end, size;
};

/* With so much on its way to lx.exe, the program has to wait. */
#define OUTPUT_FULL (1 << 20)

static struct buffer to_socket, to_program, from_socket;
static int sock = -1, master = -1, slave = -1, input = -1, output = -1, errors = -1;
static int child_pipe[2] = {-1, -1};
static pid_t child;
static int keyboard;     /* the program's input is the pseudo-terminal */
static int input_ended;  /* close the pipe once to_program is empty */
static int quiet, breaks;

static size_t used(const struct buffer *b) { return b->end - b->start; }

static void add(struct buffer *b, const void *data, size_t size)
{
    if (b->start == b->end) b->start = b->end = 0;
    if (b->end + size > b->size)
    {
        memmove(b->data, b->data + b->start, used(b));
        b->end -= b->start;
        b->start = 0;
        if (b->end + size > b->size)
        {
            b->size = (b->end + size) * 2;
            if (!(b->data = realloc(b->data, b->size))) _exit(125);
        }
    }
    memcpy(b->data + b->end, data, size);
    b->end += size;
}

static void frame(char type, const void *data, uint32_t size)
{
    unsigned char header[LX_HEADER] = {type, size, size >> 8, size >> 16, size >> 24};
    add(&to_socket, header, sizeof(header));
    add(&to_socket, data, size);
}

static void number_frame(char type, uint32_t number)
{
    unsigned char bytes[4] = {number, number >> 8, number >> 16, number >> 24};
    frame(type, bytes, 4);
}

static void shut(int *fd)
{
    if (*fd != -1) close(*fd);
    *fd = -1;
}

/* lx.exe is gone, or its console window was closed. */
static void hang_up(void)
{
    if (child > 0)
    {
        kill(-child, SIGHUP);
        kill(-child, SIGCONT);
    }
    _exit(129);
}

/* Write what FD takes now: 0 if it takes no more, ever. */
static int flush(int fd, struct buffer *b)
{
    while (used(b))
    {
        ssize_t n = write(fd, b->data + b->start, used(b));
        if (n > 0) b->start += n;
        else if (n < 0 && errno == EINTR) continue;
        else return n < 0 && errno == EAGAIN;
    }
    return 1;
}

/* Whether Ctrl+Z is no key of the program's own: it reads lines (cat), or edits
 * them itself and leaves Ctrl+C and Ctrl+Z to the terminal (bc, python3). */
static int ctrl_z_is_free(void)
{
    struct termios t;
    return !tcgetattr(slave, &t) && (t.c_lflag & (ICANON | ISIG));
}

static void signal_program(int number)
{
    pid_t group = master == -1 ? -1 : tcgetpgrp(master);
    kill(group > 1 ? -group : -child, number);
}

static void resize(const char *text, size_t size)
{
    char copy[32];
    struct winsize w = {0};
    unsigned columns, rows;

    if (size >= sizeof(copy)) return;
    memcpy(copy, text, size);
    copy[size] = 0;
    if (sscanf(copy, "%ux%u", &columns, &rows) != 2 || !columns || !rows) return;
    w.ws_col = columns > 1000 ? 1000 : columns;
    w.ws_row = rows > 1000 ? 1000 : rows;
    if (master != -1) ioctl(master, TIOCSWINSZ, &w);
}

static void take_frame(char type, char *data, size_t size)
{
    size_t i;

    switch (type)
    {
    case LX_INPUT:
        /* Ctrl+Z ends the input in the Command Prompt, Ctrl+D in Linux. */
        if (keyboard && memchr(data, 0x1a, size) && ctrl_z_is_free())
            for (i = 0; i < size; i++) if (data[i] == 0x1a) data[i] = 0x04;
        if (keyboard || input != -1) add(&to_program, data, size);
        else number_frame(LX_TAKEN, size); /* it closed its input: gone, as in a pipe */
        break;
    case LX_INPUT_END: input_ended = 1; break;
    case LX_SIZE: resize(data, size); break;
    case LX_INTERRUPT: signal_program(SIGINT); break;
    case LX_BREAK: signal_program(breaks++ ? SIGKILL : SIGTERM); break;
    case LX_QUIET: quiet = 1; break;
    }
}

static void read_socket(void)
{
    char bytes[65536];
    ssize_t n;

    while ((n = read(sock, bytes, sizeof(bytes))) > 0) add(&from_socket, bytes, n);
    if (!n || (errno != EAGAIN && errno != EINTR)) hang_up();
    while (used(&from_socket) >= LX_HEADER)
    {
        unsigned char *b = (unsigned char *)from_socket.data + from_socket.start;
        size_t size = b[1] | b[2] << 8 | b[3] << 16 | (size_t)b[4] << 24;
        if (size > LX_FRAME) hang_up();
        if (used(&from_socket) < LX_HEADER + size) break;
        take_frame(b[0], (char *)b + LX_HEADER, size);
        from_socket.start += LX_HEADER + size;
    }
}

static void write_program(void)
{
    int *fd = keyboard ? &master : &input;
    size_t before = used(&to_program);

    if (*fd != -1 && !flush(*fd, &to_program))
    {
        to_program.start = to_program.end = 0;
        if (!keyboard) shut(&input);
    }
    if (before != used(&to_program)) number_frame(LX_TAKEN, before - used(&to_program));
    if (input_ended && !keyboard && !used(&to_program)) shut(&input);
}

/* Pass on what the program wrote. */
static void read_program(int *fd, char type)
{
    char bytes[LX_FRAME];
    ssize_t n = read(*fd, bytes, sizeof(bytes));

    if (n > 0) frame(type, bytes, n);
    else if (!n || (errno != EAGAIN && errno != EINTR)) shut(fd);
}

/* Wait for what there is to do, for TIMEOUT ms at most, and do it: whether there was something. */
static int turn(int timeout)
{
    struct pollfd p[6];
    int ready, full = used(&to_socket) > OUTPUT_FULL;

    p[0] = (struct pollfd){sock, POLLIN | (used(&to_socket) ? POLLOUT : 0), 0};
    p[1] = (struct pollfd){child_pipe[0], POLLIN, 0};
    p[2] = (struct pollfd){master, (full ? 0 : POLLIN) | (keyboard && used(&to_program) ? POLLOUT : 0), 0};
    p[3] = (struct pollfd){used(&to_program) ? input : -1, POLLOUT, 0};
    p[4] = (struct pollfd){full ? -1 : output, POLLIN, 0};
    p[5] = (struct pollfd){full ? -1 : errors, POLLIN, 0};
    if ((ready = poll(p, 6, timeout)) <= 0) return ready;
    if (p[0].revents & ~POLLOUT) read_socket();
    if (p[2].revents & POLLOUT || p[3].revents || (input_ended && input != -1)) write_program();
    if (p[2].revents & ~POLLOUT && !full && master != -1) read_program(&master, LX_TERMINAL);
    if (p[4].revents && output != -1) read_program(&output, LX_OUTPUT);
    if (p[5].revents && errors != -1) read_program(&errors, LX_ERROR);
    if (used(&to_socket) && !flush(sock, &to_socket)) hang_up();
    return ready;
}

/* The keys that the program was given and did not read: those still in the
 * pseudo-terminal, then those that did not get that far. */
static void return_keys(void)
{
    struct termios t;
    char bytes[4096];
    ssize_t n;

    if (!keyboard || slave == -1) return;
    if (!tcgetattr(slave, &t))
    {
        t.c_lflag &= ~(ICANON | ECHO | ISIG);
        t.c_cc[VMIN] = 0;
        t.c_cc[VTIME] = 0;
        tcsetattr(slave, TCSANOW, &t);
        while (poll(&(struct pollfd){slave, POLLIN, 0}, 1, 10) == 1 &&
               (n = read(slave, bytes, sizeof(bytes))) > 0) frame(LX_UNREAD, bytes, n);
    }
    for (; used(&to_program); to_program.start += n)
    {
        n = used(&to_program) > LX_FRAME ? LX_FRAME : (ssize_t)used(&to_program);
        frame(LX_UNREAD, to_program.data + to_program.start, n);
    }
}

static void child_ended(int number)
{
    int saved = errno;
    (void)number;
    if (write(child_pipe[1], "", 1) < 0) { /* it is full: enough */ }
    errno = saved;
}

/* PROGRAM's side: does not return. */
static void run(const char *streams, char **argv, int in, int out, int err)
{
    int fds[3] = {in, out, err}, i, code;

    setsid();
    if (slave != -1) ioctl(slave, TIOCSCTTY, 0);
    for (i = 0; i < 3; i++)
    {
        if (streams[i] == 't') fds[i] = slave;
        if (fds[i] == -1) fds[i] = open("/dev/null", O_RDWR);
        /* Out of the way of 0 to 2, which are written below. */
        fds[i] = fcntl(fds[i], F_DUPFD_CLOEXEC, 10);
    }
    for (i = 0; i < 3; i++) dup2(fds[i], i);
    signal(SIGPIPE, SIG_DFL);
    execvp(argv[0], argv);
    code = errno == ENOENT ? 127 : 126;
    if (errno == ENOENT)
        dprintf(2, "'%s' is not recognized as a Linux command or program.\n", argv[0]);
    else dprintf(2, "'%s' cannot be started: %s.\n", argv[0], strerror(errno));
    _exit(code);
}

int main(int argc, char **argv)
{
    int in[2] = {-1, -1}, out[2] = {-1, -1}, err[2] = {-1, -1}, status = 0, null, i;
    const char *streams = argc > 3 ? argv[1] : "";
    struct sigaction action = {.sa_handler = child_ended, .sa_flags = SA_RESTART | SA_NOCLDSTOP};
    long left;

    if (strlen(streams) != 3 || strspn(streams, "tpn") != 3)
    {
        fputs("usage: lx-run STREAMS COLUMNSxROWS PROGRAM [ARGUMENT...]\n\nRuns PROGRAM for lx.exe, which is at the "
              "other end of the socket that is standard input.\n", stderr);
        return 2;
    }
    /* The XP session's debug channels are for its own logs, not for Linux programs. */
    unsetenv("WINEDEBUG");
    /* What Wine set to be ignored, and may have blocked, is not for the program. */
    for (i = 1; i < 32; i++) signal(i, SIG_DFL);
    sigprocmask(SIG_SETMASK, &(sigset_t){0}, NULL);
    signal(SIGPIPE, SIG_IGN);

    sock = fcntl(0, F_DUPFD_CLOEXEC, 10);
    null = open("/dev/null", O_RDWR | O_CLOEXEC);
    if (sock == -1 || null == -1 || pipe2(child_pipe, O_CLOEXEC | O_NONBLOCK)) return 125;
    dup2(null, 0);
    dup2(null, 1);
    fcntl(sock, F_SETFL, fcntl(sock, F_GETFL) | O_NONBLOCK);

    if (strchr(streams, 't'))
    {
        struct termios t;
        if (openpty(&master, &slave, NULL, NULL, NULL)) return 125;
        fcntl(master, F_SETFD, FD_CLOEXEC);
        fcntl(slave, F_SETFD, FD_CLOEXEC);
        fcntl(master, F_SETFL, O_NONBLOCK);
        tcgetattr(slave, &t);
        t.c_iflag |= IUTF8;
        t.c_cc[VSUSP] = _POSIX_VDISABLE; /* nobody could bring a stopped program back */
        tcsetattr(slave, TCSANOW, &t);
        resize(argv[2], strlen(argv[2]));
        /* The console knows no escape sequences. */
        setenv("TERM", "dumb", 1);
    }
    keyboard = streams[0] == 't';
    if ((streams[0] == 'p' && pipe2(in, O_CLOEXEC)) || (streams[1] == 'p' && pipe2(out, O_CLOEXEC)) ||
        (streams[2] == 'p' && pipe2(err, O_CLOEXEC))) return 125;
    input = in[1];
    output = out[0];
    errors = err[0];
    if (input != -1) fcntl(input, F_SETFL, O_NONBLOCK);
    if (output != -1) fcntl(output, F_SETFL, O_NONBLOCK);
    if (errors != -1) fcntl(errors, F_SETFL, O_NONBLOCK);

    sigaction(SIGCHLD, &action, NULL);
    if (!(child = fork()))
    {
        signal(SIGCHLD, SIG_DFL);
        run(streams, argv + 3, in[0], out[1], err[1]);
    }
    if (child == -1) return 125;
    shut(&in[0]);
    shut(&out[1]);
    shut(&err[1]);

    while (waitpid(child, &status, WNOHANG) != child)
    {
        char bytes[16];
        while (read(child_pipe[0], bytes, sizeof(bytes)) > 0) {}
        if (waitpid(child, &status, WNOHANG) == child) break;
        turn(-1);
    }
    /* No more keys, please; then those that were not read go back. */
    shut(&child_pipe[0]);
    shut(&input);
    frame(LX_ENDED, NULL, 0);
    while (!quiet)
    {
        struct pollfd p = {sock, POLLIN | (used(&to_socket) ? POLLOUT : 0), 0};
        if (poll(&p, 1, -1) < 0) continue;
        if (p.revents & ~POLLOUT) read_socket();
        if (!flush(sock, &to_socket)) hang_up();
    }
    return_keys();
    shut(&slave);
    keyboard = 0;
    to_program.start = to_program.end = 0;
    /* What the program had written. The pseudo-terminal passes it on with a
     * delay, and ends (EIO) when nobody holds it. A process that PROGRAM left
     * behind may: then 100 ms without a word are the end, and so are more bytes
     * than a pipe holds. Only a reader that is slow (more) is waited for. */
    for (left = 1 << 20; left > 0 && (master != -1 || output != -1 || errors != -1);)
    {
        size_t before = used(&to_socket);
        int blocked = before > OUTPUT_FULL;
        if (!turn(blocked ? -1 : 100) && !blocked) break;
        if (used(&to_socket) > before) left -= used(&to_socket) - before;
    }
    number_frame(LX_STATUS, WIFSIGNALED(status) ? 128 + WTERMSIG(status) : WEXITSTATUS(status));
    fcntl(sock, F_SETFL, fcntl(sock, F_GETFL) & ~O_NONBLOCK);
    flush(sock, &to_socket);
    return 0;
}
