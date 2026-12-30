/* IPX for network games: the kernel module, which Linux no longer has, and the
 * service that binds it to the wired network card. Run as root.
 *
 *   sudo ipx-setup [--frame F] [--device D]   apply it (scripts/setup.sh --ipx runs it)
 *   sudo ipx-setup --check [...]              exit 1 when it needs applying
 *   sudo ipx-setup --undo                     take it back
 *
 * --frame F    the frame type, the same as on the other computers: 802.2 (the
 *              default), 802.3, EtherII or SNAP
 * --device D   only this card, which may be a virtual one (a layer 2 VPN's
 *              tap0); "auto" for the wired card with a cable (the default)
 * Without them it keeps what an earlier run set.
 *
 * It installs:
 *
 * - /usr/src/lunaticos-ipx-VERSION: the module's source (third_party/ipx, its
 *   dkms.conf has the version), which DKMS builds for every kernel that has its
 *   headers here, and later for new ones. Needs the package dkms.
 * - /usr/local/libexec/win4wine-ipx-bind: a copy of the program of that name
 *   beside this one (session/ipx-bind.c), owned by root, mode 0755.
 * - /etc/systemd/system/win4wine-ipx.service: runs it from the boot on.
 *
 * A module that does not build is reported (exit 1) and leaves the rest as it
 * is. For tests: --root DIR stands for / (DKMS and systemd are then left alone),
 * --helpers DIR for the folder of win4wine-ipx-bind and --source DIR for the
 * module's source.
 *
 * bridge-wm/build.sh builds it into .local/bridge/ipx-setup. plans/ipx.md */
#define _GNU_SOURCE
#define MODULE "lunaticos-ipx"
#define LABEL "IPX"
#include "dkms-setup.h"

#define PROGRAM "usr/local/libexec/win4wine-ipx-bind"
#define UNIT "etc/systemd/system/win4wine-ipx.service"
#define SERVICE "win4wine-ipx.service"
#define COMMAND "ExecStart=/usr/local/libexec/win4wine-ipx-bind "

static const char *const SOURCES[] = { "dkms.conf", "Makefile", "COPYING", "README", "ORIGIN.md", "af_ipx.c",
                                       "ipx_proc.c", "ipx_route.c", "p8022.c", "p8023.c", "pe2.c",
                                       "sysctl_net_ipx.c", "linux/ipx.h", "net/ipx.h" };
#define FILES (G_N_ELEMENTS(SOURCES) + 2)

/* It only needs CAP_NET_ADMIN; the kernel loads the module by itself. */
static const char UNIT_TEXT[] =
    "# Written by LunaticOS's session/ipx-setup.c (scripts/setup.sh --ipx); --undo removes it.\n"
    "[Unit]\n"
    "Description=IPX on the wired network card\n"
    "\n"
    "[Service]\n"
    COMMAND "%s%s%s\n"
    "Restart=on-failure\n"
    "RestartSec=5\n"
    "CapabilityBoundingSet=CAP_NET_ADMIN\n"
    "NoNewPrivileges=yes\n"
    "ProtectSystem=strict\n"
    "ProtectHome=yes\n"
    "PrivateTmp=yes\n"
    "\n"
    "[Install]\n"
    "WantedBy=multi-user.target\n";

/* The frame type and card of the installed service, NULL without one. */
static void installed_choice(char **frame, char **device)
{
    char *path = path_of(UNIT), *text = NULL;
    if (g_file_get_contents(path, &text, NULL, NULL)) {
        char **lines = g_strsplit(text, "\n", -1);
        for (char **line = lines; *line; line++)
            if (g_str_has_prefix(*line, COMMAND)) {
                char **words = g_strsplit(*line + strlen(COMMAND), " ", 2);
                if (words[0] && !*frame)
                    *frame = g_strdup(words[0]);
                if (words[0] && words[1] && !*device)
                    *device = g_strdup(words[1]);
                g_strfreev(words);
            }
        g_strfreev(lines);
    }
    g_free(text);
    g_free(path);
}

static int undo(void)
{
    if (real())
        run(true, "systemctl", "disable", "--now", SERVICE, NULL);
    static const char *const names[] = { UNIT, PROGRAM };
    for (size_t i = 0; i < G_N_ELEMENTS(names); i++) {
        char *path = path_of(names[i]);
        if (unlink(path) && errno != ENOENT) {
            fprintf(stderr, "%s: %s\n", path, g_strerror(errno));
            return 1;
        }
        g_free(path);
    }
    bool loaded = real() && g_file_test("/sys/module/ipx", G_FILE_TEST_EXISTS);
    if (loaded && !run(true, "modprobe", "-r", "ipx", NULL))
        puts("IPX: a program still uses the module; it goes with the next start of the computer");
    remove_versions(NULL, true);
    if (real())
        run(false, "systemctl", "daemon-reload", NULL);
    puts("IPX: the module, its source and " SERVICE " removed");
    return 0;
}

int main(int argc, char **argv)
{
    gboolean check = FALSE, take_back = FALSE;
    char *root = NULL, *helpers = NULL, *source = NULL, *frame = NULL, *device = NULL;
    GOptionEntry entries[] = {
        { "check", 0, 0, G_OPTION_ARG_NONE, &check, "exit 1 when it needs applying", NULL },
        { "undo", 0, 0, G_OPTION_ARG_NONE, &take_back, "take it back", NULL },
        { "frame", 0, 0, G_OPTION_ARG_STRING, &frame, "frame type: 802.2 (the default), 802.3, EtherII or SNAP", "F" },
        { "device", 0, 0, G_OPTION_ARG_STRING, &device, "only this network card, or \"auto\": the wired one with a cable (the default)", "D" },
        { "root", 0, G_OPTION_FLAG_HIDDEN, G_OPTION_ARG_FILENAME, &root, NULL, NULL },
        { "helpers", 0, G_OPTION_FLAG_HIDDEN, G_OPTION_ARG_FILENAME, &helpers, NULL, NULL },
        { "source", 0, G_OPTION_FLAG_HIDDEN, G_OPTION_ARG_FILENAME, &source, NULL, NULL },
        { NULL, 0, 0, 0, NULL, NULL, NULL },
    };
    static const char *const frames[] = { "802.2", "802.3", "EtherII", "SNAP", NULL };
    GOptionContext *context = g_option_context_new(NULL);
    g_option_context_set_summary(context, "IPX for network games, on the wired network card. Run as root.");
    g_option_context_add_main_entries(context, entries, NULL);
    GError *error = NULL;
    if (!g_option_context_parse(context, &argc, &argv, &error) || argc != 1 || (check && take_back) ||
        (frame && !g_strv_contains(frames, frame)) ||
        (device && !g_regex_match_simple("^[A-Za-z0-9_.:-]{1,15}\\z", device, 0, 0))) {
        fprintf(stderr, "%s\nusage: ipx-setup [--check] [--frame 802.2|802.3|EtherII|SNAP] [--device CARD|auto] | --undo\n",
                error ? error->message : "");
        return 2;
    }
    if (root)
        root_dir = root;
    if (real() && geteuid()) {
        fputs("Run this as root\n", stderr);
        return 1;
    }
    if (take_back)
        return undo();
    if (!helpers) {
        char *self = g_file_read_link("/proc/self/exe", NULL);
        helpers = g_path_get_dirname(self ? self : ".");
        g_free(self);
    }
    if (!source)
        source = g_build_filename(helpers, "../../third_party/ipx", NULL);
    installed_choice(&frame, &device);
    if (!frame)
        frame = g_strdup(frames[0]);
    if (device && !strcmp(device, "auto"))
        g_clear_pointer(&device, g_free);

    char *version = version_of(source);
    Wanted files[FILES];
    for (size_t i = 0; i < G_N_ELEMENTS(SOURCES); i++)
        files[i] = from_file(source, SOURCES[i], g_strdup_printf("usr/src/" MODULE "-%s/%s", version, SOURCES[i]), 0644, "");
    files[FILES - 2] = from_file(helpers, "win4wine-ipx-bind", PROGRAM, 0755, " (bridge-wm/build.sh builds it)");
    char *unit = g_strdup_printf(UNIT_TEXT, frame, device ? " " : "", device ? device : "");
    files[FILES - 1] = (Wanted){ UNIT, unit, strlen(unit), 0644 };

    bool source_changed = false, changed = false;
    for (size_t i = 0; i < FILES; i++)
        if (!holds(&files[i])) {
            changed = true;
            source_changed = source_changed || i < G_N_ELEMENTS(SOURCES);
        }
    bool old = remove_versions(version, false);
    if (check)
        return changed || old || (real() && !kernels(version, false)) ? 1 : 0;
    if (real() && !g_find_program_in_path("dkms")) {
        fputs("IPX: the package dkms is missing\n", stderr);
        return 1;
    }
    if (!changed && !old && (!real() || kernels(version, false))) {
        puts("IPX: set up already");
        return 0;
    }
    if (old)
        remove_versions(version, true);
    if (source_changed && real())
        /* The same version with other contents (a file changed by hand): built again. */
        run(true, "dkms", "remove", "-m", MODULE, "-v", version, "--all", NULL);
    for (size_t i = 0; i < FILES; i++)
        if (!holds(&files[i]))
            write_file(&files[i]);
    bool built = true;
    if (real()) {
        run(true, "dkms", "add", "-m", MODULE, "-v", version, NULL);
        built = kernels(version, true);
        run(false, "systemctl", "daemon-reload", NULL);
        run(false, "systemctl", "enable", SERVICE, NULL);
        /* An older module that is loaded stays until nothing uses it. */
        run(true, "systemctl", "stop", SERVICE, NULL);
        if (g_file_test("/sys/module/ipx", G_FILE_TEST_EXISTS) && source_changed)
            run(true, "modprobe", "-r", "ipx", NULL);
        run(false, "systemctl", "restart", SERVICE, NULL);
    }
    printf("IPX: on %s, frame type %s%s\n", device ? device : "the wired network card with a cable", frame,
           built ? "" : "; the module is not there for every kernel (see above)");
    return built ? 0 : 1;
}
