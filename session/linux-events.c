/* Read systemd's journal, for XP's Event Viewer and the page Log of Linux
 * Services.
 *
 *   linux-events REQUEST
 *
 * LunaticOS's event log provider (xp-explorer/helpers/lunaticevents.c) and its
 * snap-in (lunaticsvc.c) run it as C:\xp\bin\linux-events. REQUEST is a file of
 * "key=value" lines (request.h) with result=FILE:
 *
 *   op=log   log=system        what the system wrote, without the next one
 *            log=security      who logged on, used sudo and the like
 *            log=application   what the user's own programs wrote
 *   op=unit  unit=NAME.service what a service wrote
 *
 * The result is "ok" and the newest entries, the oldest of them first, one a line:
 *   seconds since 1970 TAB E|W|I|S|F TAB 1|0 TAB source TAB text
 * E, W, I: error, warning, information; S, F: success and failure, in the
 * security log; 1: the user's own. In the text, \n and \t stand for a new line and
 * a tab, and \\ for a backslash.
 *
 * Only members of the groups systemd-journal or adm can read the journal, all
 * but their own entries. For others the answer is "error" and ACCESS_DENIED: no
 * password helps, and no group is given (plans/mmc.md, "Decisions of
 * 2026-12-25").
 *
 * journalctl is found in $PATH (the tests have one of their own). */
#include "request.h"
#include "w4w.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* Windows' error codes. */
#define FILE_NOT_FOUND 2
#define ACCESS_DENIED 5
#define NOT_SUPPORTED 50
#define SERVICE_REQUEST_TIMEOUT 1053

#define SECONDS 30
/* On the EeePC journalctl takes 0.6 s for 2000 entries. */
#define LOG_ENTRIES "2000"
#define UNIT_ENTRIES "200"
/* What is shown of one text, and what the provider (lunaticevents.c) and the
 * snap-in (linuxhelper.h) read at most. */
#define TEXT_BYTES 8000
#define LOG_BYTES 1000000
#define UNIT_BYTES 60000

/* syslog's facilities auth and authpriv. */
static bool is_security(const Json *entry)
{
    const char *facility = json_str(entry, "SYSLOG_FACILITY", "");
    return !strcmp(facility, "4") || !strcmp(facility, "10");
}

/* Whether the user may read the system's journal: 0, or an error code. */
static int system_access(void)
{
    static const char *const folders[] = { "/var/log/journal", "/run/log/journal" };
    const char *root = g_getenv("WIN4WINE_JOURNAL_ROOT"); /* the tests' */
    int error = FILE_NOT_FOUND;
    for (guint i = 0; i < G_N_ELEMENTS(folders); i++) {
        char *path = g_strconcat(root ? root : "", folders[i], NULL);
        GDir *machines = g_dir_open(path, 0, NULL);
        const char *name;
        while (error && machines && (name = g_dir_read_name(machines))) {
            char *file = g_build_filename(path, name, "system.journal", NULL);
            if (!access(file, R_OK))
                error = 0;
            else if (errno == EACCES)
                error = ACCESS_DENIED;
            g_free(file);
        }
        if (machines)
            g_dir_close(machines);
        g_free(path);
    }
    return error;
}

/* The field KEY of ENTRY as text: a string, or the bytes of one that is not
 * plain UTF-8. */
static char *field(const Json *entry, const char *key)
{
    const Json *value = json_get(entry, key);
    if (value && value->type == J_STRING)
        return g_strdup(value->string);
    if (!value || value->type != J_ARRAY)
        return g_strdup("");
    GString *bytes = g_string_new(NULL);
    for (guint i = 0; i < value->items->len; i++) {
        const Json *item = value->items->pdata[i];
        if (item->type == J_NUMBER && item->number >= 1 && item->number <= 255)
            g_string_append_c(bytes, (char)(int)item->number);
        else if (item->type == J_STRING) { /* the field given more than once: the first */
            g_string_assign(bytes, item->string);
            break;
        }
    }
    char *text = g_utf8_make_valid(bytes->str, -1);
    g_string_free(bytes, TRUE);
    return text;
}

/* TEXT for a line of the answer, without a terminal's colours. */
static void add_text(GString *line, const char *text)
{
    gsize start = line->len;
    for (const char *p = text; *p;) {
        if (line->len - start >= TEXT_BYTES) {
            g_string_append(line, " ...");
            return;
        }
        if (*p == 0x1b && p[1] == '[') {
            for (p += 2; *p && !(*p >= '@' && *p <= '~'); p++)
                ;
            if (*p)
                p++;
            continue;
        }
        const char *next = g_utf8_next_char(p);
        if (*p == '\n' || *p == '\t')
            g_string_append(line, *p == '\n' ? "\\n" : "\\t");
        else if (*p == '\\')
            g_string_append(line, "\\\\");
        else if ((unsigned char)*p < 0x20 || *p == 0x7f)
            g_string_append_c(line, ' ');
        else
            g_string_append_len(line, p, next - p);
        p = next;
    }
}

/* Whether a text of the security log tells of a failure. */
static bool tells_failure(const char *text)
{
    static const char *const words[] = { "fail", "incorrect password", "invalid user", "denied", "not allowed",
                                         "not in sudoers" };
    char *lower = g_utf8_strdown(text, -1);
    bool found = false;
    for (guint i = 0; i < G_N_ELEMENTS(words) && !found; i++)
        found = strstr(lower, words[i]) != NULL;
    g_free(lower);
    return found;
}

static char *entry_line(const Json *entry, bool security)
{
    char *text = field(entry, "MESSAGE"), *source = field(entry, "SYSLOG_IDENTIFIER");
    if (!*source) {
        g_free(source);
        source = field(entry, "_COMM");
    }
    int priority = atoi(json_str(entry, "PRIORITY", "6"));
    char own[16];
    snprintf(own, sizeof(own), "%u", (unsigned)getuid());
    GString *line = g_string_new(NULL);
    g_string_append_printf(line, "%" G_GINT64_FORMAT "\t%c\t%c\t",
                           g_ascii_strtoll(json_str(entry, "__REALTIME_TIMESTAMP", "0"), NULL, 10) / G_USEC_PER_SEC,
                           security ? tells_failure(text) ? 'F' : 'S' : priority <= 3 ? 'E' : priority == 4 ? 'W' : 'I',
                           strcmp(json_str(entry, "_UID", ""), own) ? '0' : '1');
    add_text(line, *source ? source : "unknown");
    g_string_append_c(line, '\t');
    add_text(line, text);
    g_free(text);
    g_free(source);
    return g_string_free(line, FALSE);
}

/* The newest ENTRIES that journalctl gives for MATCHES, those of WHICH kind only. */
typedef enum { ANY, SECURITY, NOT_SECURITY } Which;
static bool read_journal(const char *entries, gsize bytes, const char *const *matches, Which which, char **reply,
                         Refusal *why)
{
    GPtrArray *command = g_ptr_array_new();
    static const char *const fixed[] = { "journalctl", "--quiet", "--no-pager", "--all", "--output=json",
        "--output-fields=MESSAGE,PRIORITY,SYSLOG_IDENTIFIER,SYSLOG_FACILITY,_COMM,_UID", "--lines" };
    for (guint i = 0; i < G_N_ELEMENTS(fixed); i++)
        g_ptr_array_add(command, (gpointer)fixed[i]);
    g_ptr_array_add(command, (gpointer)entries);
    for (; *matches; matches++)
        g_ptr_array_add(command, (gpointer)*matches);
    g_ptr_array_add(command, NULL);
    char *out, *err;
    int status = run_capture((char **)command->pdata, SECONDS, &out, &err);
    g_ptr_array_free(command, TRUE);
    /* A user without any entry has no journal, and an empty log. */
    if (status && !(status > 0 && err && strstr(err, "No journal files"))) {
        char *message = join_words(err ? err : "");
        refuse(why, status == RUN_MISSING ? NOT_SUPPORTED : status == RUN_TIMEOUT ? SERVICE_REQUEST_TIMEOUT
                                                                                  : ERROR_UNEXP_NET_ERR,
               "journalctl: %s", *message ? message : status == RUN_TIMEOUT ? "no answer" : "it failed");
        g_free(message);
        g_free(out);
        g_free(err);
        return false;
    }
    /* From the end, so that the newest ones fit into the answer. */
    char **texts = g_strsplit(out ? out : "", "\n", -1);
    GPtrArray *lines = g_ptr_array_new_with_free_func(g_free);
    gsize size = 0;
    for (guint i = g_strv_length(texts); i--;) {
        Json *entry = *texts[i] ? json_parse(texts[i], NULL) : NULL;
        if (!entry)
            continue;
        if (which == ANY || (which == SECURITY) == is_security(entry)) {
            char *line = entry_line(entry, which == SECURITY);
            size += strlen(line) + 1;
            if (size > bytes) {
                g_free(line);
                json_free(entry);
                break;
            }
            g_ptr_array_add(lines, line);
        }
        json_free(entry);
    }
    GString *all = g_string_sized_new(size + 1);
    for (guint i = lines->len; i--;) {
        g_string_append(all, lines->pdata[i]);
        if (i)
            g_string_append_c(all, '\n');
    }
    g_ptr_array_free(lines, TRUE);
    g_strfreev(texts);
    g_free(out);
    g_free(err);
    *reply = g_string_free(all, FALSE);
    return true;
}

static bool may_read_system(Refusal *why)
{
    int error = system_access();
    if (error == ACCESS_DENIED)
        return refuse(why, error, "Only members of the group systemd-journal or adm can read this");
    return !error || refuse(why, error, "The system keeps no journal");
}

static bool read_log(GHashTable *request, char **reply, Refusal *why)
{
    const char *log = request_text(request, "log");
    if (!strcmp(log, "application")) {
        /* Without what came through syslog, as sshd's and sudo's entries do. */
        static const char *const matches[] = { "--user", "_TRANSPORT=stdout", "_TRANSPORT=journal", NULL };
        return read_journal(LOG_ENTRIES, LOG_BYTES, matches, ANY, reply, why);
    }
    bool security = !strcmp(log, "security");
    if (!security && strcmp(log, "system"))
        return refuse(why, FILE_NOT_FOUND, "There is no such log");
    static const char *const all[] = { "--system", NULL };
    static const char *const facilities[] = { "--system", "SYSLOG_FACILITY=4", "SYSLOG_FACILITY=10", NULL };
    return may_read_system(why) &&
           read_journal(LOG_ENTRIES, LOG_BYTES, security ? facilities : all, security ? SECURITY : NOT_SECURITY, reply,
                        why);
}

static bool valid_unit(const char *unit)
{
    if (*unit == '-' || !g_str_has_suffix(unit, ".service") || strlen(unit) > 255)
        return false;
    for (const char *p = unit; *p; p++)
        if (!g_ascii_isalnum(*p) && !strchr(":_.@\\-", *p))
            return false;
    return true;
}

static bool read_unit(GHashTable *request, char **reply, Refusal *why)
{
    const char *unit = request_text(request, "unit");
    if (!valid_unit(unit))
        return refuse(why, ERROR_INVALID_PARAMETER, "Not a service's name");
    char *option = g_strconcat("--unit=", unit, NULL);
    const char *const matches[] = { "--system", option, NULL };
    bool ok = may_read_system(why) && read_journal(UNIT_ENTRIES, UNIT_BYTES, matches, ANY, reply, why);
    g_free(option);
    return ok;
}

static bool answer(GHashTable *request, char **reply, Refusal *why)
{
    const char *op = request_get(request, "op");
    if (!g_strcmp0(op, "log"))
        return read_log(request, reply, why);
    if (!g_strcmp0(op, "unit"))
        return read_unit(request, reply, why);
    char *shown = py_repr(op);
    refuse(why, ERROR_INVALID_PARAMETER, "Unknown request: %s", shown);
    g_free(shown);
    return false;
}

static char *subject(GHashTable *request)
{
    return py_repr(request_get(request, request_get(request, "unit") ? "unit" : "log"));
}

int main(int argc, char **argv)
{
    if (argc != 2 || argv[1][0] == '-') {
        fputs("usage: linux-events REQUEST\n\n"
              "Read systemd's journal, for XP's Event Viewer and Linux Services. REQUEST is a\n"
              "file of \"key=value\" lines (op=log with log=system, security or application, or\n"
              "op=unit with unit=; result=FILE), deleted as soon as it is read.\n", stderr);
        return 2;
    }
    /* As request_serve(), but the log says only how it went: the entries are not
     * for a file that programs without the group can read. */
    GHashTable *request = request_read(argv[1]);
    if (!request)
        return 1;
    char *text = request_answer(request, answer), *about = subject(request);
    request_log(request, about, g_str_has_prefix(text, "ok\n") ? "ok" : text);
    int status = request_write_result(request_get(request, "result"), text, ".new") ? 0 : 1;
    g_free(about);
    g_free(text);
    request_free(request);
    return status;
}
