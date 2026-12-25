/* The Linux firewall (UFW), for Control Panel's Windows Firewall. Runs as root,
 * through pkexec.
 *
 *   win4wine-firewall status          what UFW does, as lines (below)
 *   win4wine-firewall apply WORD...   change it, in the order given:
 *       on, off               switch the firewall
 *       block, unblock        "Don't allow exceptions": one rule before all
 *                             others that refuses every incoming connection
 *       allow:NAME            let the service NAME in (sharing, ssh, games)
 *       refuse:NAME           no longer
 *       open:PROTO:PORT:TEXT  let one port in (tcp or udp); TEXT is its name
 *       close:PROTO:PORTS     no longer (PROTO may be any, PORTS as status says)
 *       reset                 UFW as it was installed: off, without any rule
 *
 * "on" lets ssh in first when the ssh server is enabled, unless the same call
 * says refuse:ssh: a computer without a screen must stay reachable.
 *
 * status prints
 *   enabled=0|1               whether the firewall is on
 *   blocked=0|1               whether nothing at all may come in
 *   sshd=0|1                  whether the ssh server is enabled
 *   NAME=0|1                  for each service, whether it may come in
 *   port=PROTO PORTS TEXT     each other port anyone may come in through
 * whether the firewall is on or not. Rules it has no words for (from certain
 * addresses, outgoing, denied) are left out, and never touched but by reset.
 *
 * There is no other record of the rules than UFW's: they are read from
 * /etc/ufw/user.rules, where "ufw" keeps each as a "### tuple ###" line (to ask
 * ufw itself takes the EeePC a second), and changed by ufw only.
 *
 * Installed as /usr/local/libexec/win4wine-firewall, a root-owned copy of
 * .local/bridge/win4wine-firewall (session/account-setup.c makes it). It runs
 * only from there, as pkexec's caller, so that no file the user can write ever
 * runs as root. The actions are org.lunaticos.firewall, after an
 * administrator's password, and org.lunaticos.firewall.status, without one.
 *
 * session/firewall.c runs it. Exit status 0 when it worked, 2 for words it does
 * not know (nothing is changed then), 3 when ufw failed, 4 without ufw.
 *
 * Only the C library: nothing else is loaded into a program that runs as root.
 *
 * bridge-wm/build.sh builds it into .local/bridge/win4wine-firewall. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define INSTALLED "/usr/local/libexec/win4wine-firewall"
#define UFW "/usr/sbin/ufw"
#define SSHD "/usr/sbin/sshd"
#define SYSTEMCTL "/usr/bin/systemctl"
#define SWITCH "/etc/ufw/ufw.conf"
#define RULES "/etc/ufw/user.rules"
/* Seconds until a program is ended. */
#define TIMEOUT 60
#define MAX_RULES 512
#define MAX_WORDS 256
/* A name's bytes. */
#define NAME_BYTES 120

/* A rule that lets everyone in: through PORTS ("22", "139,445", "2300:2400")
 * by PROTO (tcp, udp or any). */
struct rule {
    char action[8], proto[8], ports[128], app[64], name[NAME_BYTES + 1];
};
static struct rule rules[MAX_RULES];
static int rule_count;
static bool enabled, blocked;

/* The services, each with up to two sets of ports. ssh's are asked of sshd. */
static char ssh_ports[128] = "22";
static const struct service {
    const char *name, *text;
    struct { const char *proto, *ports; } sets[2];
} SERVICES[] = {
    { "sharing", "File and Printer Sharing", { { "udp", "137,138" }, { "tcp", "139,445" } } },
    { "ssh", "Remote Login (SSH)", { { "tcp", ssh_ports } } },
    /* DirectPlay's (Microsoft's KB 240429). */
    { "games", "LAN Games (DirectPlay)", { { "udp", "2300:2400,47624" }, { "tcp", "2300:2400,47624" } } },
};
#define SERVICE_COUNT ((int)(sizeof(SERVICES) / sizeof(SERVICES[0])))

/* Refuse to run unless this is the installed copy, as root, from pkexec. */
static void check_setup(void)
{
    char self[PATH_MAX];
    ssize_t length = readlink("/proc/self/exe", self, sizeof(self) - 1);
    const char *problem = NULL;
    if (geteuid() != 0)
        problem = "win4wine-firewall runs as root (through pkexec)";
    else if (length < 0 || (self[length] = 0, strcmp(self, INSTALLED)))
        problem = "win4wine-firewall runs only from " INSTALLED;
    else if (!getenv("PKEXEC_UID"))
        problem = "win4wine-firewall runs only through pkexec";
    if (problem) {
        fprintf(stderr, "%s\n", problem);
        exit(1);
    }
}

/* Run ARGV, its output into OUT (SIZE bytes; NULL: nowhere). The exit status,
 * or -1. */
static int run(char *const argv[], char *out, size_t size)
{
    int pipes[2] = { -1, -1 };
    if (out && pipe2(pipes, O_CLOEXEC))
        return -1;
    pid_t child = fork();
    if (child < 0)
        return -1;
    if (!child) {
        char *environment[] = { "LC_ALL=C.UTF-8", "PATH=/usr/sbin:/usr/bin:/sbin:/bin", NULL };
        int null = open("/dev/null", O_RDWR);
        dup2(null, 0);
        dup2(out ? pipes[1] : null, 1);
        alarm(TIMEOUT); /* kept across execve */
        execve(argv[0], argv, environment);
        fprintf(stderr, "%s: %s\n", argv[0], strerror(errno));
        _exit(127);
    }
    if (out) {
        size_t length = 0;
        ssize_t n;
        close(pipes[1]);
        while (length < size - 1 && ((n = read(pipes[0], out + length, size - 1 - length)) > 0 ||
                                     (n < 0 && errno == EINTR)))
            if (n > 0)
                length += (size_t)n;
        out[length] = 0;
        close(pipes[0]);
    }
    int status;
    while (waitpid(child, &status, 0) < 0)
        if (errno != EINTR)
            return -1;
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

/* ---- What UFW does ------------------------------------------------------ */

/* PORTS as numbers and ranges: the element at *AT, which moves on. */
static bool next_range(const char **at, long *low, long *high)
{
    char *end;
    if (**at < '0' || **at > '9')
        return false;
    *low = *high = strtol(*at, &end, 10);
    if (*end == ':' && end[1] >= '0' && end[1] <= '9')
        *high = strtol(end + 1, &end, 10);
    *at = *end == ',' ? end + 1 : end;
    return true;
}

static bool valid_ports(const char *ports)
{
    long low, high;
    if (!*ports || strlen(ports) >= sizeof(rules[0].ports))
        return false;
    for (const char *at = ports; *at;) {
        const char *before = at;
        if (!next_range(&at, &low, &high) || low < 1 || high > 65535 || low > high || (*at && at[-1] != ','))
            return false;
        if (at - before > 12)
            return false;
    }
    return ports[strlen(ports) - 1] != ',';
}

/* Whether every port of INNER is one of OUTER's. */
static bool within(const char *inner, const char *outer)
{
    long low, high, from, to;
    while (next_range(&inner, &low, &high)) {
        bool found = false;
        for (const char *at = outer; !found && next_range(&at, &from, &to);)
            found = from <= low && high <= to;
        if (!found)
            return false;
    }
    return true;
}

static int hex(char c)
{
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

/* One "### tuple ###" line of UFW's: action, protocol, ports, to, source ports,
 * from, perhaps the two application profiles, direction, perhaps the comment
 * in hexadecimal. */
static void read_rule(char *line, bool first)
{
    char *fields[12], *save = NULL, *comment = NULL;
    int count = 0;
    for (char *word = strtok_r(line, " \n", &save); word && count < 12; word = strtok_r(NULL, " \n", &save)) {
        if (!strncmp(word, "comment=", 8))
            comment = word + 8;
        else
            fields[count++] = word;
    }
    if ((count != 7 && count != 9) || strcmp(fields[count - 1], "in") || strcmp(fields[3], "0.0.0.0/0") ||
        strcmp(fields[4], "any") || strcmp(fields[5], "0.0.0.0/0"))
        return;
    if (first && !strcmp(fields[0], "deny") && !strcmp(fields[1], "any") && !strcmp(fields[2], "any")) {
        blocked = true;
        return;
    }
    if ((strcmp(fields[0], "allow") && strcmp(fields[0], "limit")) || !valid_ports(fields[2]) ||
        (strcmp(fields[1], "tcp") && strcmp(fields[1], "udp") && strcmp(fields[1], "any")) ||
        rule_count == MAX_RULES)
        return;
    struct rule *rule = &rules[rule_count++];
    memset(rule, 0, sizeof(*rule));
    snprintf(rule->action, sizeof(rule->action), "%s", fields[0]);
    snprintf(rule->proto, sizeof(rule->proto), "%s", fields[1]);
    snprintf(rule->ports, sizeof(rule->ports), "%s", fields[2]);
    /* A profile's spaces are written as %20. */
    if (count == 9 && strcmp(fields[6], "-")) {
        size_t length = 0;
        for (char *c = fields[6]; *c && length < sizeof(rule->app) - 1; c++) {
            bool space = !strncmp(c, "%20", 3);
            rule->app[length++] = space ? ' ' : *c;
            c += space ? 2 : 0;
        }
    }
    size_t length = 0;
    for (; comment && length < NAME_BYTES && hex(comment[0]) >= 0 && hex(comment[1]) >= 0; comment += 2) {
        int byte = hex(comment[0]) * 16 + hex(comment[1]);
        rule->name[length++] = byte < 32 || byte == 127 ? ' ' : (char)byte;
    }
    if (!length && *rule->app)
        memcpy(rule->name, rule->app, sizeof(rule->app));
}

static void read_state(void)
{
    static const char mark[] = "### tuple ### ";
    char line[2048];
    bool first = true;
    enabled = blocked = false;
    rule_count = 0;
    FILE *file = fopen(SWITCH, "re");
    while (file && fgets(line, sizeof(line), file))
        if (!strncmp(line, "ENABLED=", 8))
            enabled = !strncasecmp(line + 8 + (line[8] == '"'), "yes", 3);
    if (file)
        fclose(file);
    if (!(file = fopen(RULES, "re")))
        return;
    while (fgets(line, sizeof(line), file)) {
        if (strncmp(line, mark, strlen(mark)))
            continue;
        read_rule(line + strlen(mark), first);
        first = false;
    }
    fclose(file);
}

static bool same_proto(const char *rule, const char *wanted)
{
    return !strcmp(rule, "any") || !strcmp(rule, wanted);
}

/* Whether all of SERVICE's ports are open. */
static bool allowed(const struct service *service)
{
    for (int i = 0; i < 2 && service->sets[i].proto; i++) {
        long low, high;
        for (const char *at = service->sets[i].ports; next_range(&at, &low, &high);) {
            char range[32];
            bool found = false;
            snprintf(range, sizeof(range), "%ld:%ld", low, high);
            for (int j = 0; j < rule_count && !found; j++)
                found = same_proto(rules[j].proto, service->sets[i].proto) && within(range, rules[j].ports);
            if (!found)
                return false;
        }
    }
    return true;
}

/* Whether RULE opens nothing but ports of SERVICE. */
static bool belongs(const struct rule *rule, const struct service *service)
{
    for (int i = 0; i < 2 && service->sets[i].proto; i++)
        if (same_proto(rule->proto, service->sets[i].proto) && within(rule->ports, service->sets[i].ports))
            return true;
    return false;
}

/* Whether the ssh server starts with the computer, or runs now; and its ports. */
static bool ssh_server(void)
{
    char *enabled_units[] = { SYSTEMCTL, "is-enabled", "--quiet", "ssh.service", NULL };
    char *socket[] = { SYSTEMCTL, "is-enabled", "--quiet", "ssh.socket", NULL };
    char *active[] = { SYSTEMCTL, "is-active", "--quiet", "ssh.service", NULL };
    if (access(SSHD, X_OK) ||
        (run(enabled_units, NULL, 0) && run(socket, NULL, 0) && run(active, NULL, 0)))
        return false;
    static char settings[65536];
    char *command[] = { SSHD, "-T", NULL }, *save = NULL, found[sizeof(ssh_ports)] = "";
    if (run(command, settings, sizeof(settings)))
        return true;
    for (char *line = strtok_r(settings, "\n", &save); line; line = strtok_r(NULL, "\n", &save)) {
        size_t length = strlen(found);
        if (!strncmp(line, "port ", 5) && length + strlen(line) < sizeof(found))
            snprintf(found + length, sizeof(found) - length, "%s%s", length ? "," : "", line + 5);
    }
    if (valid_ports(found))
        strcpy(ssh_ports, found);
    return true;
}

static int status(void)
{
    bool server = ssh_server();
    read_state();
    printf("enabled=%d\nblocked=%d\nsshd=%d\n", enabled, blocked, server);
    for (int i = 0; i < SERVICE_COUNT; i++)
        printf("%s=%d\n", SERVICES[i].name, allowed(&SERVICES[i]));
    for (int i = 0; i < rule_count; i++) {
        bool ours = false;
        for (int j = 0; j < SERVICE_COUNT; j++)
            ours |= belongs(&rules[i], &SERVICES[j]);
        if (!ours)
            printf("port=%s %s %s\n", rules[i].proto, rules[i].ports, rules[i].name);
    }
    return 0;
}

/* ---- Changes ------------------------------------------------------------ */

static bool ufw(char *const argv[])
{
    int code = run(argv, NULL, 0);
    if (code)
        fprintf(stderr, "ufw %s ended with %d\n", argv[1], code);
    return !code;
}

/* PORTS/PROTO, or only PORTS for any protocol. */
static char *target(char *buffer, size_t size, const char *proto, const char *ports)
{
    snprintf(buffer, size, strcmp(proto, "any") ? "%s/%s" : "%s", ports, proto);
    return buffer;
}

static bool add_rule(const char *proto, const char *ports, const char *name)
{
    char what[160];
    char *command[] = { UFW, "allow", target(what, sizeof(what), proto, ports), "comment", (char *)name, NULL };
    if (!*name)
        command[3] = NULL;
    return ufw(command);
}

static bool delete_rule(const struct rule *rule)
{
    char what[160];
    char *command[] = { UFW, "--force", "delete", (char *)rule->action,
                        *rule->app ? (char *)rule->app : target(what, sizeof(what), rule->proto, rule->ports), NULL };
    return ufw(command);
}

static const struct service *service_named(const char *name)
{
    for (int i = 0; i < SERVICE_COUNT; i++)
        if (!strcmp(SERVICES[i].name, name))
            return &SERVICES[i];
    return NULL;
}

static bool allow(const struct service *service)
{
    bool done = true;
    read_state();
    if (allowed(service))
        return true;
    for (int i = 0; i < 2 && service->sets[i].proto; i++)
        done &= add_rule(service->sets[i].proto, service->sets[i].ports, service->text);
    return done;
}

static bool close_rules(const struct service *service, const char *proto, const char *ports)
{
    bool done = true;
    read_state();
    for (int i = 0; i < rule_count; i++)
        if (service ? belongs(&rules[i], service)
                    : !strcmp(rules[i].proto, proto) && !strcmp(rules[i].ports, ports))
            done &= delete_rule(&rules[i]);
    return done;
}

/* A name ufw takes as a comment: no quotation mark of its own kind, one line. */
static bool valid_name(const char *name)
{
    if (strlen(name) > NAME_BYTES)
        return false;
    for (const unsigned char *c = (const unsigned char *)name; *c; c++)
        if (*c < 32 || *c == 127 || *c == '\'')
            return false;
    return true;
}

/* WORD's parts after its verb: "open:PROTO:PORT:TEXT" and "close:PROTO:PORTS". */
static bool split(const char *word, char proto[8], char ports[128], const char **text)
{
    const char *first = strchr(word, ':'), *second = first ? strchr(first + 1, ':') : NULL;
    const char *third = second && text ? strchr(second + 1, ':') : NULL;
    if (!second || (text && !third))
        return false;
    size_t length = (size_t)(second - first - 1), port_length = third ? (size_t)(third - second - 1) : strlen(second + 1);
    if (length >= 8 || port_length >= 128)
        return false;
    memcpy(proto, first + 1, length);
    proto[length] = 0;
    memcpy(ports, second + 1, port_length);
    ports[port_length] = 0;
    if (text)
        *text = third + 1;
    return (!strcmp(proto, "tcp") || !strcmp(proto, "udp") || (!text && !strcmp(proto, "any"))) && valid_ports(ports) &&
           (!text || (valid_name(*text) && ports[strspn(ports, "0123456789")] == 0));
}

/* Do WORD, or with CHECK only say whether it is one. */
static bool word(const char *text, bool check, bool keep_ssh)
{
    static char *const on[] = { UFW, "--force", "enable", NULL }, *const off[] = { UFW, "disable", NULL },
                *const block[] = { UFW, "prepend", "deny", "in", "from", "any", NULL },
                *const unblock[] = { UFW, "--force", "delete", "deny", "in", "from", "any", NULL },
                *const reset[] = { UFW, "--force", "reset", NULL };
    char proto[8], ports[128];
    const char *name;
    const struct service *service;
    if (!strcmp(text, "on"))
        return check || ((!keep_ssh || !ssh_server() || allow(service_named("ssh"))) && ufw(on));
    if (!strcmp(text, "off"))
        return check || ufw(off);
    if (!strcmp(text, "reset"))
        return check || ufw(reset);
    if (!strcmp(text, "block") || !strcmp(text, "unblock")) {
        bool wanted = *text == 'b';
        if (check)
            return true;
        read_state();
        return blocked == wanted || ufw(wanted ? block : unblock);
    }
    if (!strncmp(text, "allow:", 6) && (service = service_named(text + 6))) {
        if (check)
            return true;
        ssh_server(); /* for its ports */
        return allow(service);
    }
    if (!strncmp(text, "refuse:", 7) && (service = service_named(text + 7))) {
        if (check)
            return true;
        ssh_server();
        return close_rules(service, NULL, NULL);
    }
    if (!strncmp(text, "open:", 5) && split(text, proto, ports, &name))
        return check || add_rule(proto, ports, name);
    if (!strncmp(text, "close:", 6) && split(text, proto, ports, NULL))
        return check || close_rules(NULL, proto, ports);
    return false;
}

int main(int argc, char **argv)
{
    bool keep_ssh = true;
    check_setup();
    if (argc < 2 || (strcmp(argv[1], "status") && strcmp(argv[1], "apply")) ||
        (!strcmp(argv[1], "status") && argc != 2) || (!strcmp(argv[1], "apply") && (argc < 3 || argc > MAX_WORDS))) {
        fputs("usage: win4wine-firewall status | apply WORD...\n", stderr);
        return 2;
    }
    if (access(UFW, X_OK)) {
        fputs("ufw is not installed\n", stderr);
        return 4;
    }
    if (!strcmp(argv[1], "status"))
        return status();
    for (int i = 2; i < argc; i++) {
        if (!word(argv[i], true, false)) {
            fprintf(stderr, "Not known: %s\n", argv[i]);
            return 2;
        }
        keep_ssh &= strcmp(argv[i], "refuse:ssh") != 0;
    }
    for (int i = 2; i < argc; i++)
        if (!word(argv[i], false, keep_ssh))
            return 3;
    return 0;
}
