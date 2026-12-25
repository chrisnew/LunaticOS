/* XP's System Restore: Timeshift, after an administrator's password.
 *
 *   system-restore    as rstrui.exe (xp-explorer/helpers/restore.c) runs it
 *
 * It runs session/restore-root.c through pkexec and waits for it, so that a
 * second click does nothing while the prompt or Timeshift is open. A refused
 * password was said by the prompt; what went wrong after that is in the log.
 *
 * bridge-wm/build.sh builds it into .local/bridge/system-restore, under the
 * name that the permission prompt shows; w4w extras puts it into C:\xp\bin. */
#include <fcntl.h>
#include <glib.h>
#include <stdio.h>
#include <sys/file.h>
#include <sys/wait.h>

int main(void)
{
    char *lock = g_build_filename(g_get_user_runtime_dir(), "lunatic-restore.lock", NULL);
    int file = open(lock, O_RDWR | O_CREAT | O_CLOEXEC, 0600), status = 0;
    if (file >= 0 && flock(file, LOCK_EX | LOCK_NB)) {
        fputs("system-restore: open already\n", stderr);
        return 0;
    }
    char *line[] = { "pkexec", "--disable-internal-agent", "/usr/local/libexec/win4wine-restore", NULL };
    GError *error = NULL;
    if (!g_spawn_sync(NULL, line, NULL, G_SPAWN_SEARCH_PATH | G_SPAWN_STDOUT_TO_DEV_NULL, NULL, NULL, NULL, NULL,
                      &status, &error)) {
        fprintf(stderr, "system-restore: %s\n", error->message);
        return 1;
    }
    status = WIFEXITED(status) ? WEXITSTATUS(status) : 1;
    if (status)
        fprintf(stderr, "system-restore: win4wine-restore ended with %d\n", status);
    return status;
}
