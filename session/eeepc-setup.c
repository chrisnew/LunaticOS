/* The Eee PC's hotkeys and its switches for Wi-Fi and Bluetooth: Linux's eeepc-wmi
 * driver with a fix, because the kernel's own refuses to load on the 1015PEM. Run as root.
 *
 *   sudo eeepc-setup           apply it (scripts/setup.sh --eeepc runs it)
 *   sudo eeepc-setup --check   exit 1 when it needs applying
 *   sudo eeepc-setup --undo    take it back
 *   eeepc-setup --wanted       exit 0 on a computer whose own driver refuses to load for
 *                              the reason that is fixed here, and 1 on any other
 *
 * It installs /usr/src/lunaticos-eeepc-wmi-VERSION, the driver's source
 * (third_party/eeepc-wmi, its dkms.conf has the version and the kernels it is for),
 * which DKMS builds for every such kernel that has its headers here, and later for
 * new ones. DKMS's module takes the place of the kernel's own, which stays on the
 * disk. It is loaded from the next start of the computer on, as is the kernel's own
 * again after --undo; other kernels keep their own. Needs the package dkms.
 *
 * For tests: --root DIR stands for / (DKMS is then left alone) and --source DIR for
 * the driver's source. bridge-wm/build.sh builds it into .local/bridge/eeepc-setup.
 * plans/acpi.md */
#define _GNU_SOURCE
#define MODULE "lunaticos-eeepc-wmi"
#define LABEL "Eee PC keys"
#include "dkms-setup.h"

static const char *const SOURCES[] = { "dkms.conf", "Makefile", "COPYING", "ORIGIN.md", "eeepc-wmi.c", "asus-wmi.h" };
#define FILES G_N_ELEMENTS(SOURCES)

/* The firmware's old interface is there but off, and the one the driver is for exists. */
static bool wanted(void)
{
    char *status = path_of("sys/bus/acpi/devices/ASUS010:00/status"), *text = NULL;
    char *events = path_of("sys/bus/wmi/devices");
    bool off = g_file_get_contents(status, &text, NULL, NULL) && !strcmp(g_strstrip(text), "0"), there = false;
    GDir *devices = g_dir_open(events, 0, NULL);
    const char *name;
    while (devices && (name = g_dir_read_name(devices)))
        there = there || g_str_has_prefix(name, "ABBC0F72-8EA1-11D1-00A0-C90629100000");
    if (devices)
        g_dir_close(devices);
    g_free(text);
    g_free(events);
    g_free(status);
    return off && there;
}

int main(int argc, char **argv)
{
    gboolean check = FALSE, take_back = FALSE, ask = FALSE;
    char *root = NULL, *source = NULL;
    GOptionEntry entries[] = {
        { "check", 0, 0, G_OPTION_ARG_NONE, &check, "exit 1 when it needs applying", NULL },
        { "undo", 0, 0, G_OPTION_ARG_NONE, &take_back, "take it back", NULL },
        { "wanted", 0, 0, G_OPTION_ARG_NONE, &ask, "exit 0 when this computer needs it for its keys", NULL },
        { "root", 0, G_OPTION_FLAG_HIDDEN, G_OPTION_ARG_FILENAME, &root, NULL, NULL },
        { "source", 0, G_OPTION_FLAG_HIDDEN, G_OPTION_ARG_FILENAME, &source, NULL, NULL },
        { NULL, 0, 0, 0, NULL, NULL, NULL },
    };
    GOptionContext *context = g_option_context_new(NULL);
    g_option_context_set_summary(context, "The Eee PC's hotkeys, and its switches for Wi-Fi and Bluetooth. Run as root.");
    g_option_context_add_main_entries(context, entries, NULL);
    GError *error = NULL;
    if (!g_option_context_parse(context, &argc, &argv, &error) || argc != 1 || check + take_back + ask > 1) {
        fprintf(stderr, "%s\nusage: eeepc-setup [--check | --undo | --wanted]\n", error ? error->message : "");
        return 2;
    }
    if (root)
        root_dir = root;
    if (ask)
        return wanted() ? 0 : 1;
    if (real() && geteuid()) {
        fputs("Run this as root\n", stderr);
        return 1;
    }
    if (take_back) {
        puts(remove_versions(NULL, true) ? LABEL ": removed; the kernel's own driver is back from the next start on"
                                         : LABEL ": not installed");
        return 0;
    }
    if (!source) {
        char *self = g_file_read_link("/proc/self/exe", NULL), *folder = g_path_get_dirname(self ? self : ".");
        source = g_build_filename(folder, "../../third_party/eeepc-wmi", NULL);
        g_free(folder);
        g_free(self);
    }

    char *version = version_of(source);
    Wanted files[FILES];
    bool changed = false;
    for (size_t i = 0; i < FILES; i++) {
        files[i] = from_file(source, SOURCES[i], g_strdup_printf("usr/src/" MODULE "-%s/%s", version, SOURCES[i]), 0644, "");
        changed = changed || !holds(&files[i]);
    }
    bool old = remove_versions(version, false);
    bool done = !changed && !old && (!real() || kernels(version, false));
    if (check)
        return done ? 0 : 1;
    if (real() && !g_find_program_in_path("dkms")) {
        fputs(LABEL ": the package dkms is missing\n", stderr);
        return 1;
    }
    if (done) {
        puts(LABEL ": set up already");
        return 0;
    }
    if (old)
        remove_versions(version, true);
    if (changed && real())
        /* The same version with other contents (a file changed by hand): built again. */
        run(true, "dkms", "remove", "-m", MODULE, "-v", version, "--all", NULL);
    for (size_t i = 0; i < FILES; i++)
        if (!holds(&files[i]))
            write_file(&files[i]);
    bool built = true;
    if (real()) {
        run(true, "dkms", "add", "-m", MODULE, "-v", version, NULL);
        built = kernels(version, true);
    }
    puts(built ? LABEL ": installed; the driver is loaded from the next start of the computer on"
               : LABEL ": the driver is not there for every kernel (see above)");
    return built ? 0 : 1;
}
