/* The Linux firewall (UFW) for Control Panel's Windows Firewall and for XP's
 * Sharing tab.
 *
 *   firewall REQUEST    as firewall.cpl (xp-explorer/helpers/lunaticfw.c) runs it
 *
 * REQUEST is a file of "key=value" lines, deleted as soon as it is read
 * (session/request.h), with result= and
 *
 *   op=status                 the state, as win4wine-firewall prints it
 *   op=lets service=NAME      1 when nothing keeps the service NAME (sharing, ssh,
 *                             games) out, else 0; while the firewall is off that
 *                             is read here, without starting anything as root
 *   op=let service=NAME       let the service NAME in, unless nothing keeps it out or
 *                             "Don't allow exceptions" is chosen: then nothing asks
 *                             for a password (the share provider, for a new share)
 *   op=apply words=N word1=... wordN=...
 *                             change it, in the words of win4wine-firewall
 *
 * Both run session/firewall-root.c through pkexec: reading asks nobody, a change
 * asks for an administrator's password (session/account-setup.c). An answer of
 * ERROR_CANCELLED means that the password was not given, ERROR_ACCESS_DENIED
 * that polkit refused, ERROR_FILE_NOT_FOUND that ufw is not installed.
 *
 * bridge-wm/build.sh builds it into .local/bridge/firewall; w4w extras puts it
 * into C:\xp\bin. */
#include "request.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HELPER "/usr/local/libexec/win4wine-firewall"
#define SWITCH "/etc/ufw/ufw.conf"

enum { FILE_NOT_FOUND = 2, ACCESS_DENIED = 5, CANCELLED = 1223 };
/* Seconds: for reading, and for a change, whose password someone types. */
enum { READING = 30, CHANGING = 280 };
#define MAX_WORDS 250

/* pkexec HELPER ARGUMENTS; its output, or NULL with WHY. */
static char *firewall_root(GPtrArray *arguments, int seconds, Refusal *why)
{
    g_ptr_array_insert(arguments, 0, (char *)"pkexec");
    g_ptr_array_insert(arguments, 1, (char *)"--disable-internal-agent");
    g_ptr_array_insert(arguments, 2, (char *)HELPER);
    g_ptr_array_add(arguments, NULL);
    char *out = NULL, *err = NULL;
    int status = run_capture((char **)arguments->pdata, seconds, &out, &err);
    if (status) {
        char *said = join_words(err ? err : "");
        refuse(why, status == 126 ? CANCELLED : status == 127 || status == RUN_MISSING ? ACCESS_DENIED :
                    status == 4 ? FILE_NOT_FOUND : ERROR_UNEXP_NET_ERR,
               "win4wine-firewall ended with %d: %s", status, said);
        g_free(said);
        g_free(out);
        out = NULL;
    }
    g_free(err);
    return out;
}

static char *status(Refusal *why)
{
    GPtrArray *arguments = g_ptr_array_new();
    g_ptr_array_add(arguments, (char *)"status");
    char *out = firewall_root(arguments, READING, why);
    g_ptr_array_free(arguments, TRUE);
    return out;
}

/* Whether the firewall is on; everyone may read that. */
static bool switched_on(void)
{
    char *text = NULL;
    bool on = false;
    if (!g_file_get_contents(SWITCH, &text, NULL, NULL))
        return false;
    char **lines = g_strsplit(text, "\n", -1);
    for (char **line = lines; *line; line++)
        if (g_str_has_prefix(*line, "ENABLED="))
            on = !g_ascii_strncasecmp(*line + 8 + ((*line)[8] == '"'), "yes", 3);
    g_strfreev(lines);
    g_free(text);
    return on;
}

static bool lets(const char *service, char **reply, Refusal *why)
{
    if (!switched_on()) {
        *reply = g_strdup("1");
        return true;
    }
    char *text = status(why);
    if (!text)
        return false;
    GHashTable *state = request_parse(text);
    const char *open = request_get(state, service);
    bool known = open != NULL;
    if (known)
        *reply = g_strdup(!strcmp(open, "1") && strcmp(request_text(state, "blocked"), "1") ? "1" : "0");
    else
        refuse(why, ERROR_INVALID_PARAMETER, "no service %s", service);
    g_hash_table_destroy(state);
    g_free(text);
    return known;
}

static bool change(GPtrArray *arguments, Refusal *why)
{
    char *out = firewall_root(arguments, CHANGING, why);
    g_ptr_array_free(arguments, TRUE);
    g_free(out);
    return out != NULL;
}

static bool let(const char *service, Refusal *why)
{
    char *text;
    if (!switched_on())
        return true;
    if (!(text = status(why)))
        return false;
    GHashTable *state = request_parse(text);
    bool known = request_get(state, service) != NULL;
    bool closed = !strcmp(request_text(state, service), "0") && strcmp(request_text(state, "blocked"), "1");
    g_hash_table_destroy(state);
    g_free(text);
    if (!known)
        return refuse(why, ERROR_INVALID_PARAMETER, "no service %s", service);
    if (!closed)
        return true;
    GPtrArray *arguments = g_ptr_array_new();
    char *word = g_strdup_printf("allow:%s", service);
    g_ptr_array_add(arguments, (char *)"apply");
    g_ptr_array_add(arguments, word);
    bool done = change(arguments, why);
    g_free(word);
    return done;
}

static bool apply(GHashTable *request, Refusal *why)
{
    int count = atoi(request_text(request, "words"));
    if (count < 1 || count > MAX_WORDS)
        return refuse(why, ERROR_INVALID_PARAMETER, "%d words", count);
    GPtrArray *arguments = g_ptr_array_new();
    g_ptr_array_add(arguments, (char *)"apply");
    for (int i = 1; i <= count; i++) {
        char key[16];
        g_snprintf(key, sizeof(key), "word%d", i);
        g_ptr_array_add(arguments, (char *)request_text(request, key));
    }
    return change(arguments, why);
}

static bool answer(GHashTable *request, char **reply, Refusal *why)
{
    const char *op = request_text(request, "op");
    if (!strcmp(op, "status"))
        return (*reply = status(why)) != NULL;
    if (!strcmp(op, "lets"))
        return lets(request_text(request, "service"), reply, why);
    if (!strcmp(op, "let"))
        return let(request_text(request, "service"), why);
    if (!strcmp(op, "apply"))
        return apply(request, why);
    return refuse(why, ERROR_INVALID_PARAMETER, "no such request: %s", op);
}

/* For the log: which service, or how many changes. */
static char *subject(GHashTable *request)
{
    const char *service = request_get(request, "service");
    return service ? g_strdup(service) : g_strdup_printf("%d", atoi(request_text(request, "words")));
}

int main(int argc, char **argv)
{
    if (argc != 2 || argv[1][0] == '-') {
        fputs("usage: firewall REQUEST\n\n"
              "The Linux firewall for Control Panel's Windows Firewall. REQUEST is a file of\n"
              "\"key=value\" lines (op=status; op=lets or op=let with service=; op=apply with words= and\n"
              "word1=...; result=FILE), deleted as soon as it is read.\n", stderr);
        return 2;
    }
    return request_serve(argv[1], answer, subject);
}
