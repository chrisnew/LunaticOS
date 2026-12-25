/* Open Timeshift as XP's System Restore. Runs as root, through pkexec.
 *
 *   win4wine-restore
 *
 * Installed as /usr/local/libexec/win4wine-restore, a root-owned copy of
 * .local/bridge/win4wine-restore (session/account-setup.c makes it). It runs
 * only from there, as pkexec's caller: it refuses to run otherwise, so that no
 * file the user can write ever runs as root. polkit asks for an
 * administrator's password first (the action org.lunaticos.restore).
 *
 * Before it becomes Timeshift, it does two things:
 *
 * - The first time, it writes Timeshift's settings: snapshots go to the disk
 *   that holds the system, and none is made by itself. Timeshift would open its
 *   wizard instead, which ticks a daily snapshot. A system on btrfs, or one
 *   whose disk has no UUID, gets the wizard.
 * - It gives Timeshift's windows less space between their parts, with a style
 *   sheet of their own: the wizard and the settings are 625 pixels high
 *   otherwise, and their buttons are below the edge of a screen of 600.
 *
 * Only the C library: nothing else is loaded into a program that runs as root.
 *
 * bridge-wm/build.sh builds it into .local/bridge/win4wine-restore. */
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define INSTALLED "/usr/local/libexec/win4wine-restore"
#define TIMESHIFT "/usr/bin/timeshift-gtk"
#define SETTINGS_FOLDER "/etc/timeshift"
#define SETTINGS SETTINGS_FOLDER "/timeshift.json"
#define UUIDS "/dev/disk/by-uuid"
/* GTK reads gtk-3.0/gtk.css in it; made again at each start. */
#define STYLE_FOLDER "/run/win4wine-restore"

static const char STYLE[] =
    "button, checkbutton, radiobutton, check, radio, treeview, toolbar, entry, spinbutton, row {\n"
    "  min-height: 0; padding-top: 1px; padding-bottom: 1px; margin-top: 0; margin-bottom: 0;\n"
    "}\n"
    "checkbutton { margin-top: -2px; margin-bottom: -2px; }\n"
    "spinbutton entry, spinbutton button { min-height: 0; padding-top: 0; padding-bottom: 0; }\n"
    "buttonbox { margin-top: -10px; margin-bottom: -10px; }\n"
    "buttonbox button { padding-top: 3px; padding-bottom: 3px; }\n";

/* Refuse to run unless this is the installed copy, as root, from pkexec. */
static void check_setup(void)
{
    char self[PATH_MAX];
    ssize_t length = readlink("/proc/self/exe", self, sizeof(self) - 1);
    const char *problem = NULL;
    if (geteuid() != 0)
        problem = "win4wine-restore runs as root (through pkexec)";
    else if (length < 0 || (self[length] = 0, strcmp(self, INSTALLED)))
        problem = "win4wine-restore runs only from " INSTALLED;
    else if (!getenv("PKEXEC_UID"))
        problem = "win4wine-restore runs only through pkexec";
    if (problem) {
        fprintf(stderr, "%s\n", problem);
        exit(1);
    }
}

/* TEXT into a new file, or over an old one that is not a link. */
static int write_file(const char *path, const char *text, int flags)
{
    int file = open(path, O_WRONLY | O_CREAT | O_NOFOLLOW | O_CLOEXEC | flags, 0644);
    if (file < 0)
        return -1;
    size_t length = strlen(text);
    int failed = write(file, text, length) != (ssize_t)length;
    return close(file) || failed ? -1 : 0;
}

/* The UUID of the file system that / is on; 0 when it has none. On btrfs the
 * device number of a file is no disk's, so nothing is found. */
static int system_uuid(char uuid[64])
{
    struct stat system, disk;
    DIR *folder = opendir(UUIDS);
    int found = 0;
    if (!folder)
        return 0;
    if (!stat("/", &system))
        for (struct dirent *entry; !found && (entry = readdir(folder));) {
            size_t length = strlen(entry->d_name);
            if (length >= 64 || strspn(entry->d_name, "0123456789abcdefABCDEF-") != length)
                continue;
            if (!fstatat(dirfd(folder), entry->d_name, &disk, 0) && S_ISBLK(disk.st_mode) &&
                disk.st_rdev == system.st_dev) {
                memcpy(uuid, entry->d_name, length + 1);
                found = 1;
            }
        }
    closedir(folder);
    return found;
}

static void first_settings(void)
{
    char uuid[64], text[512];
    struct stat st;
    if (!lstat(SETTINGS, &st) || errno != ENOENT || !system_uuid(uuid))
        return;
    /* What is not here gets Timeshift's defaults: no schedule. */
    snprintf(text, sizeof(text),
             "{\n  \"backup_device_uuid\" : \"%s\",\n  \"parent_device_uuid\" : \"\",\n"
             "  \"do_first_run\" : \"false\",\n  \"btrfs_mode\" : \"false\",\n"
             "  \"stop_cron_emails\" : \"true\"\n}\n", uuid);
    if (write_file(SETTINGS, text, O_EXCL)) {
        fprintf(stderr, "%s: %s\n", SETTINGS, strerror(errno));
        unlink(SETTINGS);
    }
}

static void style(void)
{
    if ((mkdir(STYLE_FOLDER, 0755) && errno != EEXIST) || (mkdir(STYLE_FOLDER "/gtk-3.0", 0755) && errno != EEXIST) ||
        write_file(STYLE_FOLDER "/gtk-3.0/gtk.css", STYLE, O_TRUNC)) {
        fprintf(stderr, "%s: %s\n", STYLE_FOLDER, strerror(errno));
        return;
    }
    setenv("XDG_CONFIG_HOME", STYLE_FOLDER, 1);
}

int main(int argc, char **argv)
{
    (void)argv;
    if (argc != 1) {
        fputs("usage: win4wine-restore\n", stderr);
        return 2;
    }
    check_setup();
    umask(022);
    if (access(TIMESHIFT, X_OK)) {
        fprintf(stderr, "%s: %s\n", TIMESHIFT, strerror(errno));
        return 4;
    }
    first_settings();
    style();
    execl(TIMESHIFT, "timeshift-gtk", (char *)NULL);
    fprintf(stderr, "%s: %s\n", TIMESHIFT, strerror(errno));
    return 1;
}
