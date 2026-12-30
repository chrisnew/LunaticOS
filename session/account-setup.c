/* Let XP's User Accounts change this computer's accounts, and XP's Network
 * Connections' Repair clear an interface's neighbour cache. Run as root.
 *
 *   sudo account-setup --user USER           apply it (scripts/setup.sh runs it)
 *   sudo account-setup --user USER --check   exit 1 when it needs applying
 *   sudo account-setup --undo                take it back
 *
 * USER is who logs on to the XP shell. It installs two files:
 *
 * - /usr/local/libexec/win4wine-account: a copy of the program of that name
 *   beside this one (session/account-root.c), owned by root, mode 0755. It is
 *   the only program polkit runs as root for accounts, and it runs only from
 *   there.
 * - /usr/share/polkit-1/actions/org.lunaticos.account.policy: the action, which
 *   pkexec may run only as that copy (`exec.path`), only in the active local
 *   session, and only after an administrator's password, which the session's
 *   permission prompt asks for (session/polkit-agent.c). That password then
 *   holds for a few minutes for the same parent process (auth_admin_keep,
 *   session/account.c's keeper).
 *
 * And the same for the Repair (session/network-root.c, session/settings.c
 * neigh-flush): /usr/local/libexec/win4wine-network and
 * /usr/share/polkit-1/actions/org.win4wine.network.policy.
 *
 * And for the Shared Folders console's list of visitors (session/shares-root.c,
 * session/smb-share.c): /usr/local/libexec/win4wine-shares and
 * /usr/share/polkit-1/actions/org.lunaticos.shares.policy. The rule of
 * session/samba-setup.c lets members of sambashare do that without a password.
 *
 * And for Control Panel's Windows Firewall (session/firewall-root.c,
 * session/firewall.c): /usr/local/libexec/win4wine-firewall and
 * /usr/share/polkit-1/actions/org.lunaticos.firewall.policy, with two actions,
 * told apart by the program's first argument: changing the firewall ("apply")
 * wants an administrator's password, seeing its state ("status") none.
 *
 * And for System Restore (session/restore-root.c, session/restore.c), which is
 * Timeshift: /usr/local/libexec/win4wine-restore and
 * /usr/share/polkit-1/actions/org.lunaticos.restore.policy. It asks for a password
 * each time.
 *
 * And for Security Center's Automatic Updates (session/updates-root.c,
 * session/security.c): /usr/local/libexec/win4wine-updates and
 * /usr/share/polkit-1/actions/org.lunaticos.updates.policy.
 *
 * And for the computer's certificates in XP's Certificates console
 * (session/certificates-root.c, session/certificates.c): /usr/local/libexec/win4wine-certificates,
 * /usr/share/polkit-1/actions/org.lunaticos.certificates.policy, and the hook
 * /etc/ca-certificates/update.d/lunaticos-chromium, by which Chromium follows Debian's
 * list. After a change the hook's program runs once, for what is in the list already.
 *
 * An earlier version also wrote
 * /etc/polkit-1/rules.d/50-lunaticos-accounts.rules, which let USER change
 * accounts without a password: applying removes it, and so does --undo. USER
 * is still taken, as scripts/setup.sh gives it, and changes nothing.
 *
 * Nothing else changes. Accounts are then changed through session/account.c,
 * which the XP shell's netplwiz calls.
 *
 * For tests: --root DIR stands for /, and --helpers DIR for the folder of this
 * program, where the programs to install are.
 *
 * bridge-wm/build.sh builds it into .local/bridge/account-setup. */
#define _GNU_SOURCE
#include <errno.h>
#include <glib.h>
#include <glib/gstdio.h>
#include <pwd.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define HELPER "usr/local/libexec/win4wine-account"
#define ACTION "usr/share/polkit-1/actions/org.lunaticos.account.policy"
/* An earlier version's rule, which let the changes through without a password. */
#define OLD_RULE "etc/polkit-1/rules.d/50-lunaticos-accounts.rules"
#define NETWORK_HELPER "usr/local/libexec/win4wine-network"
#define NETWORK_ACTION "usr/share/polkit-1/actions/org.win4wine.network.policy"
#define SHARES_HELPER "usr/local/libexec/win4wine-shares"
#define SHARES_ACTION "usr/share/polkit-1/actions/org.lunaticos.shares.policy"

#define FIREWALL_HELPER "usr/local/libexec/win4wine-firewall"
#define FIREWALL_ACTION "usr/share/polkit-1/actions/org.lunaticos.firewall.policy"

#define RESTORE_HELPER "usr/local/libexec/win4wine-restore"
#define RESTORE_ACTION "usr/share/polkit-1/actions/org.lunaticos.restore.policy"

#define UPDATES_HELPER "usr/local/libexec/win4wine-updates"
#define UPDATES_ACTION "usr/share/polkit-1/actions/org.lunaticos.updates.policy"

#define CERTIFICATES_HELPER "usr/local/libexec/win4wine-certificates"
#define CERTIFICATES_ACTION "usr/share/polkit-1/actions/org.lunaticos.certificates.policy"
/* (run-parts takes only names without a dot) */
#define CERTIFICATES_HOOK "etc/ca-certificates/update.d/lunaticos-chromium"
/* What the hook's program writes. */
#define CERTIFICATES_POLICY "etc/chromium/policies/managed/lunaticos-certificates.json"

#define POLICY_START \
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n" \
    "<!DOCTYPE policyconfig PUBLIC \"-//freedesktop//DTD PolicyKit Policy Configuration 1.0//EN\"\n" \
    " \"http://www.freedesktop.org/standards/PolicyKit/1/policyconfig.dtd\">\n" \
    "<policyconfig>\n"
#define POLICY_END "</policyconfig>\n"
/* ACTIVE is what the user of the local session needs; MORE, further annotations. */
#define POLICY_ACTION(id, description, description_ja, message, message_ja, path, active, more) \
    "  <action id=\"" id "\">\n" \
    "    <description>" description "</description>\n" \
    "    <description xml:lang=\"ja\">" description_ja "</description>\n" \
    "    <message>" message "</message>\n" \
    "    <message xml:lang=\"ja\">" message_ja "</message>\n" \
    "    <defaults>\n" \
    "      <allow_any>no</allow_any>\n" \
    "      <allow_inactive>no</allow_inactive>\n" \
    "      <allow_active>" active "</allow_active>\n" \
    "    </defaults>\n" \
    "    <annotate key=\"org.freedesktop.policykit.exec.path\">" path "</annotate>\n" more \
    "  </action>\n"
#define POLICY(id, description, description_ja, message, message_ja, path) \
    POLICY_START POLICY_ACTION(id, description, description_ja, message, message_ja, path, "auth_admin_keep", "") \
    POLICY_END
#define FIRST_ARGUMENT(word) \
    "    <annotate key=\"org.freedesktop.policykit.exec.argv1\">" word "</annotate>\n"

static const char ACTION_TEXT[] =
    POLICY("org.lunaticos.account", "Change user accounts from XP's User Accounts",
           "XP の [ユーザー アカウント] からユーザー アカウントを変更します",
           "Authentication is required to change user accounts", "ユーザー アカウントを変更するには認証が必要です",
           "/usr/local/libexec/win4wine-account");
static const char NETWORK_ACTION_TEXT[] =
    POLICY("org.win4wine.network", "Repair a network connection from XP's Network Connections",
           "XP の [ネットワーク接続] からネットワーク接続を修復します",
           "Authentication is required to repair a network connection", "ネットワーク接続を修復するには認証が必要です",
           "/usr/local/libexec/win4wine-network");
static const char SHARES_ACTION_TEXT[] =
    POLICY("org.lunaticos.shares", "See and disconnect the visitors of folders shared from XP",
           "XP で共有したフォルダーに接続しているユーザーを表示、切断します",
           "Authentication is required to see who uses the shared folders",
           "共有フォルダーの利用者を表示するには認証が必要です", "/usr/local/libexec/win4wine-shares");
static const char FIREWALL_ACTION_TEXT[] =
    POLICY_START
    POLICY_ACTION("org.lunaticos.firewall", "Change the firewall from XP's Control Panel",
                  "XP のコントロール パネルからファイアウォールを変更します",
                  "Authentication is required to change the firewall", "ファイアウォールを変更するには認証が必要です",
                  "/usr/local/libexec/win4wine-firewall", "auth_admin_keep", FIRST_ARGUMENT("apply"))
    POLICY_ACTION("org.lunaticos.firewall.status", "See the state of the firewall in XP's Control Panel",
                  "XP のコントロール パネルでファイアウォールの状態を表示します",
                  "Authentication is required to see the state of the firewall",
                  "ファイアウォールの状態を表示するには認証が必要です",
                  "/usr/local/libexec/win4wine-firewall", "yes", FIRST_ARGUMENT("status"))
    POLICY_END;
/* (allow_gui: Timeshift's windows are on the session's display) */
static const char RESTORE_ACTION_TEXT[] =
    POLICY_START
    POLICY_ACTION("org.lunaticos.restore", "Open XP's System Restore",
                  "XP の [システムの復元] を開きます",
                  "Authentication is required to open System Restore", "[システムの復元] を開くには認証が必要です",
                  "/usr/local/libexec/win4wine-restore", "auth_admin",
                  "    <annotate key=\"org.freedesktop.policykit.exec.allow_gui\">true</annotate>\n")
    POLICY_END;

static const char UPDATES_ACTION_TEXT[] =
    POLICY("org.lunaticos.updates", "Switch automatic updates from XP's Control Panel",
           "XP のコントロール パネルから自動更新を切り替えます",
           "Authentication is required to change Automatic Updates", "自動更新を変更するには認証が必要です",
           "/usr/local/libexec/win4wine-updates");

static const char CERTIFICATES_ACTION_TEXT[] =
    POLICY("org.lunaticos.certificates", "Change which certificates this computer trusts, from XP's Certificates",
           "XP の [証明書] からこのコンピューターが信頼する証明書を変更します",
           "Authentication is required to change which certificates this computer trusts",
           "このコンピューターが信頼する証明書を変更するには認証が必要です",
           "/usr/local/libexec/win4wine-certificates");
static const char CERTIFICATES_HOOK_TEXT[] =
    "#!/bin/sh\n"
    "# LunaticOS: Chromium follows the certificates of update-ca-certificates\n"
    "# (session/certificates-root.c).\n"
    "[ ! -x /usr/local/libexec/win4wine-certificates ] || exec /usr/local/libexec/win4wine-certificates follow\n";

/* The programs, each with the action it is run by. */
static const struct {
    const char *path, *program, *action, *text;
} PROGRAMS[] = {
    { HELPER, "win4wine-account", ACTION, ACTION_TEXT },
    { NETWORK_HELPER, "win4wine-network", NETWORK_ACTION, NETWORK_ACTION_TEXT },
    { SHARES_HELPER, "win4wine-shares", SHARES_ACTION, SHARES_ACTION_TEXT },
    { FIREWALL_HELPER, "win4wine-firewall", FIREWALL_ACTION, FIREWALL_ACTION_TEXT },
    { RESTORE_HELPER, "win4wine-restore", RESTORE_ACTION, RESTORE_ACTION_TEXT },
    { UPDATES_HELPER, "win4wine-updates", UPDATES_ACTION, UPDATES_ACTION_TEXT },
    { CERTIFICATES_HELPER, "win4wine-certificates", CERTIFICATES_ACTION, CERTIFICATES_ACTION_TEXT },
};
/* Two for each program, and the hook. */
#define FILES (2 * G_N_ELEMENTS(PROGRAMS) + 1)

static const char *root_dir = "/";

static char *path_of(const char *name)
{
    return g_build_filename(root_dir, name, NULL);
}

/* NAME, the user who logs on: one that exists and is not root. */
static void check_user(const char *name)
{
    bool ok = (*name >= 'a' && *name <= 'z') || *name == '_';
    for (const char *c = name + (ok ? 1 : 0); ok && *c; c++)
        ok = (*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9') || *c == '_' || *c == '-';
    if (!ok) {
        fprintf(stderr, "Not a user name: '%s'\n", name);
        exit(1);
    }
    struct passwd *entry = getpwnam(name);
    if (!entry) {
        fprintf(stderr, "No user %s\n", name);
        exit(1);
    }
    if (!entry->pw_uid) {
        fputs("The XP shell user must not be root\n", stderr);
        exit(1);
    }
}

/* What a file must hold. */
typedef struct {
    const char *name;
    char *data;
    gsize length;
    int mode;
} Wanted;

/* Each file's path and what it must hold; the programs are read from HELPERS. */
static void wanted(const char *helpers, Wanted files[FILES])
{
    for (size_t i = 0; i < G_N_ELEMENTS(PROGRAMS); i++) {
        char *source = g_build_filename(helpers, PROGRAMS[i].program, NULL);
        GError *error = NULL;
        files[i * 2] = (Wanted){ PROGRAMS[i].path, NULL, 0, 0755 };
        if (!g_file_get_contents(source, &files[i * 2].data, &files[i * 2].length, &error)) {
            fprintf(stderr, "%s (bridge-wm/build.sh builds it)\n", error->message);
            exit(1);
        }
        g_free(source);
        files[i * 2 + 1] = (Wanted){ PROGRAMS[i].action, g_strdup(PROGRAMS[i].text), strlen(PROGRAMS[i].text), 0644 };
    }
    files[FILES - 1] = (Wanted){ CERTIFICATES_HOOK, g_strdup(CERTIFICATES_HOOK_TEXT), strlen(CERTIFICATES_HOOK_TEXT), 0755 };
}

static bool holds(const Wanted *file)
{
    char *path = path_of(file->name), *data = NULL;
    gsize length = 0;
    bool same = g_file_get_contents(path, &data, &length, NULL) && length == file->length &&
                !memcmp(data, file->data, length);
    g_free(data);
    g_free(path);
    return same;
}

/* Whether the earlier version's rule is there, or may be: only root can look. */
static bool old_rule(void)
{
    char *path = path_of(OLD_RULE);
    struct stat st;
    bool there = !lstat(path, &st) || errno != ENOENT;
    g_free(path);
    return there;
}

static bool needed(const Wanted files[FILES])
{
    bool need = old_rule();
    for (size_t i = 0; i < FILES; i++)
        need |= !holds(&files[i]);
    return need;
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

/* Remove the old rule and write the files that differ; whether it changed anything. */
static bool apply(const Wanted files[FILES])
{
    bool changed = old_rule();
    char *rule = path_of(OLD_RULE);
    if (unlink(rule) && errno != ENOENT) {
        fprintf(stderr, "%s: %s\n", rule, g_strerror(errno));
        exit(1);
    }
    g_free(rule);
    for (size_t i = 0; i < FILES; i++)
        if (!holds(&files[i])) {
            write_file(&files[i]);
            changed = true;
        }
    return changed;
}

static void remove_file(const char *name)
{
    char *path = path_of(name);
    if (unlink(path) && errno != ENOENT) {
        fprintf(stderr, "%s: %s\n", path, g_strerror(errno));
        exit(1);
    }
    g_free(path);
}

static void undo(void)
{
    for (size_t i = 0; i < G_N_ELEMENTS(PROGRAMS); i++) {
        remove_file(PROGRAMS[i].path);
        remove_file(PROGRAMS[i].action);
    }
    remove_file(CERTIFICATES_HOOK);
    remove_file(CERTIFICATES_POLICY);
    remove_file(OLD_RULE);
}

int main(int argc, char **argv)
{
    gboolean check = FALSE, take_back = FALSE;
    char *user = NULL, *root = NULL, *helpers = NULL;
    GOptionEntry entries[] = {
        { "check", 0, 0, G_OPTION_ARG_NONE, &check, "exit 1 when it needs applying", NULL },
        { "undo", 0, 0, G_OPTION_ARG_NONE, &take_back, "take it back", NULL },
        { "user", 0, 0, G_OPTION_ARG_STRING, &user, "who logs on to the XP shell", "USER" },
        { "root", 0, G_OPTION_FLAG_HIDDEN, G_OPTION_ARG_FILENAME, &root, NULL, NULL },
        { "helpers", 0, G_OPTION_FLAG_HIDDEN, G_OPTION_ARG_FILENAME, &helpers, NULL, NULL },
        { NULL, 0, 0, 0, NULL, NULL, NULL },
    };
    GOptionContext *context = g_option_context_new(NULL);
    g_option_context_set_summary(context, "Let XP's User Accounts change this computer's accounts, and XP's Network\n"
                                          "Connections' Repair clear an interface's neighbour cache. Run as root.");
    g_option_context_add_main_entries(context, entries, NULL);
    GError *error = NULL;
    if (!g_option_context_parse(context, &argc, &argv, &error) || argc != 1 || (check && take_back)) {
        fprintf(stderr, "%s\nusage: account-setup --user USER [--check] | --undo\n", error ? error->message : "");
        return 2;
    }
    if (root)
        root_dir = root;
    if (take_back) {
        undo();
        puts("Accounts: win4wine-account, win4wine-network, win4wine-shares, win4wine-firewall, win4wine-restore, win4wine-updates and their polkit actions removed");
        return 0;
    }
    if (!user) {
        fputs("account-setup: --user is needed\n", stderr);
        return 2;
    }
    check_user(user);
    if (!helpers) {
        char *self = g_file_read_link("/proc/self/exe", NULL);
        helpers = g_path_get_dirname(self ? self : ".");
        g_free(self);
    }
    Wanted files[FILES];
    wanted(helpers, files);
    if (check)
        return needed(files) ? 1 : 0;
    if (!strcmp(root_dir, "/") && geteuid()) {
        fputs("Run this as root\n", stderr);
        return 1;
    }
    if (!apply(files)) {
        puts("Accounts: set up already");
        return 0;
    }
    /* What is in the list of certificates already, for Chromium. */
    if (!strcmp(root_dir, "/")) {
        char *follow[] = { (char *)"/" CERTIFICATES_HELPER, (char *)"follow", NULL };
        int status = 0;
        if (!g_spawn_sync(NULL, follow, NULL, G_SPAWN_DEFAULT, NULL, NULL, NULL, NULL, &status, NULL) || status)
            fputs("Certificates: Chromium's policy could not be written\n", stderr);
    }
    /* polkit reads its rules and actions again on its own: nothing to restart. */
    puts("Accounts: XP's User Accounts changes accounts, and Network Connections repairs a connection, "
         "after an administrator's password");
    return 0;
}
