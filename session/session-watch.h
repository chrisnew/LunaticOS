/* The session a resident helper belongs to, seen from its IPC directory:
 * shared by the tray host (bridge-wm/tray.c) and the notification host
 * (session/notify.c), which both own a bus name that must not outlive the
 * session.
 *
 * - supervisor.pid: written by session/supervisor.c before it starts any
 *   helper. session_end_quits() opens a pidfd on that process and quits the
 *   helper's main loop when it ends, however it ends (a crash, SIGKILL): an
 *   event, so an idle helper never wakes for it. The supervisor ends its
 *   helpers itself at a log off; this covers a supervisor that could not.
 * - proxy.lock: the proxy holds its first byte while it runs.
 *
 * A header of static inline functions (an unused one brings no warning), so
 * that both helpers' builds stay one source file each. */
#ifndef W4W_SESSION_WATCH_H
#define W4W_SESSION_WATCH_H

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/pidfd.h>
#include <unistd.h>

#include <glib.h>
#include <glib-unix.h>

/* The PID in IPC/supervisor.pid, or 0 if there is none. */
static inline pid_t session_supervisor(const char *ipc)
{
    char *path = g_build_filename(ipc, "supervisor.pid", NULL), *text = NULL, *end;
    long pid = 0;
    if (g_file_get_contents(path, &text, NULL, NULL))
    {
        pid = strtol(text, &end, 10);
        if (end == text || pid <= 0 || pid > INT_MAX) pid = 0;
    }
    g_free(text);
    g_free(path);
    return (pid_t)pid;
}

/* Whether the supervisor named in IPC/supervisor.pid still runs. */
static inline gboolean session_supervisor_alive(const char *ipc)
{
    pid_t pid = session_supervisor(ipc);
    return pid > 0 && (kill(pid, 0) == 0 || errno == EPERM);
}

/* Whether that session's proxy still holds proxy.lock (a POSIX lock under
 * wineserver's lock file). */
static inline gboolean session_proxy_running(const char *ipc)
{
    char *path = g_build_filename(ipc, "proxy.lock", NULL);
    struct flock lock = {0};
    gboolean running = FALSE;
    int fd = open(path, O_RDWR | O_CLOEXEC);
    if (fd >= 0)
    {
        lock.l_type = F_WRLCK;
        lock.l_whence = SEEK_SET;
        if (fcntl(fd, F_GETLK, &lock) == 0 && lock.l_type != F_UNLCK) running = TRUE;
        close(fd);
    }
    g_free(path);
    return running;
}

static inline gboolean session_ended(gint fd, GIOCondition condition, gpointer loop)
{
    (void)fd, (void)condition;
    fprintf(stderr, "the session's supervisor has ended; exiting\n");
    g_main_loop_quit(loop);
    return G_SOURCE_REMOVE;
}

/* Quit LOOP when the session's supervisor ends. FALSE if it has already
 * ended (the caller should exit); TRUE otherwise, also when there is no
 * supervisor.pid to watch (a test, or a helper started by hand). */
static inline gboolean session_end_quits(const char *ipc, GMainLoop *loop)
{
    pid_t pid = session_supervisor(ipc);
    int fd;
    if (!pid) return TRUE;
    if ((fd = pidfd_open(pid, 0)) < 0)
    {
        if (errno == ESRCH)
        {
            fprintf(stderr, "the session's supervisor %d has ended; exiting\n", (int)pid);
            return FALSE;
        }
        fprintf(stderr, "pidfd_open %d: %s; the session's end is not watched\n", (int)pid, g_strerror(errno));
        return TRUE;
    }
    g_unix_fd_add(fd, G_IO_IN, session_ended, loop);
    return TRUE;
}

#endif
