/* Open a new message in the Linux mail program, with files attached.
 *
 *   compose-mail REQUEST
 *
 * LunaticOS's MAPI provider (xp-explorer/helpers/lunaticmapi.c) runs it as C:\xp\bin\compose-mail. REQUEST is
 * a file of "key=value" lines (request.h) with result=FILE:
 *
 *   op=compose
 *   program=ID          the desktop file ID without ".desktop", as XP's registry has it (session/linux-clients.c);
 *                       without it, or if it is gone, Linux's default for mailto links
 *   toN=, ccN=, bccN=   addresses, N counting all of them from 0
 *   subject=            and textN= the text's pieces: "=" and the rest of a line, or "+" and a part of one
 *   fileN=PATH          a file to attach, with nameN=NAME if the message is to show another name, and copyN=1 if
 *                       the file will be deleted soon
 *
 * The result is "ok" once the program was started, or "error", a Windows error code and what went wrong.
 *
 * Not xdg-email: for Thunderbird it takes the names apart again, and one with an apostrophe, a comma or a percent
 * sign does not arrive (xdg-utils 1.2.1). What each program understands:
 *   Thunderbird   -compose "to=...,subject=...,attachment='file:///A,file:///B'", with everything else in
 *                 the values percent-encoded (its MsgComposeCommands.js, GetArgs)
 *   the others    a mailto link with attach=PATH for each file, as xdg-email gives it to them
 * Neither goes through a shell: GLib starts the program from its desktop entry.
 *
 * Files to copy go to ~/.cache/win4wine/mail/, each into a folder of its own; those of more than a week ago are
 * deleted at the next run. A program may read a file only when the message is sent. */
#include "request.h"

#include <gio/gdesktopappinfo.h>
#include <gio/gio.h>
#include <glib/gstdio.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define ERROR_FILE_NOT_FOUND 2
#define ERROR_CANNOT_COPY 82
#define ERROR_NOT_FOUND 1168
#define KEEP_SECONDS (7 * 24 * 60 * 60)

static const char *numbered(GHashTable *request, const char *key, guint number)
{
    char name[32];
    g_snprintf(name, sizeof(name), "%s%u", key, number);
    return request_get(request, name);
}

static void remove_tree(const char *path)
{
    GDir *directory = g_file_test(path, G_FILE_TEST_IS_SYMLINK) ? NULL : g_dir_open(path, 0, NULL);
    if (directory) {
        const char *name;
        while ((name = g_dir_read_name(directory))) {
            char *inside = g_build_filename(path, name, NULL);
            remove_tree(inside);
            g_free(inside);
        }
        g_dir_close(directory);
    }
    g_remove(path);
}

/* The folder of the copies, without those of more than a week ago. */
static char *copies(void)
{
    char *folder = g_build_filename(g_get_user_cache_dir(), "win4wine", "mail", NULL);
    g_mkdir_with_parents(folder, 0700);
    GDir *directory = g_dir_open(folder, 0, NULL);
    const char *name;
    while (directory && (name = g_dir_read_name(directory))) {
        char *old = g_build_filename(folder, name, NULL);
        GStatBuf info;
        if (!g_lstat(old, &info) && S_ISDIR(info.st_mode) && time(NULL) - info.st_mtime > KEEP_SECONDS)
            remove_tree(old);
        g_free(old);
    }
    if (directory)
        g_dir_close(directory);
    return folder;
}

/* A copy of PATH called NAME, or NULL with WHY. */
static char *copy_of(const char *path, const char *name, Refusal *why)
{
    char *folder = copies(), *own = g_build_filename(folder, "XXXXXX", NULL), *result = NULL;
    GError *error = NULL;
    if (g_mkdtemp_full(own, 0700)) {
        result = g_build_filename(own, name, NULL);
        GFile *from = g_file_new_for_path(path), *to = g_file_new_for_path(result);
        if (!g_file_copy(from, to, G_FILE_COPY_TARGET_DEFAULT_PERMS, NULL, NULL, NULL, &error)) {
            refuse(why, ERROR_CANNOT_COPY, "A file cannot be copied (error %d)", error->code);
            g_clear_error(&error);
            g_clear_pointer(&result, g_free);
        }
        g_object_unref(from);
        g_object_unref(to);
    } else
        refuse(why, ERROR_CANNOT_COPY, "No folder for a copy");
    g_free(own);
    g_free(folder);
    return result;
}

/* The files to attach, as their paths; NULL with WHY. */
static GPtrArray *attachments(GHashTable *request, Refusal *why)
{
    GPtrArray *files = g_ptr_array_new_with_free_func(g_free);
    const char *path;
    for (guint i = 0; (path = numbered(request, "file", i)); i++) {
        const char *wanted = numbered(request, "name", i);
        char *base = g_path_get_basename(path);
        const char *name = wanted && *wanted && !strchr(wanted, '/') && strcmp(wanted, ".") && strcmp(wanted, "..")
                               ? wanted : base;
        char *file = NULL;
        if (!g_path_is_absolute(path) || !g_file_test(path, G_FILE_TEST_IS_REGULAR) || access(path, R_OK))
            refuse(why, ERROR_FILE_NOT_FOUND, "File %u cannot be read", i + 1);
        else if (strcmp(name, base) || numbered(request, "copy", i))
            file = copy_of(path, name, why);
        else
            file = g_strdup(path);
        g_free(base);
        if (!file) {
            g_ptr_array_free(files, TRUE);
            return NULL;
        }
        g_ptr_array_add(files, file);
    }
    return files;
}

/* TEXT percent-encoded, all but letters, digits and "-._~", and what ALLOWED has. */
static char *encoded(const char *text, const char *allowed)
{
    return g_uri_escape_string(text, allowed, FALSE);
}

/* The addresses of KEY, separated by commas, encoded; "" without any. */
static char *addresses(GHashTable *request, const char *key)
{
    GString *list = g_string_new(NULL);
    for (guint i = 0; i < 1000; i++) {
        const char *address = numbered(request, key, i);
        if (!address)
            continue;
        if (list->len)
            g_string_append_c(list, ',');
        g_string_append(list, address);
    }
    char *plain = g_string_free(list, FALSE), *result = encoded(plain, NULL);
    g_free(plain);
    return result;
}

static char *message_text(GHashTable *request)
{
    GString *text = g_string_new(NULL);
    const char *piece;
    for (guint i = 0; (piece = numbered(request, "text", i)); i++)
        if (*piece) {
            g_string_append(text, piece + 1);
            if (*piece == '=')
                g_string_append(text, "\r\n");
        }
    char *plain = g_string_free(text, FALSE), *result = encoded(g_strchomp(plain), NULL);
    g_free(plain);
    return result;
}

/* What Thunderbird's -compose takes. */
static char *thunderbird_message(GHashTable *request, GPtrArray *files)
{
    static const char *const keys[] = { "to", "cc", "bcc" };
    GString *line = g_string_new(NULL);
    for (guint i = 0; i < G_N_ELEMENTS(keys); i++) {
        char *list = addresses(request, keys[i]);
        if (*list)
            g_string_append_printf(line, "%s=%s,", keys[i], list);
        g_free(list);
    }
    char *subject = encoded(request_text(request, "subject"), NULL), *text = message_text(request);
    if (*subject)
        g_string_append_printf(line, "subject=%s,", subject);
    if (*text)
        g_string_append_printf(line, "body=%s,", text);
    for (guint i = 0; i < files->len; i++) {
        char *path = encoded(files->pdata[i], "/");
        g_string_append_printf(line, "%sfile://%s%s", i ? "," : "attachment='", path, i + 1 < files->len ? "" : "'");
        g_free(path);
    }
    if (line->len && line->str[line->len - 1] == ',')
        g_string_truncate(line, line->len - 1);
    g_free(subject);
    g_free(text);
    return g_string_free(line, FALSE);
}

static void append_field(GString *link, const char *key, const char *value)
{
    if (*value)
        g_string_append_printf(link, "%c%s=%s", strchr(link->str, '?') ? '&' : '?', key, value);
}

static char *mailto_link(GHashTable *request, GPtrArray *files)
{
    char *to = addresses(request, "to"), *cc = addresses(request, "cc"), *bcc = addresses(request, "bcc"),
         *subject = encoded(request_text(request, "subject"), NULL), *text = message_text(request);
    GString *link = g_string_new("mailto:");
    g_string_append(link, to);
    append_field(link, "cc", cc);
    append_field(link, "bcc", bcc);
    append_field(link, "subject", subject);
    append_field(link, "body", text);
    for (guint i = 0; i < files->len; i++) {
        char *path = encoded(files->pdata[i], "/");
        append_field(link, "attach", path);
        g_free(path);
    }
    g_free(to);
    g_free(cc);
    g_free(bcc);
    g_free(subject);
    g_free(text);
    return g_string_free(link, FALSE);
}

static GDesktopAppInfo *mail_program(const char *key)
{
    GDesktopAppInfo *app = NULL;
    if (*key && !strchr(key, '/')) {
        char *id = g_strconcat(key, ".desktop", NULL);
        app = g_desktop_app_info_new(id);
        g_free(id);
    }
    if (!app) {
        GAppInfo *standard = g_app_info_get_default_for_type("x-scheme-handler/mailto", FALSE);
        if (standard && G_IS_DESKTOP_APP_INFO(standard))
            app = G_DESKTOP_APP_INFO(standard);
        else
            g_clear_object(&standard);
    }
    return app;
}

static bool is_thunderbird(const char *exec)
{
    char *lower = g_ascii_strdown(exec, -1);
    bool found = strstr(lower, "thunderbird") || strstr(lower, "icedove") || strstr(lower, "betterbird");
    g_free(lower);
    return found;
}

/* EXEC with -compose before the place where the link goes. */
static char *compose_exec(const char *exec)
{
    const char *place = strstr(exec, "%u");
    if (!place)
        place = strstr(exec, "%U");
    if (!place)
        return g_strconcat(exec, " -compose %u", NULL);
    char *before = g_strndup(exec, place - exec), *result = g_strconcat(before, "-compose %u", place + 2, NULL);
    g_free(before);
    return result;
}

/* Start APP with a new message. */
static bool start(GDesktopAppInfo *app, GHashTable *request, GPtrArray *files, Refusal *why)
{
    const char *group = G_KEY_FILE_DESKTOP_GROUP, *path = g_desktop_app_info_get_filename(app);
    GKeyFile *entry = g_key_file_new();
    GError *error = NULL;
    GDesktopAppInfo *changed = NULL;
    char *exec = NULL, *argument = NULL;
    bool ok = false;

    if (path && g_key_file_load_from_file(entry, path, G_KEY_FILE_KEEP_TRANSLATIONS, NULL) &&
        (exec = g_key_file_get_string(entry, group, G_KEY_FILE_DESKTOP_KEY_EXEC, NULL))) {
        /* This program ends at once: a request to start one over D-Bus would not get away any more. */
        g_key_file_remove_key(entry, group, G_KEY_FILE_DESKTOP_KEY_DBUS_ACTIVATABLE, NULL);
        if (is_thunderbird(exec)) {
            char *composing = compose_exec(exec);
            g_key_file_set_string(entry, group, G_KEY_FILE_DESKTOP_KEY_EXEC, composing);
            g_free(composing);
            argument = thunderbird_message(request, files);
        } else
            argument = mailto_link(request, files);
        changed = g_desktop_app_info_new_from_keyfile(entry);
    }
    if (changed) {
        GList *links = g_list_append(NULL, argument);
        ok = g_app_info_launch_uris(G_APP_INFO(changed), links, NULL, &error);
        g_list_free(links);
        g_object_unref(changed);
    }
    if (!ok)
        refuse(why, ERROR_NOT_FOUND, "%s: %s", g_app_info_get_id(G_APP_INFO(app)),
               error ? error->message : "nothing to start");
    g_clear_error(&error);
    g_free(argument);
    g_free(exec);
    g_key_file_free(entry);
    return ok;
}

static bool answer(GHashTable *request, char **reply, Refusal *why)
{
    GDesktopAppInfo *app = mail_program(request_text(request, "program"));
    if (!app)
        return refuse(why, ERROR_NOT_FOUND, "There is no mail program");
    GPtrArray *files = attachments(request, why);
    bool ok = files && start(app, request, files, why);
    if (files)
        g_ptr_array_free(files, TRUE);
    g_object_unref(app);
    return ok;
}

/* For the log: no names of files or people. */
static char *subject(GHashTable *request)
{
    guint files = 0;
    while (numbered(request, "file", files))
        files++;
    return g_strdup_printf("a message with %u files in %s", files, request_text(request, "program"));
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "Usage: compose-mail REQUEST\n");
        return 2;
    }
    /* A Linux program, which has no use for Wine's settings. */
    g_unsetenv("WINEDEBUG");
    g_unsetenv("WINEDLLOVERRIDES");
    if (g_chdir(g_get_home_dir()))
        fprintf(stderr, "compose-mail: no home folder\n");
    return request_serve(argv[1], answer, subject);
}
