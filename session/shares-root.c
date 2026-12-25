/* Who is connected to the folders shared from XP, for the Shared Folders
 * console (XP's filemgmt.dll). Runs as root, through pkexec.
 *
 *   win4wine-shares list       smbstatus --json, as it is
 *   win4wine-shares end PID    disconnect the visitor whom Samba's process PID
 *                              serves
 *
 * Samba lets only root read its lists. Installed as
 * /usr/local/libexec/win4wine-shares, a root-owned copy of
 * .local/bridge/win4wine-shares (session/account-setup.c makes it). It runs
 * only from there, as pkexec's caller, so that no file the user can write ever
 * runs as root. The action is org.lunaticos.shares; members of the group
 * sambashare, who may share folders and stop Samba, need no password for it
 * (the rule of session/samba-setup.c).
 *
 * session/smb-share.c runs it. Exit status 0 when it worked.
 *
 * Only the C library: nothing else is loaded into a program that runs as root.
 *
 * bridge-wm/build.sh builds it into .local/bridge/win4wine-shares. */
#define _GNU_SOURCE
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define INSTALLED "/usr/local/libexec/win4wine-shares"
#define SMBSTATUS "/usr/bin/smbstatus"
#define SMBD "/usr/sbin/smbd"
/* smbstatus ends by itself; seconds until it is ended. */
#define TIMEOUT 20
/* More than any list of visitors. */
#define LIST_BYTES (4 << 20)

/* Refuse to run unless this is the installed copy, as root, from pkexec. */
static void check_setup(void)
{
    char self[PATH_MAX];
    ssize_t length = readlink("/proc/self/exe", self, sizeof(self) - 1);
    const char *problem = NULL;
    if (geteuid() != 0)
        problem = "win4wine-shares runs as root (through pkexec)";
    else if (length < 0 || (self[length] = 0, strcmp(self, INSTALLED)))
        problem = "win4wine-shares runs only from " INSTALLED;
    else if (!getenv("PKEXEC_UID"))
        problem = "win4wine-shares runs only through pkexec";
    if (problem) {
        fprintf(stderr, "%s\n", problem);
        exit(1);
    }
}

/* What smbstatus says, or NULL. */
static char *list(void)
{
    int out[2];
    if (pipe(out))
        return NULL;
    pid_t child = fork();
    if (child < 0)
        return NULL;
    if (!child) {
        char *argv[] = { SMBSTATUS, "--json", NULL };
        char *environment[] = { "LC_ALL=C.UTF-8", "PATH=/usr/sbin:/usr/bin:/sbin:/bin", NULL };
        dup2(out[1], 1);
        close(out[0]);
        close(out[1]);
        alarm(TIMEOUT); /* kept across execve: ends smbstatus */
        execve(SMBSTATUS, argv, environment);
        fprintf(stderr, "%s: %s\n", SMBSTATUS, strerror(errno));
        _exit(127);
    }
    close(out[1]);
    char *text = malloc(LIST_BYTES);
    size_t length = 0;
    ssize_t n = 1;
    while (text && length < LIST_BYTES - 1 &&
           ((n = read(out[0], text + length, LIST_BYTES - 1 - length)) > 0 || (n < 0 && errno == EINTR)))
        if (n > 0)
            length += (size_t)n;
    close(out[0]);
    int status = 1;
    while (waitpid(child, &status, 0) < 0 && errno == EINTR)
        ;
    if (!text || n || !WIFEXITED(status) || WEXITSTATUS(status)) {
        free(text);
        return NULL;
    }
    text[length] = 0;
    return text;
}

/* Ends PID, if it is Samba's process for a visitor. */
static int end(const char *pid)
{
    char path[64], program[PATH_MAX], entry[64];
    size_t digits = strspn(pid, "0123456789");
    if (!digits || digits > 9 || pid[digits] || *pid == '0') {
        fputs("Not a process\n", stderr);
        return 2;
    }
    snprintf(path, sizeof(path), "/proc/%s/exe", pid);
    ssize_t length = readlink(path, program, sizeof(program) - 1);
    if (length < 0 || (program[length] = 0, strcmp(program, SMBD))) {
        fputs("Not a process of Samba\n", stderr);
        return 3;
    }
    /* Samba has other processes, whose end stops it: only one that a session
     * names. In a file name a quotation mark is escaped, so none can say this. */
    snprintf(entry, sizeof(entry), "\"pid\": \"%s\"", pid);
    char *text = list();
    int serves = text && strstr(text, entry);
    free(text);
    if (!serves) {
        fputs("It serves no visitor\n", stderr);
        return 3;
    }
    return kill((pid_t)atol(pid), SIGTERM) ? 1 : 0;
}

int main(int argc, char **argv)
{
    check_setup();
    if (argc == 2 && !strcmp(argv[1], "list")) {
        char *text = list();
        if (!text)
            return 1;
        fputs(text, stdout);
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "end"))
        return end(argv[2]);
    fputs("Usage: win4wine-shares list | end PID\n", stderr);
    return 2;
}
