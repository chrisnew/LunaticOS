/* List, start, stop and restart systemd's services, for XP's Management Console.
 *
 *   linux-services REQUEST
 *
 * LunaticOS's snap-in (xp-explorer/helpers/lunaticsvc.c) runs it as
 * C:\xp\bin\linux-services. REQUEST is a file of "key=value" lines (request.h)
 * with result=FILE:
 *
 *   op=list                    every service that systemd has loaded, and the
 *                              installed ones that can be started, sorted by
 *                              name, one a line:
 *                                unit TAB active TAB sub TAB 1|0 TAB auto|manual TAB description
 *                              (1: its commands are offered, see PROTECTED;
 *                              auto: something starts it by itself)
 *   op=show                    unit=NAME.service; "key=value" lines (see show())
 *   op=start, stop, restart    unit=NAME.service
 *
 * The result is "ok" and the lines, or "error", a Windows error code and what
 * went wrong.
 *
 * A change needs an administrator's password: systemctl asks polkit, whose
 * agent shows the session's permission prompt (session/polkit-agent.c,
 * plans/uac.md). LunaticOS has no polkit rule for services. Only these three
 * commands may ask: every other one has --no-ask-password.
 *
 * systemctl says "Access denied" for a wrong password and for Cancel in the
 * prompt alike. The agent's file CANCELLED_NOTE tells them apart.
 *
 * systemctl is found in $PATH (the tests have one of their own). */
#include "request.h"
#include "w4w.h"

#include <fcntl.h>
#include <fnmatch.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

/* Windows' error codes. */
#define ACCESS_DENIED 5
#define NOT_SUPPORTED 50
#define SERVICE_REQUEST_TIMEOUT 1053
#define SERVICE_DOES_NOT_EXIST 1060
#define SERVICE_SPECIFIC_ERROR 1066
#define ERROR_CANCELLED 1223 /* the snap-in shows nothing for it */

#define CANCELLED_NOTE "win4wine-permission-cancelled" /* in $XDG_RUNTIME_DIR */

/* Reading takes a moment; a change waits for the password and for the service
 * itself (the snap-in waits a little longer). */
#define LIST_SECONDS 30
#define CHANGE_SECONDS 400
/* The snap-in reads 65535 bytes at most (linuxhelper.h, ANSWER_BYTES). */
#define REPLY_BYTES 60000

/* Where the unit files are, the first ones first: as systemd's own search path,
 * without the folders that are empty on Debian. Reading them takes milliseconds;
 * systemctl list-unit-files took 4 to 9 s on the EeePC. */
static const char *const FOLDERS[] = { "/etc/systemd/system", "/run/systemd/system", "/run/systemd/generator",
                                       "/usr/local/lib/systemd/system", "/usr/lib/systemd/system",
                                       "/run/systemd/generator.late" };

/* No commands for these, so that one click neither ends the session nor breaks
 * what LunaticOS manages itself (plans/mmc.md, "Services that cannot be changed
 * here"). The password decides about all others. */
static const char *const PROTECTED[] = {
    "lightdm", "display-manager", "polkit", "rtkit-daemon",                /* the session, and the prompt */
    "dbus", "dbus-broker", /* not dbus-org.bluez, a second name of bluetooth */
    "systemd-*", "initrd-*", "user@*", "user-runtime-dir@*", "emergency", "rescue", /* the system */
    "getty@*",                                                             /* the way back when the desktop hangs */
    "debug-shell",                                                         /* a root shell without a password */
    "smbd", "nmbd",                                                        /* smb-share's, with XP's shares */
};

typedef struct {
    char *unit, *active, *sub, *description;
    bool automatic;
} Service;

static void service_free(gpointer data)
{
    Service *s = data;
    g_free(s->unit);
    g_free(s->active);
    g_free(s->sub);
    g_free(s->description);
    g_free(s);
}

static bool is_protected(const char *unit)
{
    for (guint i = 0; i < G_N_ELEMENTS(PROTECTED); i++) {
        char *pattern = g_strconcat(PROTECTED[i], ".service", NULL);
        bool match = !fnmatch(pattern, unit, 0);
        g_free(pattern);
        if (match)
            return true;
    }
    return false;
}

/* Whether a service with these NAMES (separated by spaces) may be changed: none
 * of them, aliases included, is a protected one. */
static bool may_change(const char *names)
{
    char **list = g_strsplit(names, " ", -1);
    bool any = false, ok = true;
    for (char **name = list; *name; name++) {
        if (!**name)
            continue;
        any = true;
        ok = ok && !is_protected(*name);
    }
    g_strfreev(list);
    return any && ok;
}

/* systemctl's ARGUMENTS: its output, or NULL with WHY. */
static char *systemctl(Refusal *why, int seconds, const char *const *arguments)
{
    GPtrArray *command = g_ptr_array_new();
    g_ptr_array_add(command, "systemctl");
    for (; *arguments; arguments++)
        g_ptr_array_add(command, (gpointer)*arguments);
    g_ptr_array_add(command, NULL);
    char *out, *err;
    int status = run_capture((char **)command->pdata, seconds, &out, &err);
    g_ptr_array_free(command, TRUE);
    if (!status) {
        g_free(err);
        return out;
    }
    char *message = join_words(err ? err : "");
    if (status == RUN_MISSING)
        refuse(why, NOT_SUPPORTED, "There is no systemctl here");
    else if (status == RUN_TIMEOUT)
        refuse(why, SERVICE_REQUEST_TIMEOUT, "systemd did not answer in %d s%s", seconds,
               seconds == CHANGE_SECONDS ? "; the change may still happen" : "");
    else {
        char *lower = g_ascii_strdown(message, -1);
        bool denied = strstr(lower, "authentication required") || strstr(lower, "access denied");
        refuse(why, denied ? ACCESS_DENIED : SERVICE_SPECIFIC_ERROR, "%s", message);
        g_free(lower);
    }
    g_free(message);
    g_free(out);
    g_free(err);
    return NULL;
}

static bool usable(const char *load)
{
    return *load && strcmp(load, "not-found") && strcmp(load, "masked");
}

static void add_service(GPtrArray *services, const char *unit, const char *active, const char *sub,
                        const char *description)
{
    Service *s = g_new(Service, 1);
    s->unit = g_strdup(unit);
    s->active = g_strdup(active);
    s->sub = g_strdup(sub);
    s->description = g_strdup(description);
    s->automatic = false;
    for (char *p = s->description; *p; p++)
        if ((unsigned char)*p < 0x20 || *p == 0x7f)
            *p = ' ';
    g_ptr_array_add(services, s);
}

static bool listed(GPtrArray *services, const char *unit)
{
    for (guint i = 0; i < services->len; i++)
        if (!strcmp(((Service *)services->pdata[i])->unit, unit))
            return true;
    return false;
}

/* The path of a folder of unit files (tests have a root of their own). */
static char *folder_path(const char *folder)
{
    const char *root = g_getenv("WIN4WINE_UNIT_ROOT");
    return g_strconcat(root ? root : "", folder, NULL);
}

/* The Description of the unit file PATH, or "". */
static char *file_description(const char *path)
{
    char *text, *found = NULL;
    if (!g_file_get_contents(path, &text, NULL, NULL))
        return g_strdup("");
    char **lines = g_strsplit(text, "\n", -1);
    for (char **line = lines; *line && !found; line++)
        if (g_str_has_prefix(*line, "Description="))
            found = g_strstrip(g_utf8_make_valid(*line + strlen("Description="), -1));
    g_strfreev(lines);
    g_free(text);
    return found ? found : g_strdup("");
}

/* A unit file, a link to one elsewhere under the same name, or another name for one? */
typedef enum { UNIT_NONE, UNIT_FILE, UNIT_MASKED, UNIT_ALIAS } Kind;
static Kind unit_kind(const char *path, const char *name, char **real)
{
    char *link = g_file_read_link(path, NULL);
    Kind kind = UNIT_FILE;
    *real = NULL;
    if (link) {
        char *base = g_path_get_basename(link);
        if (!strcmp(link, "/dev/null"))
            kind = UNIT_MASKED;
        else if (strcmp(base, name)) {
            kind = UNIT_ALIAS;
            *real = g_strdup(base);
        }
        g_free(base);
        g_free(link);
    }
    if (kind == UNIT_FILE && !g_file_test(path, G_FILE_TEST_IS_REGULAR))
        kind = UNIT_NONE;
    return kind;
}

/* What the unit files say: INSTALLED, {unit: description}, and AUTOMATIC, the
 * set of units that something starts by itself: they are in a .wants or
 * .requires folder, or have a second name in /etc, which is what enabling a
 * unit makes. */
static void read_unit_files(GHashTable *installed, GHashTable *automatic)
{
    GHashTable *seen = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    for (guint i = 0; i < G_N_ELEMENTS(FOLDERS); i++) {
        char *folder = folder_path(FOLDERS[i]);
        GDir *files = g_dir_open(folder, 0, NULL);
        const char *name;
        while (files && (name = g_dir_read_name(files))) {
            char *path = g_build_filename(folder, name, NULL), *real;
            if (g_str_has_suffix(name, ".wants") || g_str_has_suffix(name, ".requires")) {
                /* The initrd's have done their work before this system runs. */
                GDir *wanted = g_str_has_prefix(name, "initrd") ? NULL : g_dir_open(path, 0, NULL);
                const char *unit;
                while (wanted && (unit = g_dir_read_name(wanted)))
                    if (g_str_has_suffix(unit, ".service"))
                        g_hash_table_add(automatic, g_strdup(unit));
                if (wanted)
                    g_dir_close(wanted);
            } else if (g_str_has_suffix(name, ".service") && !g_hash_table_contains(seen, name)) {
                Kind kind = unit_kind(path, name, &real);
                /* The first folder that has it counts. */
                g_hash_table_add(seen, g_strdup(name));
                if (kind == UNIT_FILE && !g_str_has_suffix(name, "@.service"))
                    g_hash_table_insert(installed, g_strdup(name), file_description(path));
                else if (kind == UNIT_ALIAS && !i)
                    g_hash_table_add(automatic, real), real = NULL;
                g_free(real);
            }
            g_free(path);
        }
        if (files)
            g_dir_close(files);
        g_free(folder);
    }
    g_hash_table_destroy(seen);
}

/* Adds the installed services that systemd has not loaded: it forgets one that
 * is off as soon as nothing asks for it. Only those that can be started here. */
static void add_unit_files(GPtrArray *services)
{
    GHashTable *installed = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
    GHashTable *automatic = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    GHashTableIter iter;
    gpointer unit, description;
    read_unit_files(installed, automatic);
    g_hash_table_iter_init(&iter, installed);
    while (g_hash_table_iter_next(&iter, &unit, &description))
        if (!is_protected(unit) && !listed(services, unit))
            add_service(services, unit, "inactive", "dead", description);
    for (guint i = 0; i < services->len; i++) {
        Service *s = services->pdata[i];
        s->automatic = g_hash_table_contains(automatic, s->unit);
    }
    g_hash_table_destroy(installed);
    g_hash_table_destroy(automatic);
}

/* UNIT as the console shows it: with ".service", apt-daily would come after apt-daily-upgrade. */
static char *shown_name(const char *unit)
{
    return g_strndup(unit, strlen(unit) - (g_str_has_suffix(unit, ".service") ? strlen(".service") : 0));
}

static gint by_name(gconstpointer a, gconstpointer b)
{
    const Service *x = *(Service *const *)a, *y = *(Service *const *)b;
    char *first = shown_name(x->unit), *second = shown_name(y->unit);
    int order = g_ascii_strcasecmp(first, second);
    g_free(first);
    g_free(second);
    return order ? order : strcmp(x->unit, y->unit);
}

static bool list(GHashTable *request, char **reply, Refusal *why)
{
    const char *const units[] = { "--no-ask-password", "--no-pager", "list-units", "--type=service", "--all",
                                  "--output=json", NULL };
    char *text = systemctl(why, LIST_SECONDS, units), *error = NULL;
    if (!text)
        return false;
    Json *all = json_parse(text, &error);
    g_free(text);
    if (!all || all->type != J_ARRAY) {
        refuse(why, SERVICE_SPECIFIC_ERROR, "systemctl list-units: %s", error ? error : "not a list");
        g_free(error);
        if (all)
            json_free(all);
        return false;
    }
    GPtrArray *services = g_ptr_array_new_with_free_func(service_free);
    for (guint i = 0; i < all->items->len; i++) {
        const Json *item = all->items->pdata[i];
        const char *unit = json_str(item, "unit", "");
        if (*unit && usable(json_str(item, "load", "")))
            add_service(services, unit, json_str(item, "active", ""), json_str(item, "sub", ""),
                        json_str(item, "description", ""));
    }
    json_free(all);

    add_unit_files(services);
    g_ptr_array_sort(services, by_name);
    GString *lines = g_string_new(NULL);
    for (guint i = 0; i < services->len; i++) {
        const Service *s = services->pdata[i];
        char *line = g_strdup_printf("%s%s\t%s\t%s\t%d\t%s\t%s", i ? "\n" : "", s->unit, s->active, s->sub,
                                     may_change(s->unit), s->automatic ? "auto" : "manual", s->description);
        bool fits = lines->len + strlen(line) <= REPLY_BYTES;
        if (fits)
            g_string_append(lines, line);
        g_free(line);
        if (!fits) {
            fprintf(stderr, "Only the first %u of %u services fit into the answer\n", i, services->len);
            break;
        }
    }
    g_ptr_array_free(services, TRUE);
    *reply = g_string_free(lines, FALSE);
    return true;
}

static bool valid_unit(const char *unit)
{
    if (*unit == '-' || !g_str_has_suffix(unit, ".service") || strlen(unit) == strlen(".service") ||
        strlen(unit) > 255)
        return false;
    for (const char *p = unit; *p; p++)
        if (!g_ascii_isalnum(*p) && !strchr(":_.@\\-", *p))
            return false;
    return true;
}

/* The services and sockets among UNITS (separated by spaces), added to OUT. */
static void add_related(GString *out, const char *units)
{
    char **list = g_strsplit(units, " ", -1);
    for (char **unit = list; *unit; unit++)
        if (g_str_has_suffix(*unit, ".service") || g_str_has_suffix(*unit, ".socket"))
            g_string_append_printf(out, "%s%s", out->len ? " " : "", *unit);
    g_strfreev(list);
}

/* The command line in systemctl's "ExecStart={ path=P ; argv[]=P A B ; ... }", or "". */
static char *command_line(const char *text)
{
    const char *start = strstr(text, "argv[]="), *end;
    if (!start)
        return g_strdup("");
    start += strlen("argv[]=");
    end = strstr(start, " ; ");
    return g_strndup(start, end ? (gsize)(end - start) : strcspn(start, "\n"));
}

static void add_value(GString *out, const char *key, const char *value)
{
    g_string_append_printf(out, "%s%s=", out->len ? "\n" : "", key);
    for (; *value; value++)
        g_string_append_c(out, (unsigned char)*value < 0x20 || *value == 0x7f ? ' ' : *value);
}

/* What the Properties window shows:
 *   description, active, sub, changeable (1|0), startup (auto|manual),
 *   command     what it runs; file: its unit file
 *   user        whom it runs as, empty for root
 *   since       when it was started, in seconds since 1970, if it is active
 *   memory      in bytes, if systemd counts it
 *   needs, needed    services and sockets, separated by spaces */
static bool show(GHashTable *request, char **reply, Refusal *why)
{
    const char *unit = request_text(request, "unit");
    if (!valid_unit(unit))
        return refuse(why, ERROR_INVALID_PARAMETER, "Not a service's name");
    const char *const command[] = { "--no-ask-password", "--no-pager", "--timestamp=unix", "show",
                                    "--property=Id,Names,LoadState,ActiveState,SubState,Description,ExecStart,FragmentPath,"
                                    "User,DynamicUser,ActiveEnterTimestamp,MemoryCurrent,Requires,Requisite,BindsTo,Wants,"
                                    "RequiredBy,BoundBy,WantedBy", "--", unit, NULL };
    char *text = systemctl(why, LIST_SECONDS, command);
    if (!text)
        return false;
    GHashTable *p = request_parse(text);
    if (!usable(request_text(p, "LoadState"))) {
        g_hash_table_destroy(p);
        g_free(text);
        return refuse(why, SERVICE_DOES_NOT_EXIST, "There is no service %s", unit);
    }
    GHashTable *installed = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
    GHashTable *automatic = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    read_unit_files(installed, automatic);
    GString *out = g_string_new(NULL), *needs = g_string_new(NULL), *needed = g_string_new(NULL);
    const char *active = request_text(p, "ActiveState"), *since = request_text(p, "ActiveEnterTimestamp");
    const char *memory = request_text(p, "MemoryCurrent");
    char *exec = command_line(request_text(p, "ExecStart"));
    add_value(out, "description", request_text(p, "Description"));
    add_value(out, "active", active);
    add_value(out, "sub", request_text(p, "SubState"));
    add_value(out, "changeable", may_change(request_text(p, "Names")) && may_change(unit) ? "1" : "0");
    add_value(out, "startup", g_hash_table_contains(automatic, unit) ||
                              g_hash_table_contains(automatic, request_text(p, "Id")) ? "auto" : "manual");
    add_value(out, "command", exec);
    add_value(out, "file", request_text(p, "FragmentPath"));
    add_value(out, "user", !strcmp(request_text(p, "DynamicUser"), "yes") && !*request_text(p, "User")
                               ? "(one of its own)" : request_text(p, "User"));
    add_value(out, "since", !strcmp(active, "active") && *since == '@' ? since + 1 : "");
    add_value(out, "memory", g_ascii_isdigit(*memory) ? memory : "");
    static const char *const uses[] = { "Requires", "Requisite", "BindsTo", "Wants" };
    static const char *const used_by[] = { "RequiredBy", "BoundBy", "WantedBy" };
    for (guint i = 0; i < G_N_ELEMENTS(uses); i++)
        add_related(needs, request_text(p, uses[i]));
    for (guint i = 0; i < G_N_ELEMENTS(used_by); i++)
        add_related(needed, request_text(p, used_by[i]));
    add_value(out, "needs", needs->str);
    add_value(out, "needed", needed->str);
    g_string_free(needs, TRUE);
    g_string_free(needed, TRUE);
    g_hash_table_destroy(installed);
    g_hash_table_destroy(automatic);
    g_hash_table_destroy(p);
    g_free(exec);
    g_free(text);
    *reply = g_string_free(out, FALSE);
    return true;
}

static bool change(GHashTable *request, char **reply, Refusal *why)
{
    const char *unit = request_text(request, "unit"), *verb = request_text(request, "op");
    if (!valid_unit(unit))
        return refuse(why, ERROR_INVALID_PARAMETER, "Not a service's name");
    const char *const show[] = { "--no-ask-password", "--no-pager", "show", "--property=Id,Names,LoadState", "--",
                                 unit, NULL };
    char *text = systemctl(why, LIST_SECONDS, show);
    if (!text)
        return false;
    GHashTable *p = request_parse(text);
    g_free(text);
    bool ok = true;
    if (!usable(request_text(p, "LoadState")))
        ok = refuse(why, SERVICE_DOES_NOT_EXIST, "There is no service %s", unit);
    /* The name asked for as well: every name systemd gives counts. */
    else if (!may_change(request_text(p, "Names")) || !may_change(request_text(p, "Id")) || !may_change(unit))
        ok = refuse(why, ACCESS_DENIED, "%s cannot be changed here", unit);
    g_hash_table_destroy(p);
    if (!ok)
        return false;
    const char *runtime = g_getenv("XDG_RUNTIME_DIR");
    char *note = runtime && *runtime ? g_build_filename(runtime, CANCELLED_NOTE, NULL) : NULL;
    if (note)
        unlink(note); /* an earlier one */
    /* Without --no-ask-password: polkit asks. */
    const char *const command[] = { "--no-pager", verb, "--", unit, NULL };
    text = systemctl(why, CHANGE_SECONDS, command);
    ok = text != NULL;
    if (!ok && why->code == ACCESS_DENIED && note && !unlink(note))
        refuse(why, ERROR_CANCELLED, "Cancelled in the permission prompt");
    g_free(note);
    g_free(text);
    return ok;
}

static bool answer(GHashTable *request, char **reply, Refusal *why)
{
    const char *op = request_get(request, "op");
    if (!g_strcmp0(op, "list"))
        return list(request, reply, why);
    if (!g_strcmp0(op, "show"))
        return show(request, reply, why);
    if (!g_strcmp0(op, "start") || !g_strcmp0(op, "stop") || !g_strcmp0(op, "restart"))
        return change(request, reply, why);
    char *shown = py_repr(op);
    refuse(why, ERROR_INVALID_PARAMETER, "Unknown request: %s", shown);
    g_free(shown);
    return false;
}

static char *subject(GHashTable *request)
{
    return py_repr(request_get(request, "unit"));
}

int main(int argc, char **argv)
{
    if (argc != 2 || argv[1][0] == '-') {
        fputs("usage: linux-services REQUEST\n\n"
              "List, start, stop and restart systemd's services, for XP's Management Console.\n"
              "REQUEST is a file of \"key=value\" lines (op=list, or op=start, stop or restart\n"
              "with unit=; result=FILE), deleted as soon as it is read.\n", stderr);
        return 2;
    }
    /* No terminal for systemctl, on which it would ask by itself. */
    int null = open("/dev/null", O_RDONLY);
    if (null > 0) {
        dup2(null, STDIN_FILENO);
        close(null);
    }
    return request_serve(argv[1], answer, subject);
}
