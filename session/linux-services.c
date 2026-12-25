/* List, start, stop and restart systemd's services, for XP's Management Console.
 *
 *   linux-services REQUEST
 *
 * LunaticOS's snap-in (xp-explorer/helpers/lunaticsvc.c) runs it as
 * C:\xp\bin\linux-services. REQUEST is a file of "key=value" lines (request.h)
 * with result=FILE:
 *
 *   op=list                    every service that systemd has loaded, and those
 *                              of ALSO, sorted by name, one a line:
 *                                unit TAB active TAB sub TAB 1|0 TAB description
 *                              (1: its commands are offered, see PROTECTED)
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

/* Listed even when systemd has not loaded them, if they are installed: it loads
 * a service that is off only when something asks for it. */
static const char *const ALSO[] = { "bluetooth.service", "ModemManager.service" };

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

    /* The rest of the array stays NULL, which ends the command. */
    const char *show[5 + G_N_ELEMENTS(ALSO) + 1] = { "--no-ask-password", "--no-pager", "show",
                                                     "--property=Id,LoadState,ActiveState,SubState,Description", "--" };
    guint n = 5;
    for (guint i = 0; i < G_N_ELEMENTS(ALSO); i++)
        if (!listed(services, ALSO[i]))
            show[n++] = ALSO[i];
    if (n > 5) {
        Refusal extra = { 0, NULL };
        text = systemctl(&extra, LIST_SECONDS, show);
        if (!text)   /* the list is of use without them */
            fprintf(stderr, "%s\n", extra.message);
        g_free(extra.message);
        char **blocks = g_strsplit(text ? text : "", "\n\n", -1);
        for (char **block = blocks; *block; block++) {
            GHashTable *p = request_parse(*block);
            const char *unit = request_text(p, "Id");
            if (*unit && usable(request_text(p, "LoadState")) && !listed(services, unit))
                add_service(services, unit, request_text(p, "ActiveState"), request_text(p, "SubState"),
                            request_text(p, "Description"));
            g_hash_table_destroy(p);
        }
        g_strfreev(blocks);
        g_free(text);
    }

    g_ptr_array_sort(services, by_name);
    GString *lines = g_string_new(NULL);
    for (guint i = 0; i < services->len; i++) {
        const Service *s = services->pdata[i];
        char *line = g_strdup_printf("%s%s\t%s\t%s\t%d\t%s", i ? "\n" : "", s->unit, s->active, s->sub,
                                     may_change(s->unit), s->description);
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
