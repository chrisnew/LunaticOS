/* What Control Panel's Security Center says, read from Linux, and the switch of
 * Automatic Updates.
 *
 *   security REQUEST    as wscui.cpl (xp-explorer/helpers/lunaticwsc.c) runs it
 *
 * REQUEST is a file of "key=value" lines, deleted as soon as it is read
 * (session/request.h), with result= and
 *
 *   op=updates on=0|1   switch the automatic updates (unattended-upgrades): it runs
 *                       session/updates-root.c through pkexec, which asks for an
 *                       administrator's password (session/account-setup.c). An answer of
 *                       ERROR_CANCELLED means that the password was not given,
 *                       ERROR_ACCESS_DENIED that polkit refused, ERROR_FILE_NOT_FOUND
 *                       that unattended-upgrades is not installed
 *   op=status           what is on. The answer:
 *
 *   firewall=0|1      whether UFW is switched on; no line when ufw is not installed
 *   updates=1..4      what APT does by itself: 1 nothing, 2 it looks for updates,
 *                     3 it downloads them too, 4 it installs them (unattended-upgrades)
 *   virus=BITS        only with ClamAV: 1 it checks files as they are opened (clamonacc
 *                     runs), 2 its list of viruses is at most a week old
 *
 * To read this needs no root. The firewall is switched on through the helper "firewall".
 *
 * bridge-wm/build.sh builds it into .local/bridge/security; w4w extras puts it
 * into C:\xp\bin. */
#include "request.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define UFW "/usr/sbin/ufw"
#define UFW_SWITCH "/etc/ufw/ufw.conf"
#define UNATTENDED_UPGRADE "/usr/bin/unattended-upgrade"
#define APT_TIMER "/etc/systemd/system/timers.target.wants/"
#define CLAMAV "/usr/sbin/clamonacc"
#define VIRUS_LISTS "/var/lib/clamav/"
#define WEEK (7 * 24 * 3600)
#define UPDATES_HELPER "/usr/local/libexec/win4wine-updates"

enum { FILE_NOT_FOUND = 2, ACCESS_DENIED = 5, CANCELLED = 1223 };
/* Seconds for a change: someone types a password. */
enum { CHANGING = 280 };
enum { UPDATES_INSTALLED = 4 };

static bool there(const char *path)
{
    return !access(path, F_OK);
}

static bool firewall_on(void)
{
    char *text = NULL;
    bool on = false;
    if (!g_file_get_contents(UFW_SWITCH, &text, NULL, NULL))
        return false;
    char **lines = g_strsplit(text, "\n", -1);
    for (char **line = lines; *line; line++)
        if (g_str_has_prefix(*line, "ENABLED="))
            on = !g_ascii_strncasecmp(*line + 8 + ((*line)[8] == '"'), "yes", 3);
    g_strfreev(lines);
    g_free(text);
    return on;
}

/* Whether APT's setting NAME in apt-config's DUMP says how often: "0" is never.
 * The last line of a name counts. */
static bool periodic(char **dump, const char *name, bool otherwise)
{
    char *start = g_strdup_printf("APT::Periodic::%s \"", name);
    bool set = otherwise;
    for (char **line = dump; *line; line++)
        if (!g_ascii_strncasecmp(*line, start, strlen(start))) {
            const char *value = *line + strlen(start);
            set = *value != '"' && !(value[0] == '0' && value[1] == '"');
        }
    g_free(start);
    return set;
}

/* As /usr/lib/apt/apt.systemd.daily goes about it, which two timers run. */
static int updates(void)
{
    char *argv[] = {(char *)"apt-config", (char *)"dump", NULL};
    char *out = NULL, *err = NULL;
    int state = 1;
    if (!run_capture(argv, 10, &out, &err) && out) {
        char **dump = g_strsplit(out, "\n", -1);
        if (periodic(dump, "Enable", true) && there(APT_TIMER "apt-daily.timer")) {
            if (periodic(dump, "Unattended-Upgrade", false) && there(UNATTENDED_UPGRADE) &&
                there(APT_TIMER "apt-daily-upgrade.timer"))
                state = UPDATES_INSTALLED;
            else if (periodic(dump, "Download-Upgradeable-Packages", false))
                state = 3;
            else if (periodic(dump, "Update-Package-Lists", false))
                state = 2;
        }
        g_strfreev(dump);
    }
    g_free(out);
    g_free(err);
    return state;
}

static bool runs(const char *name)
{
    DIR *processes = opendir("/proc");
    bool found = false;
    struct dirent *entry;
    while (processes && !found && (entry = readdir(processes))) {
        if (entry->d_name[0] < '0' || entry->d_name[0] > '9')
            continue;
        char *path = g_strdup_printf("/proc/%s/comm", entry->d_name), *text = NULL;
        if (g_file_get_contents(path, &text, NULL, NULL))
            found = !strcmp(g_strchomp(text), name);
        g_free(text);
        g_free(path);
    }
    if (processes)
        closedir(processes);
    return found;
}

static int virus_protection(void)
{
    static const char *const lists[] = {"daily.cld", "daily.cvd"};
    int bits = runs("clamonacc") ? 1 : 0;
    for (size_t i = 0; i < G_N_ELEMENTS(lists); i++) {
        struct stat info;
        char *path = g_strconcat(VIRUS_LISTS, lists[i], NULL);
        if (!stat(path, &info) && time(NULL) - info.st_mtime < WEEK)
            bits |= 2;
        g_free(path);
    }
    return bits;
}

static bool switch_updates(bool on, Refusal *why)
{
    char *argv[] = {(char *)"pkexec", (char *)"--disable-internal-agent", (char *)UPDATES_HELPER,
                    (char *)(on ? "on" : "off"), NULL};
    char *out = NULL, *err = NULL;
    int status = run_capture(argv, CHANGING, &out, &err);
    bool done = !status;
    if (status) {
        char *said = join_words(err ? err : "");
        refuse(why, status == 126 ? CANCELLED : status == 127 || status == RUN_MISSING ? ACCESS_DENIED :
                    status == 4 ? FILE_NOT_FOUND : ERROR_UNEXP_NET_ERR,
               "win4wine-updates ended with %d: %s", status, said);
        g_free(said);
    } else if ((updates() == UPDATES_INSTALLED) != on) {
        done = refuse(why, ERROR_UNEXP_NET_ERR, "another file in /etc/apt/apt.conf.d says otherwise");
    }
    g_free(out);
    g_free(err);
    return done;
}

static bool answer(GHashTable *request, char **reply, Refusal *why)
{
    const char *op = request_text(request, "op");
    if (!strcmp(op, "updates"))
        return switch_updates(!strcmp(request_text(request, "on"), "1"), why);
    if (strcmp(op, "status"))
        return refuse(why, ERROR_INVALID_PARAMETER, "no such request: %s", op);
    GString *text = g_string_new(NULL);
    if (there(UFW))
        g_string_append_printf(text, "firewall=%d\n", firewall_on());
    g_string_append_printf(text, "updates=%d\n", updates());
    if (there(CLAMAV))
        g_string_append_printf(text, "virus=%d\n", virus_protection());
    *reply = g_string_free(text, FALSE);
    return true;
}

static char *subject(GHashTable *request)
{
    (void)request;
    return g_strdup("");
}

int main(int argc, char **argv)
{
    if (argc != 2 || argv[1][0] == '-') {
        fputs("usage: security REQUEST\n\n"
              "What Security Center shows: the firewall, automatic updates and virus protection.\n"
              "REQUEST is a file of \"key=value\" lines (op=status, or op=updates with on=0 or 1;\n"
              "result=FILE), deleted as soon as it is read.\n", stderr);
        return 2;
    }
    return request_serve(argv[1], answer, subject);
}
