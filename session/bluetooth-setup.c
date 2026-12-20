/* Bluetooth controllers that do not start are bound to their driver again.
 * Run as root.
 *
 *   sudo bluetooth-setup           apply it (scripts/setup.sh runs it)
 *   sudo bluetooth-setup --check   exit 1 when it needs applying
 *   sudo bluetooth-setup --undo    take it back
 *
 * It installs three files:
 *
 * - /usr/local/libexec/win4wine-bt-retry: a copy of the program of that name
 *   beside this one (session/bt-retry.c), owned by root, mode 0755. It waits
 *   for one controller to start, and binds it to btusb again if it fails.
 * - /etc/systemd/system/win4wine-bt-retry@.service: runs it for hciN, once.
 * - /etc/udev/rules.d/70-win4wine-bt-retry.rules: starts that unit for every
 *   controller the kernel adds, at boot, after a resume (which adds it again)
 *   and when one is plugged in. A unit, not udev's RUN, because udev ends what
 *   RUN starts after a few seconds, and the wait can take longer.
 *
 * Then udev and systemd read their files again. Nothing else changes; on a
 * machine whose controllers start, or that has none, it does nothing at all.
 * Why: the EeePC 1015PEM's Broadcom module misses its first command at about
 * one boot in two (plans/bluetooth.md, task 1).
 *
 * For tests: --root DIR stands for / (and then udev and systemd are left
 * alone), and --helpers DIR for the folder of this program, where the program
 * to install is.
 *
 * bridge-wm/build.sh builds it into .local/bridge/bluetooth-setup. */
#define _GNU_SOURCE
#include <errno.h>
#include <glib.h>
#include <glib/gstdio.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define PROGRAM "usr/local/libexec/win4wine-bt-retry"
#define UNIT "etc/systemd/system/win4wine-bt-retry@.service"
#define RULE "etc/udev/rules.d/70-win4wine-bt-retry.rules"

static const char UNIT_TEXT[] =
    "# Written by LunaticOS's session/bluetooth-setup.c (scripts/setup.sh); --undo removes it.\n"
    "[Unit]\n"
    "Description=Bluetooth controller %i bound to its driver again if it does not start\n"
    "\n"
    "[Service]\n"
    "Type=oneshot\n"
    "ExecStart=/usr/local/libexec/win4wine-bt-retry %i\n"
    "TimeoutStartSec=60\n";

/* Controllers only (DEVTYPE host), not their connections (hci0:11, DEVTYPE link). */
static const char RULE_TEXT[] =
    "# Written by LunaticOS's session/bluetooth-setup.c (scripts/setup.sh); --undo removes it.\n"
    "# A Bluetooth controller that does not start is bound to its driver again (session/bt-retry.c).\n"
    "ACTION==\"add\", SUBSYSTEM==\"bluetooth\", ENV{DEVTYPE}==\"host\", KERNEL==\"hci[0-9]*\", "
    "TAG+=\"systemd\", ENV{SYSTEMD_WANTS}+=\"win4wine-bt-retry@%k.service\"\n";

static const char *root_dir = "/";

static char *path_of(const char *name)
{
    return g_build_filename(root_dir, name, NULL);
}

/* What a file must hold. */
typedef struct {
    const char *name;
    char *data;
    gsize length;
    int mode;
} Wanted;

#define FILES 3

static void wanted(const char *helpers, Wanted files[FILES])
{
    char *source = g_build_filename(helpers, "win4wine-bt-retry", NULL);
    GError *error = NULL;
    files[0] = (Wanted){ PROGRAM, NULL, 0, 0755 };
    if (!g_file_get_contents(source, &files[0].data, &files[0].length, &error)) {
        fprintf(stderr, "%s (bridge-wm/build.sh builds it)\n", error->message);
        exit(1);
    }
    g_free(source);
    files[1] = (Wanted){ UNIT, g_strdup(UNIT_TEXT), strlen(UNIT_TEXT), 0644 };
    files[2] = (Wanted){ RULE, g_strdup(RULE_TEXT), strlen(RULE_TEXT), 0644 };
}

static bool holds(const Wanted *file)
{
    char *path = path_of(file->name), *data = NULL;
    gsize length = 0;
    struct stat st;
    bool same = g_file_get_contents(path, &data, &length, NULL) && length == file->length &&
                !memcmp(data, file->data, length) && !stat(path, &st) && (int)(st.st_mode & 07777) == file->mode;
    g_free(data);
    g_free(path);
    return same;
}

static bool needed(const Wanted files[FILES])
{
    for (int i = 0; i < FILES; i++)
        if (!holds(&files[i]))
            return true;
    return false;
}

/* The data into the file in one piece, with its mode. */
static void write_file(const Wanted *file)
{
    char *path = path_of(file->name), *folder = g_path_get_dirname(path), *name = g_path_get_basename(path);
    char *temporary = g_strdup_printf("%s/.%s.new", folder, name);
    GError *error = NULL;
    g_mkdir_with_parents(folder, 0755);
    if (!g_file_set_contents_full(temporary, file->data, file->length, G_FILE_SET_CONTENTS_NONE, file->mode, &error)) {
        fprintf(stderr, "%s\n", error->message);
        exit(1);
    }
    if (chmod(temporary, file->mode) || rename(temporary, path)) {
        fprintf(stderr, "%s: %s\n", path, g_strerror(errno));
        unlink(temporary);
        exit(1);
    }
    g_free(temporary);
    g_free(name);
    g_free(folder);
    g_free(path);
}

/* udev and systemd read their files again; only on the real system. */
static void reload(void)
{
    if (strcmp(root_dir, "/"))
        return;
    static const char *const commands[][4] = { { "udevadm", "control", "--reload", NULL },
                                               { "systemctl", "daemon-reload", NULL } };
    for (size_t i = 0; i < G_N_ELEMENTS(commands); i++) {
        GError *error = NULL;
        int status = 0;
        if (!g_spawn_sync(NULL, (char **)commands[i], NULL, G_SPAWN_SEARCH_PATH, NULL, NULL, NULL, NULL, &status,
                          &error) ||
            !g_spawn_check_wait_status(status, &error)) {
            fprintf(stderr, "%s %s: %s\n", commands[i][0], commands[i][1], error->message);
            g_clear_error(&error);
        }
    }
}

int main(int argc, char **argv)
{
    gboolean check = FALSE, take_back = FALSE;
    char *root = NULL, *helpers = NULL;
    GOptionEntry entries[] = {
        { "check", 0, 0, G_OPTION_ARG_NONE, &check, "exit 1 when it needs applying", NULL },
        { "undo", 0, 0, G_OPTION_ARG_NONE, &take_back, "take it back", NULL },
        { "root", 0, G_OPTION_FLAG_HIDDEN, G_OPTION_ARG_FILENAME, &root, NULL, NULL },
        { "helpers", 0, G_OPTION_FLAG_HIDDEN, G_OPTION_ARG_FILENAME, &helpers, NULL, NULL },
        { NULL, 0, 0, 0, NULL, NULL, NULL },
    };
    GOptionContext *context = g_option_context_new(NULL);
    g_option_context_set_summary(context,
                                 "Bluetooth controllers that do not start are bound to their driver again. Run as root.");
    g_option_context_add_main_entries(context, entries, NULL);
    GError *error = NULL;
    if (!g_option_context_parse(context, &argc, &argv, &error) || argc != 1 || (check && take_back)) {
        fprintf(stderr, "%s\nusage: bluetooth-setup [--check] | --undo\n", error ? error->message : "");
        return 2;
    }
    if (root)
        root_dir = root;
    bool real = !strcmp(root_dir, "/");
    if (take_back) {
        if (real && geteuid()) {
            fputs("Run this as root\n", stderr);
            return 1;
        }
        static const char *const names[] = { RULE, UNIT, PROGRAM };
        for (size_t i = 0; i < G_N_ELEMENTS(names); i++) {
            char *path = path_of(names[i]);
            if (unlink(path) && errno != ENOENT) {
                fprintf(stderr, "%s: %s\n", path, g_strerror(errno));
                return 1;
            }
            g_free(path);
        }
        reload();
        puts("Bluetooth: win4wine-bt-retry, its unit and its udev rule removed");
        return 0;
    }
    if (!helpers) {
        char *self = g_file_read_link("/proc/self/exe", NULL);
        helpers = g_path_get_dirname(self ? self : ".");
        g_free(self);
    }
    Wanted files[FILES];
    wanted(helpers, files);
    if (check)
        return needed(files) ? 1 : 0;
    if (real && geteuid()) {
        fputs("Run this as root\n", stderr);
        return 1;
    }
    bool changed = false;
    for (int i = 0; i < FILES; i++)
        if (!holds(&files[i])) {
            write_file(&files[i]);
            changed = true;
        }
    if (!changed) {
        puts("Bluetooth: set up already");
        return 0;
    }
    reload();
    puts("Bluetooth: a controller that does not start is bound to its driver again");
    return 0;
}
