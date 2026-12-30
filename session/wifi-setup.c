/* The driver for the Wi-Fi of the Eee PC 1015PEM (Broadcom BCM4313): Linux's brcmsmac
 * with a fix, because the kernel's own does not slow down when frames get lost. Run as root.
 *
 *   sudo wifi-setup           apply it (scripts/setup.sh --eeepc runs it)
 *   sudo wifi-setup --check   exit 1 when it needs applying
 *   sudo wifi-setup --undo    take it back
 *   wifi-setup --wanted       exit 0 on a computer with that Wi-Fi card, and 1 on any other
 *
 * It installs /usr/src/lunaticos-brcmsmac-VERSION, the driver's source
 * (third_party/brcmsmac, its dkms.conf has the version and the kernels it is for),
 * which DKMS builds for every such kernel that has its headers here, and later for
 * new ones. DKMS's module takes the place of the kernel's own, which stays on the
 * disk. It is loaded from the next start of the computer on, as is the kernel's own
 * again after --undo; other kernels keep their own. Needs the package dkms.
 *
 * For tests: --root DIR stands for / (DKMS is then left alone) and --source DIR for
 * the driver's source. bridge-wm/build.sh builds it into .local/bridge/wifi-setup.
 * plans/wifi.md */
#define _GNU_SOURCE
#define MODULE "lunaticos-brcmsmac"
#define LABEL "Wi-Fi driver"
#include "dkms-setup.h"

static bool contains(const char *folder, const char *name, const char *value)
{
    char *path = g_build_filename(folder, name, NULL), *text = NULL;
    bool same = g_file_get_contents(path, &text, NULL, NULL) && !strcmp(g_strstrip(text), value);
    g_free(text);
    g_free(path);
    return same;
}

/* A BCM4313 on the PCI bus. */
static bool wanted(void)
{
    char *devices = path_of("sys/bus/pci/devices");
    GDir *folder = g_dir_open(devices, 0, NULL);
    const char *name;
    bool there = false;
    while (folder && !there && (name = g_dir_read_name(folder))) {
        char *device = g_build_filename(devices, name, NULL);
        there = contains(device, "vendor", "0x14e4") && contains(device, "device", "0x4727");
        g_free(device);
    }
    if (folder)
        g_dir_close(folder);
    g_free(devices);
    return there;
}

/* The names of all files under SOURCE/BELOW, relative to SOURCE. */
static void list_files(const char *source, const char *below, GPtrArray *names)
{
    char *path = g_build_filename(source, below, NULL);
    GError *error = NULL;
    GDir *folder = g_dir_open(path, 0, &error);
    const char *name;
    if (!folder) {
        fprintf(stderr, "%s\n", error->message);
        exit(1);
    }
    while ((name = g_dir_read_name(folder))) {
        char *relative = *below ? g_build_filename(below, name, NULL) : g_strdup(name);
        char *full = g_build_filename(source, relative, NULL);
        if (g_file_test(full, G_FILE_TEST_IS_DIR)) {
            list_files(source, relative, names);
            g_free(relative);
        } else {
            g_ptr_array_add(names, relative);
        }
        g_free(full);
    }
    g_dir_close(folder);
    g_free(path);
}

int main(int argc, char **argv)
{
    gboolean check = FALSE, take_back = FALSE, ask = FALSE;
    char *root = NULL, *source = NULL;
    GOptionEntry entries[] = {
        { "check", 0, 0, G_OPTION_ARG_NONE, &check, "exit 1 when it needs applying", NULL },
        { "undo", 0, 0, G_OPTION_ARG_NONE, &take_back, "take it back", NULL },
        { "wanted", 0, 0, G_OPTION_ARG_NONE, &ask, "exit 0 when this computer has the card", NULL },
        { "root", 0, G_OPTION_FLAG_HIDDEN, G_OPTION_ARG_FILENAME, &root, NULL, NULL },
        { "source", 0, G_OPTION_FLAG_HIDDEN, G_OPTION_ARG_FILENAME, &source, NULL, NULL },
        { NULL, 0, 0, 0, NULL, NULL, NULL },
    };
    GOptionContext *context = g_option_context_new(NULL);
    g_option_context_set_summary(context, "The driver for the Wi-Fi card BCM4313, with a fix. Run as root.");
    g_option_context_add_main_entries(context, entries, NULL);
    GError *error = NULL;
    if (!g_option_context_parse(context, &argc, &argv, &error) || argc != 1 || check + take_back + ask > 1) {
        fprintf(stderr, "%s\nusage: wifi-setup [--check | --undo | --wanted]\n", error ? error->message : "");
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
        source = g_build_filename(folder, "../../third_party/brcmsmac", NULL);
        g_free(folder);
        g_free(self);
    }

    char *version = version_of(source);
    GPtrArray *names = g_ptr_array_new_with_free_func(g_free);
    list_files(source, "", names);
    Wanted *files = g_new0(Wanted, names->len);
    bool changed = false;
    for (guint i = 0; i < names->len; i++) {
        const char *name = g_ptr_array_index(names, i);
        files[i] = from_file(source, name, g_strdup_printf("usr/src/" MODULE "-%s/%s", version, name), 0644, "");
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
    for (guint i = 0; i < names->len; i++)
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
