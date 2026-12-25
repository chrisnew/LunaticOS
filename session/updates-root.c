/* Switch Debian's automatic updates (unattended-upgrades) on or off, for Control
 * Panel's Security Center and Automatic Updates. Runs as root, through pkexec.
 *
 *   win4wine-updates on     look for updates every day, and install them
 *   win4wine-updates off    neither
 *
 * Which updates those are is the package's choice (/etc/apt/apt.conf.d/
 * 50unattended-upgrades): Debian's own, for the release that is installed.
 *
 * The switch is the package's own file, /etc/apt/apt.conf.d/20auto-upgrades, with
 * the very words that "dpkg-reconfigure unattended-upgrades" writes: so the package
 * takes it for its own when it is updated, and asks nothing. APT's two timers do the
 * work (Debian has them on; "on" sees to it). unattended-upgrades.service only makes
 * a shutdown wait for an update that is being installed. It is a Python program that
 * stays in memory, so it runs only while the updates are on.
 *
 * Installed as /usr/local/libexec/win4wine-updates, a root-owned copy of
 * .local/bridge/win4wine-updates (session/account-setup.c makes it). It runs only from
 * there, as pkexec's caller, so that no file the user can write ever runs as root.
 * The action is org.lunaticos.updates, after an administrator's password.
 *
 * session/security.c runs it. Exit status 0 when it worked, 2 for words it does not
 * know, 3 when something failed, 4 without unattended-upgrades.
 *
 * Only the C library: nothing else is loaded into a program that runs as root.
 *
 * bridge-wm/build.sh builds it into .local/bridge/win4wine-updates. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define INSTALLED "/usr/local/libexec/win4wine-updates"
#define PROGRAM "/usr/bin/unattended-upgrade"
#define SYSTEMCTL "/usr/bin/systemctl"
#define SWITCH "/etc/apt/apt.conf.d/20auto-upgrades"
/* APT reads no file whose name begins with a dot. */
#define TEMPORARY "/etc/apt/apt.conf.d/.20auto-upgrades.new"
#define SETTINGS(value) "APT::Periodic::Update-Package-Lists \"" value "\";\nAPT::Periodic::Unattended-Upgrade \"" value "\";\n"

/* Refuse to run unless this is the installed copy, as root, from pkexec. */
static void check_setup(void)
{
    char self[PATH_MAX];
    ssize_t length = readlink("/proc/self/exe", self, sizeof(self) - 1);
    const char *problem = NULL;
    if (geteuid() != 0)
        problem = "win4wine-updates runs as root (through pkexec)";
    else if (length < 0 || (self[length] = 0, strcmp(self, INSTALLED)))
        problem = "win4wine-updates runs only from " INSTALLED;
    else if (!getenv("PKEXEC_UID"))
        problem = "win4wine-updates runs only through pkexec";
    if (problem) {
        fprintf(stderr, "%s\n", problem);
        exit(1);
    }
}

/* systemctl with these words; whether it worked. What it says goes to stderr. */
static bool systemctl(const char *const words[])
{
    int status;
    pid_t child = fork();
    if (child < 0)
        return false;
    if (!child) {
        char *environment[] = { "LC_ALL=C.UTF-8", "PATH=/usr/sbin:/usr/bin:/sbin:/bin", NULL };
        int null = open("/dev/null", O_RDWR);
        dup2(null, 0);
        dup2(null, 1);
        execve(SYSTEMCTL, (char *const *)words, environment);
        _exit(127);
    }
    while (waitpid(child, &status, 0) < 0)
        if (errno != EINTR)
            return false;
    return WIFEXITED(status) && !WEXITSTATUS(status);
}

/* The switch in one piece, so that APT never reads half of it. */
static bool write_switch(const char *text)
{
    size_t length = strlen(text);
    unlink(TEMPORARY);
    int file = open(TEMPORARY, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0644);
    if (file < 0) {
        fprintf(stderr, "%s: %s\n", TEMPORARY, strerror(errno));
        return false;
    }
    bool ok = write(file, text, length) == (ssize_t)length && !fchmod(file, 0644) && !fsync(file);
    ok = !close(file) && ok;
    if (!ok || rename(TEMPORARY, SWITCH)) {
        fprintf(stderr, "%s: %s\n", SWITCH, strerror(errno));
        unlink(TEMPORARY);
        return false;
    }
    return true;
}

int main(int argc, char **argv)
{
    static const char *const timers[] = { "systemctl", "enable", "--now", "apt-daily.timer", "apt-daily-upgrade.timer", NULL };
    static const char *const wait_on[] = { "systemctl", "enable", "--now", "unattended-upgrades.service", NULL };
    static const char *const wait_off[] = { "systemctl", "disable", "--now", "unattended-upgrades.service", NULL };
    bool on = argc == 2 && !strcmp(argv[1], "on");
    if (!on && (argc != 2 || strcmp(argv[1], "off"))) {
        fputs("usage: win4wine-updates on|off\n", stderr);
        return 2;
    }
    check_setup();
    umask(022);
    if (access(PROGRAM, X_OK)) {
        fprintf(stderr, "%s: %s\n", PROGRAM, strerror(errno));
        return 4;
    }
    /* First what can fail: the switch is what everyone reads. */
    if (on && (!systemctl(timers) || !systemctl(wait_on)))
        return 3;
    if (!write_switch(on ? SETTINGS("1") : SETTINGS("0")))
        return 3;
    /* Without it nothing is wrong: it waits, and has nothing to wait for. */
    if (!on)
        systemctl(wait_off);
    return 0;
}
