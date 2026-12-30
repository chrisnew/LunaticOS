/* What the set-up programs of kernel modules share (ipx-setup.c, eeepc-setup.c, wifi-setup.c):
 * files put in place as root, and a module's source in /usr/src that DKMS builds for
 * every kernel with headers. Include it once, after defining MODULE (the DKMS
 * package's name) and LABEL (what its messages start with). */
#include <errno.h>
#include <glib.h>
#include <glib/gstdio.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <unistd.h>

static const char *root_dir = "/";

static bool real(void)
{
    return !strcmp(root_dir, "/");
}

static char *path_of(const char *name)
{
    return g_build_filename(root_dir, name, NULL);
}

/* What a file must hold. */
typedef struct {
    char *name;
    char *data;
    gsize length;
    int mode;
} Wanted;

static Wanted from_file(const char *folder, const char *source, char *name, int mode, const char *hint)
{
    Wanted file = { name, NULL, 0, mode };
    char *path = g_build_filename(folder, source, NULL);
    GError *error = NULL;
    if (!g_file_get_contents(path, &file.data, &file.length, &error)) {
        fprintf(stderr, "%s%s\n", error->message, hint);
        exit(1);
    }
    g_free(path);
    return file;
}

/* The kernels the module is for (BUILD_EXCLUSIVE_KERNEL); NULL: all of them. */
static GRegex *only_kernels;

/* PACKAGE_VERSION of the source's dkms.conf; sets only_kernels too. */
static char *version_of(const char *source)
{
    char *path = g_build_filename(source, "dkms.conf", NULL), *text = NULL, *version = NULL;
    GMatchInfo *match = NULL;
    GRegex *regex = g_regex_new("^PACKAGE_VERSION=\"([0-9A-Za-z.]+)\"$", G_REGEX_MULTILINE, 0, NULL);
    if (g_file_get_contents(path, &text, NULL, NULL) && g_regex_match(regex, text, 0, &match))
        version = g_match_info_fetch(match, 1);
    if (!version) {
        fprintf(stderr, "%s: no PACKAGE_VERSION\n", path);
        exit(1);
    }
    g_match_info_free(match);
    g_regex_unref(regex);
    regex = g_regex_new("^BUILD_EXCLUSIVE_KERNEL=\"(.+)\"$", G_REGEX_MULTILINE, 0, NULL);
    if (g_regex_match(regex, text, 0, &match)) {
        char *pattern = g_match_info_fetch(match, 1);
        only_kernels = g_regex_new(pattern, 0, 0, NULL);
        g_free(pattern);
        if (!only_kernels) {
            fprintf(stderr, "%s: BUILD_EXCLUSIVE_KERNEL is no regular expression\n", path);
            exit(1);
        }
    }
    g_match_info_free(match);
    g_regex_unref(regex);
    g_free(text);
    g_free(path);
    return version;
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

/* Runs a command; its output only when it fails and is not expected to. */
static bool run(bool quiet, const char *first, ...)
{
    GPtrArray *command = g_ptr_array_new();
    va_list rest;
    char *output = NULL, *errors = NULL;
    GError *error = NULL;
    int status = 0;
    va_start(rest, first);
    for (const char *word = first; word; word = va_arg(rest, const char *))
        g_ptr_array_add(command, (char *)word);
    va_end(rest);
    g_ptr_array_add(command, NULL);
    bool done = g_spawn_sync(NULL, (char **)command->pdata, NULL, G_SPAWN_SEARCH_PATH, NULL, NULL, &output, &errors,
                             &status, &error) &&
                g_spawn_check_wait_status(status, &error);
    if (!done && !quiet)
        fprintf(stderr, "%s%s%s: %s\n", output ? output : "", errors ? errors : "", first, error->message);
    g_clear_error(&error);
    g_free(output);
    g_free(errors);
    g_ptr_array_free(command, TRUE);
    return done;
}

static bool has_headers(const char *kernel)
{
    char *build = g_build_filename("/lib/modules", kernel, "build", "Makefile", NULL);
    bool there = g_file_test(build, G_FILE_TEST_EXISTS);
    g_free(build);
    return there;
}

/* Whether DKMS has this version of the module installed for a kernel. */
static bool is_built(const char *version, const char *kernel)
{
    char *command[] = { "dkms", "status", "-m", MODULE, "-v", (char *)version, "-k", (char *)kernel, NULL };
    char *output = NULL;
    bool built = g_spawn_sync(NULL, command, NULL, G_SPAWN_SEARCH_PATH | G_SPAWN_STDERR_TO_DEV_NULL, NULL, NULL,
                              &output, NULL, NULL, NULL) &&
                 output && strstr(output, ": installed");
    g_free(output);
    return built;
}

/* Whether every kernel here that the module is for has it, building it where BUILD
 * says so. A running kernel that it is not for is no failure: it keeps its own. */
static bool kernels(const char *version, bool build)
{
    struct utsname this;
    bool good = true, running = false;
    GDir *modules = g_dir_open("/lib/modules", 0, NULL);
    const char *kernel;
    uname(&this);
    while (modules && (kernel = g_dir_read_name(modules))) {
        if (!has_headers(kernel) || (only_kernels && !g_regex_match(only_kernels, kernel, 0, NULL)))
            continue;
        bool built = is_built(version, kernel);
        if (!built && build) {
            printf(LABEL ": building the module for %s\n", kernel);
            fflush(stdout);
            built = run(false, "dkms", "install", "--force", "-m", MODULE, "-v", version, "-k", kernel, NULL);
        }
        good = good && built;
        running = running || !strcmp(kernel, this.release);
    }
    if (modules)
        g_dir_close(modules);
    if (!running && only_kernels && !g_regex_match(only_kernels, this.release, 0, NULL)) {
        if (build)
            printf(LABEL ": the module is not for the running kernel %s\n", this.release);
        return good;
    }
    if (!running && build)
        fprintf(stderr, LABEL ": no headers for the running kernel %s, so no module for it\n", this.release);
    return good && running;
}

/* Every installed version but KEEP (NULL: all of them). */
static bool remove_versions(const char *keep, bool really)
{
    char *folder = path_of("usr/src");
    GDir *sources = g_dir_open(folder, 0, NULL);
    const char *name;
    bool any = false;
    while (sources && (name = g_dir_read_name(sources))) {
        const char *version = name + strlen(MODULE "-");
        if (!g_str_has_prefix(name, MODULE "-") || (keep && !strcmp(version, keep)))
            continue;
        any = true;
        if (!really)
            continue;
        if (real())
            run(true, "dkms", "remove", "-m", MODULE, "-v", version, "--all", NULL);
        char *path = g_build_filename(folder, name, NULL);
        run(false, "rm", "-rf", "--", path, NULL);
        g_free(path);
    }
    if (sources)
        g_dir_close(sources);
    g_free(folder);
    return any;
}
