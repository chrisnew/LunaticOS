/* Mount and unmount network folders with gvfs, for XP's network drives: SMB
 * shares, and servers of SFTP, FTP, WebDAV and NFS (plans/network-folders.md).
 *
 *   net-connect REQUEST
 *
 * LunaticOS's network providers (xp-explorer/helpers/lunaticnp.c) run it as
 * C:\xp\bin\net-connect, and so does the watch over the drives
 * (session/netdrive-watch.c). REQUEST is a file they wrote into the user's
 * runtime directory, of UTF-8 lines "key=value"; it is deleted as soon as it
 * is read, since it may hold a password, which so never is on a command line:
 *
 *   op=mount, op=unmount, op=list or op=name (what op=mount would answer for a
 *                          folder that is connected; it connects nothing)
 *   op=spell               remote=, a UNC name in any case, in the spelling its
 *                          server has it in (spelling), as op=mount answers
 *   result=FILE            where the answer goes
 *   server=, share=        of an SMB share, \\server\share (a list has no share)
 *   remote=                of the others, as an address or as a UNC name (below)
 *   user=, domain=         to connect as; without them, as a guest
 *   password=              without it, only the keyring's passwords are tried
 *   save=1                 keep the password in the keyring ("Reconnect at logon")
 *   trust=FINGERPRINT      the user accepted this host key or certificate
 *   force=1                unmount although files are open
 *   letter=X               the drive that is being disconnected
 *
 * The names of what is not SMB (parse_remote):
 *
 *   sftp://user@host:2222/srv/files     \\host@SFTP@2222\srv\files
 *   ftp://host/                         \\host@FTP\FtpRoot   (sftp: SftpRoot)
 *   https://host/dav, davs://host/dav   \\host@SSL\DavWWWRoot\dav
 *   http://host:8080/dav                \\host@8080\DavWWWRoot\dav
 *   nfs://host/export                   \\host@NFS\export
 *
 * XP writes some of these names in capitals (a shortcut's), as its servers do not
 * care. These do: ~/.config/win4wine/network-folders has the names of the folders
 * that were connected, and network-shortcuts.c's lists the announced ones.
 *
 * WebDAV's are Windows' own, the rest follow their pattern. sftp://host is the
 * user's home folder there.
 *
 * Unmounting is refused while a program has a file open there, unless
 * forced: gvfs unmounts all the same, and XP asks first.
 *
 * A mounted folder is linked below $WINEPREFIX/dosdevices/unc, where Wine
 * resolves UNC names: SMB's as SERVER/SHARE, the others as deep as the mount
 * is (link_parts). The result is written in one piece, either
 *
 *   ok                        or    error
 *   unc/SERVER/SHARE (mount)        a Windows error code
 *   name<TAB>comment... (list)      what went wrong
 *
 * A server that nobody vouched for yet, by an unknown SSH host key or a
 * certificate without a known issuer, gives error UNKNOWN_SERVER, and what went
 * wrong is its fingerprint: the user is asked, and the request comes again with
 * trust=. One whose SSH key changed gives CHANGED_SERVER. ssh keeps the keys;
 * the certificates are kept in ~/.config/win4wine/trusted-certificates.
 *
 * For tests: --check reads calls of its functions as JSON lines on its input
 * ({"f": NAME, "a": [ARGUMENTS]}) and answers each with a JSON line; with
 * WIN4WINE_SMB_GVFS=PROGRAM no name is looked up and PROGRAM stands for gvfs:
 * it gets one argument, ["mount", URI, USER, DOMAIN, PASSWORD or null, SAVE],
 * ["list", ...the same], ["find", URI] or ["unmount", PATH, FORCE], and prints
 * {"path": ..., "root": ..., "home": ...}, {"shares": [[NAME, COMMENT], ...]},
 * {}, {"question": TEXT} (asked again as "mount trusted" when that is accepted)
 * or {"error": [CODE, MESSAGE]}.
 *
 * bridge-wm/build.sh builds it into .local/bridge/net-connect. */
#define _GNU_SOURCE
#include "request.h"
#include "w4w.h"

#include <dirent.h>
#include <errno.h>
#include <gio/gio.h>
#include <libintl.h>
#include <locale.h>
#include <netdb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

/* Windows' error codes. */
#define ACCESS_DENIED 5
#define BAD_NETPATH 53
#define NFS_PORT 2049
#define UNEXP_NET_ERR ERROR_UNEXP_NET_ERR
#define BAD_NET_NAME 67
#define INVALID_PARAMETER ERROR_INVALID_PARAMETER
#define NO_NETWORK 1222
#define SESSION_CREDENTIAL_CONFLICT 1219
/* ERROR_MUTUAL_AUTH_FAILED and ERROR_WRONG_TARGET_NAME, for lunaticnp.c. */
#define UNKNOWN_SERVER 1397
#define CHANGED_SERVER 1396
#define LOGON_FAILURE 1326
#define NOT_CONNECTED 2250
#define OPEN_FILES 2401

/* Within the minute and a half lunaticnp.dll waits. */
#define MOUNT_SECONDS 60
#define UNMOUNT_SECONDS 30
#define LIST_SECONDS 30
/* What lunaticnp.dll reads of a list of shares. */
#define MAX_SHARES 200
#define COMMENT_CHARS 80
/* Who asks for a server's shares without a user name. Browsing has no anonymous
 * logon in gvfs, and takes no empty password: a server that lets guests in
 * (Samba's "map to guest = Bad User", Windows' Guest account) takes a name it
 * does not know for a guest. */
#define GUEST "lunaticos-guest"
/* How long a share just mounted may take to answer: gvfsd-fuse gives I/O errors
 * for some 2 s after the same share was unmounted. */
#define SETTLE_SECONDS 5

/* NAME, a server or a share, is one component of a path. */
static bool check_name(const char *name, Refusal *why)
{
    bool bad = !*name || !strcmp(name, ".") || !strcmp(name, "..");
    for (const unsigned char *c = (const unsigned char *)name; *c && !bad; c++)
        bad = *c < 0x20 || strchr("\\/:*?\"<>|", *c);
    if (!bad)
        return true;
    char *shown = py_repr(name);
    refuse(why, BAD_NET_NAME, "Not a name of a server or share: %s", shown);
    g_free(shown);
    return false;
}

static gint compare_names(gconstpointer a, gconstpointer b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

/* The entry of FOLDER that is NAME in any case, as Windows reads names, or NAME. */
static char *existing(const char *folder, const char *name)
{
    GDir *dir = g_dir_open(folder, 0, NULL);
    if (!dir)
        return g_strdup(name);
    GPtrArray *entries = g_ptr_array_new_with_free_func(g_free);
    for (const char *entry; (entry = g_dir_read_name(dir));)
        g_ptr_array_add(entries, g_strdup(entry));
    g_dir_close(dir);
    g_ptr_array_sort(entries, compare_names);
    char *found = NULL;
    for (guint i = 0; i < entries->len && !found; i++)
        if (!strcmp(entries->pdata[i], name))
            found = g_strdup(name);
    for (guint i = 0; i < entries->len && !found; i++)
        if (same_folded(entries->pdata[i], name))
            found = g_strdup(entries->pdata[i]);
    g_ptr_array_free(entries, TRUE);
    return found ? found : g_strdup(name);
}

/* The link's path and "unc/SERVER/SHARE" of \\server\share in PREFIX, in the
 * spelling of what is there already. */
static void unc_names(const char *prefix, const char *server, const char *share, char **link, char **relative)
{
    char *unc = g_build_filename(prefix, "dosdevices/unc", NULL);
    char *there = existing(unc, server), *folder = g_build_filename(unc, there, NULL);
    char *name = existing(folder, share);
    *link = g_build_filename(folder, name, NULL);
    *relative = g_strdup_printf("unc/%s/%s", there, name);
    g_free(name);
    g_free(folder);
    g_free(there);
    g_free(unc);
}

/* The "user" or "domain" a gvfs mount's folder name holds ("" without one, as
 * for a guest). */
static char *link_login(const char *target, const char *key)
{
    char *pattern = g_strdup_printf("/[a-z]+(?:-[a-z]+)?:(?:[^/]*,)?%s=([^,/]*)", key), *value = NULL;
    GRegex *regex = g_regex_new(pattern, G_REGEX_RAW, 0, NULL);
    GMatchInfo *match = NULL;
    if (regex && g_regex_match(regex, target, 0, &match)) {
        char *found = g_match_info_fetch(match, 1);
        char *plain = g_uri_unescape_string(found, NULL);
        /* A %00 or what is no UTF-8: as it stands. */
        value = plain && g_utf8_validate(plain, -1, NULL) ? g_strdup(plain) : g_strdup(found);
        g_free(plain);
        g_free(found);
    }
    if (match)
        g_match_info_free(match);
    if (regex)
        g_regex_unref(regex);
    g_free(pattern);
    return value ? value : g_strdup("");
}

/* Whether a process of the user's has a file below PATH open. Folders do not
 * count: Explorer holds the ones its windows show. */
static bool open_files(const char *path)
{
    size_t length = strlen(path);
    while (length && path[length - 1] == '/')
        length--;
    char *prefix = g_strdup_printf("%.*s/", (int)length, path);
    bool found = false;
    DIR *proc = opendir("/proc");
    for (struct dirent *process; !found && proc && (process = readdir(proc));) {
        if (!g_ascii_isdigit(process->d_name[0]) || strspn(process->d_name, "0123456789") != strlen(process->d_name))
            continue;
        char *folder = g_strdup_printf("/proc/%s/fd", process->d_name);
        DIR *descriptors = opendir(folder);   /* NULL: another user's, or gone */
        for (struct dirent *fd; !found && descriptors && (fd = readdir(descriptors));) {
            if (fd->d_name[0] == '.')
                continue;
            char *name = g_strdup_printf("%s/%s", folder, fd->d_name);
            char *target = g_file_read_link(name, NULL);
            struct stat st;
            found = target && g_str_has_prefix(target, prefix) && !stat(name, &st) && S_ISREG(st.st_mode);
            g_free(target);
            g_free(name);
        }
        if (descriptors)
            closedir(descriptors);
        g_free(folder);
    }
    if (proc)
        closedir(proc);
    g_free(prefix);
    return found;
}

static bool looked_up(const char *name, void *data)
{
    (void)data;
    struct addrinfo hints = { .ai_socktype = SOCK_STREAM, .ai_flags = AI_IDN }, *found = NULL;
    if (getaddrinfo(name, "445", &hints, &found))
        return false;
    freeaddrinfo(found);
    return true;
}

/* The name to connect to SERVER by: itself, or its mDNS name (SERVER.local, as
 * Linux and macOS computers answer to) where only that is known. Names that
 * neither finds are left to Samba, which also asks by NetBIOS. */
static char *resolve(const char *server, bool (*lookup)(const char *name, void *data), void *data)
{
    if (lookup(server, data))
        return g_strdup(server);
    if (!strchr(server, '.')) {
        char *local = g_strconcat(server, ".local", NULL);
        if (lookup(local, data))
            return local;
        g_free(local);
    }
    return g_strdup(server);
}

static void quote(GString *out, const char *text)
{
    for (const unsigned char *c = (const unsigned char *)text; *c; c++) {
        if (g_ascii_isalnum(*c) || strchr("_.-~", *c))
            g_string_append_c(out, *c);
        else
            g_string_append_printf(out, "%%%02X", *c);
    }
}

static char *smb_uri(const char *host, const char *share, const char *user, const char *domain)
{
    GString *uri = g_string_new("smb://");
    if (*user) {
        if (*domain) {
            quote(uri, domain);
            g_string_append_c(uri, ';');
        }
        quote(uri, user);
        g_string_append_c(uri, '@');
    }
    quote(uri, host);
    g_string_append_c(uri, '/');
    quote(uri, share);
    return g_string_free(uri, FALSE);
}

/* Whether MESSAGE is gvfs's TEXT, in English or in the session's language. Of a
 * text with "%s" the part before that counts. */
static bool says(const char *message, const char *text)
{
    const char *forms[] = { text, dgettext("gvfs", text) };
    for (int i = 0; i < 2; i++) {
        const char *open = strstr(forms[i], "%s");
        if (open ? open > forms[i] && !strncmp(message, forms[i], open - forms[i]) : !strcmp(message, forms[i]))
            return true;
    }
    return false;
}

/* The Windows error of a failed mount: GIO's error NAME (G_IO_ERROR's nick)
 * and MESSAGE, and whether the server had ASKED for a password. */
static int error_code(const char *name, const char *message, bool asked)
{
    static const struct { const char *name; int code; } gio[] = {
        { "permission-denied", ACCESS_DENIED },
        { "host-not-found", BAD_NETPATH },
        { "host-unreachable", BAD_NETPATH },
        { "network-unreachable", BAD_NETPATH },
        { "connection-refused", BAD_NETPATH },
        { "timed-out", BAD_NETPATH },
        { "cancelled", BAD_NETPATH },
        { "not-connected", BAD_NETPATH },
        { "not-found", BAD_NET_NAME },
        { "busy", OPEN_FILES },
        /* GIO without gvfs: no session bus, or gvfs-backends is not installed. */
        { "not-supported", NO_NETWORK },
    };
    /* What gvfsd-smb only says in words: errno's texts, in the session's
     * language. In another than English they fall through to the last line. */
    static const struct { const char *text; int code; } words[] = {
        { "Connection refused", BAD_NETPATH }, { "No route to host", BAD_NETPATH },
        /* A name nothing resolves. */
        { "Invalid argument", BAD_NETPATH },
        { "timed out", BAD_NETPATH }, { "Network is unreachable", BAD_NETPATH },
        { "Host is down", BAD_NETPATH }, { "No such file or directory", BAD_NET_NAME },
        { "Permission denied", ACCESS_DENIED },
    };
    if (!strcmp(name, "failed-handled") && asked)
        return LOGON_FAILURE;
    /* What gvfs's other backends only say in words. */
    if (says(message, "Host key verification failed"))
        return CHANGED_SERVER;
    if (says(message, "Not a WebDAV enabled share"))
        return BAD_NET_NAME;
    if (says(message, "HTTP Error: %s") && strstr(message, "Not Found"))
        return BAD_NET_NAME;
    if (says(message, "HTTP Error: %s") && asked)   /* "Unauthorized", in the server's words */
        return LOGON_FAILURE;
    for (size_t i = 0; i < G_N_ELEMENTS(gio); i++)
        if (!strcmp(gio[i].name, name))
            return gio[i].code;
    for (size_t i = 0; i < G_N_ELEMENTS(words); i++)
        if (strstr(message, words[i].text))
            return words[i].code;
    return asked ? LOGON_FAILURE : BAD_NETPATH;
}

/* How wait_for_answer asks: the errno of a stat (0 when it answers), the time
 * and a pause. */
typedef struct {
    int (*stat)(const char *path, void *data);
    double (*clock)(void *data);
    void (*sleep)(double seconds, void *data);
    void *data;
} Asking;

static int real_stat(const char *path, void *data)
{
    (void)data;
    struct stat st;
    return stat(path, &st) ? errno : 0;
}

static double real_clock(void *data)
{
    (void)data;
    return monotonic();
}

static void real_sleep(double seconds, void *data)
{
    (void)data;
    g_usleep((gulong)(seconds * G_USEC_PER_SEC));
}

/* Wait until the share mounted at PATH answers. One whose server has gone
 * stays mounted ("already mounted"), and is not one to link. */
static bool wait_for_answer(const char *path, const Asking *ask, Refusal *why)
{
    char *probe = g_build_filename(path, ".lunaticos-probe", NULL);
    double start = ask->clock(ask->data);
    for (;;) {
        /* The folder itself may be answered without the server: ask for a
         * file, first, so that a dead share costs one timeout. What the server
         * says of a name that is not on the share, or not to be seen, is an
         * answer all the same. */
        int failed = ask->stat(probe, ask->data);
        if (!failed || failed == ENOENT || failed == EACCES || failed == EPERM)
            failed = ask->stat(path, ask->data);
        if (!failed) {
            g_free(probe);
            return true;
        }
        if (ask->clock(ask->data) - start >= SETTLE_SECONDS) {
            g_free(probe);
            return refuse(why, BAD_NETPATH, "The share does not answer: %s", g_strerror(failed));
        }
        ask->sleep(0.25, ask->data);
    }
}

/* gvfs through GIO, one operation at a time in a main loop of its own ------------ */

typedef struct {
    GMainLoop *loop;
    GCancellable *cancellable;
    GAsyncResult *result;
    guint timer;
} Wait;

static gboolean wait_expired(gpointer data)
{
    Wait *wait = data;
    wait->timer = 0;
    g_cancellable_cancel(wait->cancellable);
    return G_SOURCE_REMOVE;
}

/* An operation that gets SECONDS: start it with wait->cancellable, wait_done
 * and the wait, then wait_run. */
static Wait *wait_new(int seconds)
{
    Wait *wait = g_new0(Wait, 1);
    wait->loop = g_main_loop_new(NULL, FALSE);
    wait->cancellable = g_cancellable_new();
    wait->timer = g_timeout_add_seconds(seconds, wait_expired, wait);
    return wait;
}

static void wait_done(GObject *source, GAsyncResult *result, gpointer data)
{
    (void)source;
    Wait *wait = data;
    wait->result = g_object_ref(result);
    g_main_loop_quit(wait->loop);
}

static GAsyncResult *wait_run(Wait *wait)
{
    g_main_loop_run(wait->loop);
    if (wait->timer)
        g_source_remove(wait->timer);
    wait->timer = 0;
    return wait->result;
}

static void wait_free(Wait *wait)
{
    if (wait->result)
        g_object_unref(wait->result);
    g_object_unref(wait->cancellable);
    g_main_loop_unref(wait->loop);
    g_free(wait);
}

/* "connection-refused" and the like, of a GError. */
static const char *error_name(const GError *error)
{
    if (error->domain != G_IO_ERROR)
        return "";
    GEnumClass *names = g_type_class_ref(G_TYPE_IO_ERROR_ENUM);
    GEnumValue *value = g_enum_get_value(names, error->code);
    const char *name = value ? value->value_nick : "";
    g_type_class_unref(names);
    return name;
}

typedef struct {
    const char *user, *domain, *password;   /* password NULL: none given */
    GPasswordSave save;
    bool guest;
    int asked;
    /* Of a server that identifies itself: whether a fingerprint is accepted, and
     * the one that was not. */
    bool (*trusted)(const char *fingerprint, void *data);
    void *data;
    char *unknown;
    bool fresh;   /* mounted by this request, not before */
} Login;

/* The fingerprint in gvfs's question about a server's identity, whose words are
 * in the session's language: an SSH key's "SHA256:..." or a certificate's 20
 * bytes in hexadecimal. NULL for another question. */
static char *fingerprint(const char *question)
{
    GRegex *regex = g_regex_new("SHA256:[A-Za-z0-9+/]{43}|(?:[0-9A-Fa-f]{2}[ :]){19}[0-9A-Fa-f]{2}", 0, 0, NULL);
    GMatchInfo *match = NULL;
    char *found = regex && g_regex_match(regex, question, 0, &match) ? g_match_info_fetch(match, 0) : NULL;
    if (match)
        g_match_info_free(match);
    if (regex)
        g_regex_unref(regex);
    return found;
}

/* gvfs asks whether to go on with a server it does not know. Its choices are
 * Yes and No, in this order; it takes a question that is aborted for Yes. */
static void ask_question(GMountOperation *operation, const char *message, GStrv choices, gpointer data)
{
    (void)choices;
    Login *login = data;
    char *print = fingerprint(message);
    bool yes = print && login->trusted && login->trusted(print, login->data);
    if (!yes) {
        g_free(login->unknown);
        login->unknown = g_strdup(print ? print : "?");
    }
    g_free(print);
    g_mount_operation_set_choice(operation, yes ? 0 : 1);
    g_mount_operation_reply(operation, G_MOUNT_OPERATION_HANDLED);
}

static void ask_password(GMountOperation *operation, const char *message, const char *default_user,
                         const char *default_domain, GAskPasswordFlags flags, gpointer data)
{
    (void)message;
    (void)default_user;
    Login *login = data;
    GMountOperationResult reply = G_MOUNT_OPERATION_ABORTED;
    /* Asked again, what was given is wrong. */
    if (++login->asked == 1) {
        if (*login->user && login->password) {
            g_mount_operation_set_username(operation, login->user);
            g_mount_operation_set_domain(operation, *login->domain ? login->domain : default_domain);
            g_mount_operation_set_password(operation, login->password);
            g_mount_operation_set_password_save(operation, login->save);
            reply = G_MOUNT_OPERATION_HANDLED;
        } else if (!*login->user && !login->password && (flags & G_ASK_PASSWORD_ANONYMOUS_SUPPORTED)) {
            g_mount_operation_set_anonymous(operation, TRUE);
            reply = G_MOUNT_OPERATION_HANDLED;
        } else if (!*login->user && !login->password && login->guest) {
            g_mount_operation_set_username(operation, GUEST);
            g_mount_operation_set_domain(operation, default_domain);
            g_mount_operation_set_password(operation, GUEST);
            g_mount_operation_set_password_save(operation, G_PASSWORD_SAVE_NEVER);
            reply = G_MOUNT_OPERATION_HANDLED;
        }
    }
    g_mount_operation_reply(operation, reply);
}

/* Mount what URI is on, unless it is mounted already; its GFile, or NULL.
 * LOGIN's save is how long to keep a password. With its guest, a server that asks
 * who is there, and takes no anonymous logon, is told GUEST. */
static GFile *attach(const char *uri, Login *login, Refusal *why)
{
    GMountOperation *operation = g_mount_operation_new();
    g_signal_connect(operation, "ask-password", G_CALLBACK(ask_password), login);
    g_signal_connect(operation, "ask-question", G_CALLBACK(ask_question), login);
    GFile *file = g_file_new_for_uri(uri);
    Wait *wait = wait_new(MOUNT_SECONDS);
    g_file_mount_enclosing_volume(file, G_MOUNT_MOUNT_NONE, operation, wait->cancellable, wait_done, wait);
    GError *error = NULL;
    login->fresh = g_file_mount_enclosing_volume_finish(file, wait_run(wait), &error);
    if (!login->fresh && strcmp(error_name(error), "already-mounted")) {
        if (login->unknown)
            refuse(why, UNKNOWN_SERVER, "%s", login->unknown);
        else
            refuse(why, error_code(error_name(error), error->message, login->asked > 0), "%s", error->message);
        g_clear_object(&file);
    }
    g_clear_error(&error);
    wait_free(wait);
    g_object_unref(operation);
    g_free(login->unknown);
    login->unknown = NULL;
    return file;
}

static const Asking REAL = { real_stat, real_clock, real_sleep, NULL };

/* What is mounted: the local path of its root, the folder of the server that this
 * is, and the folder that gvfs would open (the user's home, for sftp). */
typedef struct {
    char *path, *root, *home;
} Mounted;

static void mounted_clear(Mounted *m)
{
    g_free(m->path);
    g_free(m->root);
    g_free(m->home);
    memset(m, 0, sizeof(*m));
}

/* The path of a URI, unescaped: "/" for one without. */
static char *uri_path(const char *uri)
{
    const char *start = strstr(uri, "://"), *slash = start ? strchr(start + 3, '/') : NULL;
    char *path = slash ? g_uri_unescape_string(slash, NULL) : NULL;
    return path ? path : g_strdup("/");
}

static char *location_path(GFile *location)
{
    char *uri = g_file_get_uri(location), *path = uri_path(uri);
    g_free(uri);
    return path;
}

/* Where FILE is mounted; false with WHY. */
static bool find_mount(GFile *file, int missing, Mounted *found, Refusal *why)
{
    GError *error = NULL;
    GMount *mount = g_file_find_enclosing_mount(file, NULL, &error);
    if (!mount) {
        refuse(why, missing, "%s", error->message);
        g_error_free(error);
        return false;
    }
    GFile *root = g_mount_get_root(mount), *home = g_mount_get_default_location(mount);
    found->path = g_file_get_path(root);
    found->root = location_path(root);
    found->home = location_path(home);
    g_object_unref(home);
    g_object_unref(root);
    g_object_unref(mount);
    if (found->path && *found->path)
        return true;
    mounted_clear(found);
    return refuse(why, NO_NETWORK, "The share has no local path: is gvfs-fuse installed?");
}

/* The folder at URI, mounted now or already; false with WHY. */
static bool gvfs_mount(const char *uri, Login *login, Mounted *found, Refusal *why)
{
    GFile *file = attach(uri, login, why);
    if (!file)
        return false;
    bool ok = find_mount(file, UNEXP_NET_ERR, found, why);
    g_object_unref(file);
    if (ok && !wait_for_answer(found->path, &REAL, why)) {
        mounted_clear(found);
        ok = false;
    }
    return ok;
}

typedef struct {
    char *name, *comment;
} Share;

static void share_free(Share *share)
{
    g_free(share->name);
    g_free(share->comment);
    g_free(share);
}

/* The shares of the server at URI, or NULL with WHY. A password given is kept
 * for the session, so that opening a share asks for none. */
static GPtrArray *gvfs_list(const char *uri, const char *user, const char *domain, const char *password, bool save,
                            Refusal *why)
{
    Login login = { .user = user, .domain = domain, .password = password, .guest = true,
                    .save = save ? G_PASSWORD_SAVE_PERMANENTLY : G_PASSWORD_SAVE_FOR_SESSION };
    GFile *file = attach(uri, &login, why);
    if (!file)
        return NULL;
    GPtrArray *found = g_ptr_array_new_with_free_func((GDestroyNotify)share_free);
    GError *error = NULL;
    Wait *wait = wait_new(LIST_SECONDS);
    g_file_enumerate_children_async(file, "standard::display-name,smb::comment", G_FILE_QUERY_INFO_NONE,
                                    G_PRIORITY_DEFAULT, wait->cancellable, wait_done, wait);
    GFileEnumerator *children = g_file_enumerate_children_finish(file, wait_run(wait), &error);
    wait_free(wait);
    while (children) {
        wait = wait_new(LIST_SECONDS);
        g_file_enumerator_next_files_async(children, 100, G_PRIORITY_DEFAULT, wait->cancellable, wait_done, wait);
        GList *some = g_file_enumerator_next_files_finish(children, wait_run(wait), &error);
        wait_free(wait);
        if (!some)
            break;
        for (GList *item = some; item; item = item->next) {
            GFileInfo *info = item->data;
            Share *share = g_new0(Share, 1);
            const char *comment = g_file_info_get_attribute_string(info, "smb::comment");
            share->name = g_strdup(g_file_info_get_display_name(info));
            share->comment = g_strdup(comment ? comment : "");
            g_ptr_array_add(found, share);
        }
        g_list_free_full(some, g_object_unref);
    }
    if (children)
        g_object_unref(children);
    g_object_unref(file);
    if (error) {
        refuse(why, error_code(error_name(error), error->message, false), "%s", error->message);
        g_error_free(error);
        g_ptr_array_free(found, TRUE);
        return NULL;
    }
    return found;
}

static void show_processes(GMountOperation *operation, const char *message, GArray *processes, GStrv choices,
                           gpointer data)
{
    (void)message;
    (void)processes;
    (void)choices;
    (void)data;
    /* gvfs asks about the programs that keep it busy: leave it mounted. */
    g_mount_operation_reply(operation, G_MOUNT_OPERATION_ABORTED);
}

/* Unmount the gvfs mount of the local PATH, if there still is one. */
static bool gvfs_unmount(const char *path, bool force, Refusal *why)
{
    GFile *file = g_file_new_for_path(path);
    GMount *mount = g_file_find_enclosing_mount(file, NULL, NULL);
    g_object_unref(file);
    if (!mount)
        return true;
    GMountOperation *operation = g_mount_operation_new();
    g_signal_connect(operation, "show-processes", G_CALLBACK(show_processes), NULL);
    Wait *wait = wait_new(UNMOUNT_SECONDS);
    g_mount_unmount_with_operation(mount, force ? G_MOUNT_UNMOUNT_FORCE : G_MOUNT_UNMOUNT_NONE, operation,
                                   wait->cancellable, wait_done, wait);
    GError *error = NULL;
    bool ok = g_mount_unmount_with_operation_finish(mount, wait_run(wait), &error);
    if (!ok) {
        const char *name = error_name(error);
        if (!strcmp(name, "not-mounted"))
            ok = true;
        else
            refuse(why, !strcmp(name, "busy") || !strcmp(name, "failed-handled") ? OPEN_FILES : UNEXP_NET_ERR, "%s",
                   error->message);
        g_error_free(error);
    }
    wait_free(wait);
    g_object_unref(operation);
    g_object_unref(mount);
    return ok;
}

/* gvfs' stand-in for tests (WIN4WINE_SMB_GVFS): its answer, or NULL with WHY. */
static Json *stand_in(const char *program, const char *call, Refusal *why)
{
    char *argv[] = { (char *)program, (char *)call, NULL };
    char *out = NULL, *err = NULL;
    int status = run_capture(argv, 30, &out, &err);
    Json *answer = status == 0 ? json_parse(out, NULL) : NULL;
    Json *error = answer ? json_get(answer, "error") : NULL;
    if (!answer || answer->type != J_OBJECT)
        refuse(why, UNEXP_NET_ERR, "gvfs' stand-in: %s", err && *err ? err : "no answer");
    else if (error && error->type == J_ARRAY && error->items->len == 2) {
        Json *code = error->items->pdata[0], *message = error->items->pdata[1];
        refuse(why, (int)code->number, "%s", message->type == J_STRING ? message->string : "");
    } else {
        g_free(out);
        g_free(err);
        return answer;
    }
    json_free(answer);
    g_free(out);
    g_free(err);
    return NULL;
}

static char *login_call(const char *verb, const char *uri, const char *user, const char *domain,
                        const char *password, bool save)
{
    GString *call = g_string_new("[");
    json_quote(call, verb);
    g_string_append(call, ", ");
    json_quote(call, uri);
    g_string_append(call, ", ");
    json_quote(call, user);
    g_string_append(call, ", ");
    json_quote(call, domain);
    g_string_append(call, ", ");
    if (password)
        json_quote(call, password);
    else
        g_string_append(call, "null");
    g_string_append_printf(call, ", %s]", save ? "true" : "false");
    return g_string_free(call, FALSE);
}

/* Mounting, listing and unmounting, by gvfs or its stand-in. */

static const char *fake(void)
{
    const char *program = g_getenv("WIN4WINE_SMB_GVFS");
    return program && *program ? program : NULL;
}

static bool do_mount(const char *uri, Login *login, Mounted *found, Refusal *why)
{
    if (!fake())
        return gvfs_mount(uri, login, found, why);
    bool save = login->save == G_PASSWORD_SAVE_PERMANENTLY;
    char *call = login_call("mount", uri, login->user, login->domain, login->password, save);
    Json *answer = stand_in(fake(), call, why);
    g_free(call);
    const char *question = answer ? json_str(answer, "question", "") : "";
    if (*question) {
        char *print = fingerprint(question);
        bool yes = print && login->trusted && login->trusted(print, login->data);
        if (!yes)
            refuse(why, UNKNOWN_SERVER, "%s", print ? print : "?");
        g_free(print);
        json_free(answer);
        if (!yes)
            return false;
        call = login_call("mount trusted", uri, login->user, login->domain, login->password, save);
        answer = stand_in(fake(), call, why);
        g_free(call);
    }
    if (!answer)
        return false;
    found->path = g_strdup(json_str(answer, "path", ""));
    found->root = g_strdup(json_str(answer, "root", "/"));
    found->home = g_strdup(json_str(answer, "home", "/"));
    login->fresh = json_truthy(answer, "fresh", false);
    json_free(answer);
    return true;
}

/* As do_mount, for what is mounted already. */
static bool do_find(const char *uri, Mounted *found, Refusal *why)
{
    if (!fake()) {
        GFile *file = g_file_new_for_uri(uri);
        bool ok = find_mount(file, NOT_CONNECTED, found, why);
        g_object_unref(file);
        return ok;
    }
    GString *call = g_string_new("[\"find\", ");
    json_quote(call, uri);
    g_string_append_c(call, ']');
    Json *answer = stand_in(fake(), call->str, why);
    g_string_free(call, TRUE);
    if (!answer)
        return false;
    found->path = g_strdup(json_str(answer, "path", ""));
    found->root = g_strdup(json_str(answer, "root", "/"));
    found->home = g_strdup(json_str(answer, "home", "/"));
    json_free(answer);
    return true;
}

static GPtrArray *do_list(const char *uri, const char *user, const char *domain, const char *password, bool save,
                          Refusal *why)
{
    if (!fake())
        return gvfs_list(uri, user, domain, password, save, why);
    char *call = login_call("list", uri, user, domain, password, save);
    Json *answer = stand_in(fake(), call, why);
    g_free(call);
    if (!answer)
        return NULL;
    GPtrArray *found = g_ptr_array_new_with_free_func((GDestroyNotify)share_free);
    Json *shares = json_get(answer, "shares");
    for (guint i = 0; shares && shares->type == J_ARRAY && i < shares->items->len; i++) {
        Json *pair = shares->items->pdata[i];
        if (pair->type != J_ARRAY || pair->items->len != 2)
            continue;
        Json *name = pair->items->pdata[0], *comment = pair->items->pdata[1];
        Share *share = g_new0(Share, 1);
        share->name = g_strdup(name->type == J_STRING ? name->string : "");
        share->comment = g_strdup(comment->type == J_STRING ? comment->string : "");
        g_ptr_array_add(found, share);
    }
    json_free(answer);
    return found;
}

static bool do_unmount(const char *path, bool force, Refusal *why)
{
    if (!fake())
        return gvfs_unmount(path, force, why);
    GString *call = g_string_new("[\"unmount\", ");
    json_quote(call, path);
    g_string_append_printf(call, ", %s]", force ? "true" : "false");
    Json *answer = stand_in(fake(), call->str, why);
    g_string_free(call, TRUE);
    bool ok = answer != NULL;
    json_free(answer);
    return ok;
}

static char *server_name(const char *server)
{
    return fake() ? g_strdup(server) : resolve(server, looked_up, NULL);
}

/* The requests -------------------------------------------------------------------- */

static bool replace_link(const char *link, const char *target, Refusal *why)
{
    char *folder = g_path_get_dirname(link), *name = g_path_get_basename(link);
    char *temporary = g_strdup_printf("%s/.%s.new", folder, name);
    g_mkdir_with_parents(folder, 0777);
    unlink(temporary);
    bool ok = !symlink(target, temporary) && !rename(temporary, link);
    if (!ok)
        refuse(why, UNEXP_NET_ERR, "OSError: %s: %s", link, g_strerror(errno));
    g_free(temporary);
    g_free(name);
    g_free(folder);
    return ok;
}

static GPasswordSave password_save(GHashTable *request)
{
    return !strcmp(request_text(request, "save"), "1") ? G_PASSWORD_SAVE_PERMANENTLY : G_PASSWORD_SAVE_NEVER;
}

/* Mount the request's share and link it; "unc/SERVER/SHARE". */
static bool mount_share(GHashTable *request, const char *prefix, char **reply, Refusal *why)
{
    const char *server = request_text(request, "server"), *share = request_text(request, "share");
    const char *user = request_text(request, "user"), *domain = request_text(request, "domain");
    if (!check_name(server, why) || !check_name(share, why))
        return false;
    char *link, *relative;
    unc_names(prefix, server, share, &link, &relative);
    /* One user per share: the link is the same for all of them. */
    char *target = g_file_read_link(link, NULL);
    bool ok = true;
    if (target && g_file_test(link, G_FILE_TEST_EXISTS) && *user) {
        char *login = link_login(target, "user");
        if (!same_folded(login, user))
            ok = refuse(why, SESSION_CREDENTIAL_CONFLICT, "\\\\%s\\%s is connected with another user name.", server,
                        share);
        g_free(login);
    }
    g_free(target);
    if (ok) {
        char *host = server_name(server), *uri = smb_uri(host, share, user, domain);
        Login login = { .user = user, .domain = domain, .password = request_get(request, "password"),
                        .save = password_save(request) };
        Mounted found = { 0 };
        ok = do_mount(uri, &login, &found, why) && replace_link(link, found.path, why);
        mounted_clear(&found);
        g_free(uri);
        g_free(host);
    }
    if (ok)
        *reply = g_strdup(relative);
    g_free(relative);
    g_free(link);
    return ok;
}

static gint compare_shares(gconstpointer a, gconstpointer b)
{
    char *x = fold((*(Share *const *)a)->name), *y = fold((*(Share *const *)b)->name);
    int order = strcmp(x, y);
    g_free(x);
    g_free(y);
    return order;
}

/* The result's lines "name<TAB>comment" of SHARES, without what cannot be a
 * share's name or is hidden ("$" at the end). */
static char *share_lines(GPtrArray *shares)
{
    GString *lines = g_string_new(NULL);
    int count = 0;
    g_ptr_array_sort(shares, compare_shares);
    for (guint i = 0; i < shares->len && count < MAX_SHARES; i++) {
        Share *share = shares->pdata[i];
        if (!check_name(share->name, NULL) || g_str_has_suffix(share->name, "$"))
            continue;
        /* What can be printed of the comment, on one line. */
        GString *kept = g_string_new(NULL);
        for (const char *p = share->comment; *p; p = g_utf8_next_char(p)) {
            gunichar c = g_utf8_get_char(p);
            GUnicodeType t = g_unichar_type(c);
            bool printable = c == ' ' || !(t == G_UNICODE_CONTROL || t == G_UNICODE_FORMAT ||
                                           t == G_UNICODE_SURROGATE || t == G_UNICODE_PRIVATE_USE ||
                                           t == G_UNICODE_UNASSIGNED || t == G_UNICODE_SPACE_SEPARATOR ||
                                           t == G_UNICODE_LINE_SEPARATOR || t == G_UNICODE_PARAGRAPH_SEPARATOR);
            if (printable || py_space(c))
                g_string_append_unichar(kept, c);
        }
        char *comment = join_words(kept->str), *end = comment;
        g_string_free(kept, TRUE);
        for (int n = 0; n < COMMENT_CHARS && *end; n++)
            end = g_utf8_next_char(end);
        g_string_append_printf(lines, "%s%s\t%.*s", count++ ? "\n" : "", share->name, (int)(end - comment), comment);
        g_free(comment);
    }
    return g_string_free(lines, FALSE);
}

/* The shares of the request's server, as share_lines gives them. */
static bool browse(GHashTable *request, const char *prefix, char **reply, Refusal *why)
{
    (void)prefix;
    const char *server = request_text(request, "server");
    if (!check_name(server, why))
        return false;
    /* The user is not part of the address: the next listing, asked for without
     * one, then finds this mount of the server. */
    char *host = server_name(server), *uri = smb_uri(host, "", "", "");
    GPtrArray *shares = do_list(uri, request_text(request, "user"), request_text(request, "domain"),
                                request_get(request, "password"), !strcmp(request_text(request, "save"), "1"), why);
    g_free(uri);
    g_free(host);
    if (!shares)
        return false;
    *reply = share_lines(shares);
    g_ptr_array_free(shares, TRUE);
    return true;
}

/* Unmount the request's share and remove its link. */
static bool unmount_share(GHashTable *request, const char *prefix, char **reply, Refusal *why)
{
    (void)reply;
    const char *server = request_text(request, "server"), *share = request_text(request, "share");
    if (!check_name(server, why) || !check_name(share, why))
        return false;
    char *link, *relative;
    unc_names(prefix, server, share, &link, &relative);
    g_free(relative);
    char *target = g_file_read_link(link, NULL);
    bool force = !strcmp(request_text(request, "force"), "1"), ok = true;
    if (!target)
        ok = refuse(why, NOT_CONNECTED, "\\\\%s\\%s is not connected.", server, share);
    else if (!force && open_files(target))
        ok = refuse(why, OPEN_FILES, "Files are open on \\\\%s\\%s.", server, share);
    else if (!do_unmount(target, force, why) && !force)
        ok = false;
    if (ok) {
        unlink(link);
        char *folder = g_path_get_dirname(link);
        rmdir(folder);   /* stays with other shares of the server */
        g_free(folder);
    }
    g_free(target);
    g_free(link);
    return ok;
}

/* What is not SMB ------------------------------------------------------------------ */

typedef struct {
    const char *scheme, *tag;   /* the URI's, and the UNC name's (WebDAV has "SSL" or none) */
    int port;
    const char *root;           /* the share that is the server's own root */
    /* gvfs mounts the whole server, and has the user's home folder; the others
     * start at a folder that only the server knows. */
    bool whole;
} Protocol;

static const Protocol protocols[] = {
    { "sftp", "SFTP", 22, "SftpRoot", true },
    { "ftp", "FTP", 21, "FtpRoot", true },
    { "nfs", "NFS", 2049, NULL, false },
    { "davs", "SSL", 443, "DavWWWRoot", false },
    { "dav", NULL, 80, "DavWWWRoot", false },
};

static const Protocol *protocol_of(const char *scheme)
{
    if (!g_ascii_strcasecmp(scheme, "https"))
        scheme = "davs";
    else if (!g_ascii_strcasecmp(scheme, "http"))
        scheme = "dav";
    for (size_t i = 0; i < G_N_ELEMENTS(protocols); i++)
        if (!g_ascii_strcasecmp(protocols[i].scheme, scheme))
            return &protocols[i];
    return NULL;
}

/* A folder of a server. The path starts with "/" and ends without one, except
 * for the root itself; NULL when none was given. */
typedef struct {
    const Protocol *protocol;
    char *host, *user, *path;
    int port;
} Address;

static void address_clear(Address *address)
{
    g_free(address->host);
    g_free(address->user);
    g_free(address->path);
    memset(address, 0, sizeof(*address));
}

/* PORT from its digits; 0 if they are none. */
static int port_number(const char *digits)
{
    guint64 port;
    return g_ascii_string_to_unsigned(digits, 10, 1, 65535, &port, NULL) ? (int)port : 0;
}

/* "/a/b" of the names PARTS (the empty ones between two slashes left out), or
 * false when one cannot be a name in Windows. */
static bool join_path(char **parts, char **path, Refusal *why)
{
    GString *joined = g_string_new(NULL);
    for (; *parts; parts++) {
        if (!**parts)
            continue;
        if (!check_name(*parts, why)) {
            g_string_free(joined, TRUE);
            return false;
        }
        g_string_append_printf(joined, "/%s", *parts);
    }
    if (!joined->len)
        g_string_append_c(joined, '/');
    *path = g_string_free(joined, FALSE);
    return true;
}

static bool parse_url(const char *text, Address *address, Refusal *why)
{
    const char *colon = strstr(text, "://"), *rest = colon + 3;
    char *scheme = g_strndup(text, colon - text);
    address->protocol = protocol_of(scheme);
    g_free(scheme);
    if (!address->protocol)
        return refuse(why, BAD_NET_NAME, "Not an address of a network folder.");
    size_t length = strcspn(rest, "/");
    char *authority = g_strndup(rest, length), *at = strrchr(authority, '@'), *host = at ? at + 1 : authority;
    bool ok = true;
    if (at) {
        *at = 0;
        /* It would be kept in the registry, for all to read. */
        if (strchr(authority, ':'))
            ok = refuse(why, BAD_NET_NAME, "There is a password in the address.");
        else {
            address->user = g_uri_unescape_string(authority, NULL);
            if (!address->user)
                address->user = g_strdup(authority);
        }
    }
    char *port = strrchr(host, ':');
    if (ok && port) {
        *port++ = 0;
        address->port = *port ? port_number(port) : address->protocol->port;
        ok = address->port ? true : refuse(why, BAD_NET_NAME, "Not a port: %s", port);
    }
    /* "@" would end the name in its UNC form; ":" is of an IPv6 address, which
     * has none. */
    if (ok && (!check_name(host, why) || strpbrk(host, "@ ")))
        ok = refuse(why, BAD_NET_NAME, "Not the name of a server: %s", host);
    if (ok) {
        address->host = g_strdup(host);
        if (rest[length]) {
            char *path = g_uri_unescape_string(rest + length, NULL);
            char **parts = g_strsplit(path && g_utf8_validate(path, -1, NULL) ? path : rest + length, "/", -1);
            /* A lone "/" at the end is how a server is written, not its root. */
            if (rest[length + 1])
                ok = join_path(parts, &address->path, why);
            g_strfreev(parts);
            g_free(path);
        }
    }
    g_free(authority);
    return ok;
}

static bool parse_unc(const char *text, Address *address, Refusal *why)
{
    char **parts = g_strsplit(text + 2, "\\", -1), **server = g_strsplit(parts[0] ? parts[0] : "", "@", -1);
    char **path = parts[0] ? parts + 1 : parts, **tag = server[0] ? server + 1 : server;
    const Protocol *protocol = NULL;
    bool ok = true;
    if (*tag) {
        for (size_t i = 0; i < G_N_ELEMENTS(protocols) && !protocol; i++)
            if (protocols[i].tag && !g_ascii_strcasecmp(protocols[i].tag, *tag))
                protocol = &protocols[i];
        if (protocol)
            tag++;
        else
            protocol = protocol_of("dav");
        if (*tag) {
            address->port = port_number(*tag);
            ok = address->port && !tag[1];
        }
    } else if (*path && same_folded(*path, "DavWWWRoot"))
        protocol = protocol_of("dav");
    if (!protocol || !ok || !check_name(server[0], NULL) || strchr(server[0], ' '))
        ok = refuse(why, BAD_NET_NAME, "Not a network folder of another kind than SMB: %s", text);
    if (ok) {
        address->protocol = protocol;
        address->host = g_strdup(server[0]);
        bool root = *path && protocol->root && same_folded(*path, protocol->root);
        if (root)
            path++;
        if (root ? protocol->whole || (*path && **path) : *path && **path)
            ok = join_path(path, &address->path, why);
    }
    g_strfreev(server);
    g_strfreev(parts);
    return ok;
}

/* The folder TEXT names, as an address or a UNC name; false with WHY. */
static bool parse_remote(const char *text, Address *address, Refusal *why)
{
    memset(address, 0, sizeof(*address));
    bool ok = g_str_has_prefix(text, "\\\\") ? parse_unc(text, address, why)
              : strstr(text, "://") ? parse_url(text, address, why)
              : refuse(why, BAD_NET_NAME, "Not an address: %s", text);
    if (ok && !address->port)
        address->port = address->protocol->port;
    if (!ok)
        address_clear(address);
    return ok;
}

/* "nas@SFTP@2222": the server in a UNC name. */
static char *address_server(const Address *address)
{
    const Protocol *protocol = address->protocol;
    GString *name = g_string_new(address->host);
    if (protocol->tag)
        g_string_append_printf(name, "@%s", protocol->tag);
    if (address->port != protocol->port)
        g_string_append_printf(name, "@%d", address->port);
    return g_string_free(name, FALSE);
}

static char *folder_uri(const Address *address, const char *host, const char *user, const char *path)
{
    GString *uri = g_string_new(address->protocol->scheme);
    g_string_append(uri, "://");
    if (user && *user) {
        quote(uri, user);
        g_string_append_c(uri, '@');
    }
    quote(uri, host);
    if (address->port != address->protocol->port)
        g_string_append_printf(uri, ":%d", address->port);
    char **parts = g_strsplit(path ? path : "/", "/", -1);
    for (char **part = parts + 1; *part; part++) {
        g_string_append_c(uri, '/');
        quote(uri, *part);
    }
    g_strfreev(parts);
    return g_string_free(uri, FALSE);
}

static char *address_uri(const Address *address, const char *user)
{
    return folder_uri(address, address->host, user, address->path);
}

/* The links below FOLDER, at any depth: their full paths. */
static void collect_links(const char *folder, GPtrArray *links)
{
    GDir *dir = g_dir_open(folder, 0, NULL);
    for (const char *name; dir && (name = g_dir_read_name(dir));) {
        char *path = g_build_filename(folder, name, NULL);
        if (g_file_test(path, G_FILE_TEST_IS_SYMLINK)) {
            if (*name != '.')   /* one being replaced */
                g_ptr_array_add(links, g_strdup(path));
        } else
            collect_links(path, links);
        g_free(path);
    }
    if (dir)
        g_dir_close(dir);
}

/* The folder of gvfs's mount that TARGET is in: up to the name with its ":". */
static char *mount_folder_of(const char *target)
{
    const char *colon = strchr(target, ':'), *end = colon ? strchr(colon, '/') : NULL;
    return end ? g_strndup(target, end - target) : g_strdup(target);
}

/* As whom the server is connected already ("" as nobody in particular), or NULL
 * if it is not: SERVER is its folder below dosdevices/unc. */
static char *connected_user(const char *server)
{
    GPtrArray *links = g_ptr_array_new_with_free_func(g_free);
    char *user = NULL;
    collect_links(server, links);
    for (guint i = 0; i < links->len && !user; i++) {
        char *target = g_file_read_link(links->pdata[i], NULL);
        if (target && g_file_test(links->pdata[i], G_FILE_TEST_EXISTS))
            user = link_login(target, "user");
        g_free(target);
    }
    g_ptr_array_free(links, TRUE);
    return user;
}

/* The certificates the user accepted, one line "HOST:PORT FINGERPRINT" each. */
static char *trusted_file(void)
{
    return g_build_filename(g_get_user_config_dir(), "win4wine/trusted-certificates", NULL);
}

typedef struct {
    const char *accepted;   /* the request's trust=, or NULL */
    char *line;             /* "HOST:PORT ", of a certificate; NULL for ssh, which keeps its own */
    bool now;               /* accepted with this request: to be kept */
} Trust;

static bool is_trusted(const char *print, void *data)
{
    Trust *trust = data;
    if (trust->accepted && !strcmp(trust->accepted, print))
        return trust->now = true;
    if (!trust->line)
        return false;
    char *path = trusted_file(), *text = NULL, *line = g_strconcat(trust->line, print, NULL);
    bool known = false;
    if (g_file_get_contents(path, &text, NULL, NULL)) {
        char **lines = g_strsplit(text, "\n", -1);
        known = g_strv_contains((const char *const *)lines, line);
        g_strfreev(lines);
    }
    g_free(line);
    g_free(text);
    g_free(path);
    return known;
}

/* Keep the certificate accepted now, instead of an older one of this server. */
static void keep_trust(const Trust *trust)
{
    char *path = trusted_file(), *folder = g_path_get_dirname(path), *text = NULL;
    GString *kept = g_string_new(NULL);
    if (g_file_get_contents(path, &text, NULL, NULL)) {
        char **lines = g_strsplit(text, "\n", -1);
        for (char **line = lines; *line; line++)
            if (**line && !g_str_has_prefix(*line, trust->line))
                g_string_append_printf(kept, "%s\n", *line);
        g_strfreev(lines);
    }
    g_string_append_printf(kept, "%s%s\n", trust->line, trust->accepted);
    g_mkdir_with_parents(folder, 0700);
    g_file_set_contents_full(path, kept->str, kept->len, G_FILE_SET_CONTENTS_CONSISTENT, 0600, NULL);
    g_string_free(kept, TRUE);
    g_free(text);
    g_free(folder);
    g_free(path);
}

/* The folders connected before, the latest last: a line "nas@NFS/files" each, and as whom if that
 * was somebody in particular, "nas@SFTP/srv/files<TAB>visitor". */
static char *folders_file(void)
{
    return g_build_filename(g_get_user_config_dir(), "win4wine/network-folders", NULL);
}

#define FOLDERS_KEPT 100

static void add_lines_of(const char *path, GPtrArray *found)
{
    char *text = NULL;
    if (g_file_get_contents(path, &text, NULL, NULL)) {
        char **lines = g_strsplit(text, "\n", -1);
        for (char **line = lines; *line; line++)
            if (**line && g_utf8_validate(*line, -1, NULL))
                g_ptr_array_add(found, g_strdup(*line));
        g_strfreev(lines);
    }
    g_free(text);
}

/* Keep the folder NAME, "nas@NFS/files", and the user it is connected as. */
static void remember_folder(const char *name, const char *user)
{
    char *path = folders_file(), *folder = g_path_get_dirname(path);
    char *line = user && *user && !strchr(user, '\t') ? g_strdup_printf("%s\t%s", name, user) : g_strdup(name);
    GPtrArray *lines = g_ptr_array_new_with_free_func(g_free);
    add_lines_of(path, lines);
    if (!lines->len || strcmp(lines->pdata[lines->len - 1], line)) {
        for (guint i = lines->len; i-- > 0;) {
            char *other = g_strndup(lines->pdata[i], strcspn(lines->pdata[i], "\t"));
            if (same_folded(other, name))
                g_ptr_array_remove_index(lines, i);
            g_free(other);
        }
        g_ptr_array_add(lines, g_strdup(line));
        GString *text = g_string_new(NULL);
        for (guint i = lines->len > FOLDERS_KEPT ? lines->len - FOLDERS_KEPT : 0; i < lines->len; i++)
            g_string_append_printf(text, "%s\n", (char *)lines->pdata[i]);
        g_mkdir_with_parents(folder, 0700);
        g_file_set_contents_full(path, text->str, text->len, G_FILE_SET_CONTENTS_CONSISTENT, 0600, NULL);
        g_string_free(text, TRUE);
    }
    g_ptr_array_free(lines, TRUE);
    g_free(line);
    g_free(folder);
    g_free(path);
}

/* As whom SERVER, "nas@SFTP", was connected last, or NULL. */
static char *last_user(const char *server)
{
    char *path = folders_file(), *user = NULL;
    GPtrArray *lines = g_ptr_array_new_with_free_func(g_free);
    add_lines_of(path, lines);
    for (guint i = lines->len; i-- > 0;) {
        const char *line = lines->pdata[i], *tab = strchr(line, '\t');
        char *name = g_strndup(line, strcspn(line, "/\t"));
        bool found = same_folded(name, server);
        g_free(name);
        if (found) {
            user = tab ? g_strdup(tab + 1) : NULL;
            break;
        }
    }
    g_ptr_array_free(lines, TRUE);
    g_free(path);
    return user;
}

/* The folders that were connected or are announced: "nas@NFS/files", or a server. */
static GPtrArray *known_folders(const char *prefix)
{
    static const char *const lists[] = { "web.txt", "sftp.txt", "ftp.txt", "nfs.txt" };
    GPtrArray *known = g_ptr_array_new_with_free_func(g_free);
    char *kept = folders_file();
    add_lines_of(kept, known);
    for (guint i = 0; i < known->len; i++)
        *strchrnul(known->pdata[i], '\t') = 0;   /* and the user */
    g_free(kept);
    for (size_t i = 0; i < G_N_ELEMENTS(lists); i++) {
        char *path = g_build_filename(prefix, "drive_c/xp/network-places", lists[i], NULL);
        GPtrArray *lines = g_ptr_array_new_with_free_func(g_free);
        add_lines_of(path, lines);
        for (guint j = 0; j < lines->len; j++) {   /* server<TAB>comment[<TAB>folder] */
            char **field = g_strsplit(lines->pdata[j], "\t", 3);
            char *name = field[0] && field[1] && field[2] ? g_strdup_printf("%s/%s", field[0], field[2]) : g_strdup(field[0]);
            g_strdelimit(name, "\\", '/');
            g_ptr_array_add(known, name);
            g_strfreev(field);
        }
        g_ptr_array_free(lines, TRUE);
        g_free(path);
    }
    return known;
}

/* The UNC name TEXT in the spelling of the folder that was connected or is
 * announced, as far as one agrees with it but for the case. */
static char *spelling(const char *prefix, const char *text)
{
    GPtrArray *known = known_folders(prefix);
    char **parts = g_strsplit(text + 2, "\\", -1);
    guint best = 0;   /* names that agree, and then those that do to the letter */
    char **spelled = NULL;
    for (guint i = 0; i < known->len; i++) {
        char **names = g_strsplit(known->pdata[i], "/", -1);
        guint same = 0, exact = 0;
        for (; parts[same] && *parts[same] && names[same] && same_folded(parts[same], names[same]); same++)
            exact += !strcmp(parts[same], names[same]);
        if (same * 1000 + exact > best) {
            best = same * 1000 + exact;
            g_strfreev(spelled);
            spelled = names;
        } else
            g_strfreev(names);
    }
    for (guint i = 0; i < best / 1000; i++) {
        g_free(parts[i]);
        parts[i] = g_strdup(spelled[i]);
    }
    char *joined = g_strjoinv("\\", parts), *result = g_strconcat("\\\\", joined, NULL);
    g_free(joined);
    g_strfreev(spelled);
    g_strfreev(parts);
    g_ptr_array_free(known, TRUE);
    return result;
}

/* op=user: as whom the server was connected last, for the box that asks for its password. */
static bool name_user(GHashTable *request, const char *prefix, char **reply, Refusal *why)
{
    (void)prefix;
    Address address;
    if (!parse_remote(request_text(request, "remote"), &address, why))
        return false;
    char *server = address_server(&address), *user = last_user(server);
    *reply = user ? user : g_strdup("");
    g_free(server);
    address_clear(&address);
    return true;
}

/* op=spell: "unc/nas@NFS/files". */
static bool spell_folder(GHashTable *request, const char *prefix, char **reply, Refusal *why)
{
    const char *remote = request_text(request, "remote");
    if (!g_str_has_prefix(remote, "\\\\"))
        return refuse(why, BAD_NET_NAME, "Not a UNC name: %s", remote);
    char *spelled = spelling(prefix, remote);
    g_strdelimit(spelled, "\\", '/');
    *reply = g_strconcat("unc", spelled + 1, NULL);
    g_free(spelled);
    return true;
}

/* The names in PATH, "/a/b". */
static GPtrArray *path_names(const char *path)
{
    GPtrArray *names = g_ptr_array_new_with_free_func(g_free);
    char **parts = g_strsplit(path, "/", -1);
    for (char **part = parts; *part; part++)
        if (**part)
            g_ptr_array_add(names, g_strdup(*part));
    g_strfreev(parts);
    return names;
}

/* Where the folder PATH of a mount is linked, and what is left of it below that
 * link: LINK gets the names after the server's, REST those after the link, and
 * *TARGET what the link points to. A mount of a whole server is linked one folder
 * at a time, as SMB's shares are; the others as deep as they start. */
static bool link_parts(const Protocol *protocol, const Mounted *mounted, const char *path, GPtrArray *link,
                       GPtrArray *rest, char **target, Refusal *why)
{
    GPtrArray *names = path_names(path), *root = path_names(mounted->root);
    bool ok = names->len >= root->len;
    for (guint i = 0; ok && i < root->len; i++)
        ok = !strcmp(names->pdata[i], root->pdata[i]);
    if (!ok)
        refuse(why, BAD_NET_NAME, "%s is not in %s.", path, mounted->root);
    guint linked = root->len;
    *target = g_strdup(mounted->path);
    if (ok && protocol->whole && names->len) {
        /* The name in the server's own case: the rest is Wine's to find. */
        char *name = existing(mounted->path, names->pdata[0]);
        g_free(*target);
        *target = g_build_filename(mounted->path, name, NULL);
        g_ptr_array_add(link, name);
        linked = 1;
    } else if (ok) {
        if (protocol->root)
            g_ptr_array_add(link, g_strdup(protocol->root));
        for (guint i = 0; i < root->len; i++)
            g_ptr_array_add(link, g_strdup(root->pdata[i]));
        if (!link->len)
            ok = refuse(why, BAD_NET_NAME, "The server's root has no name.");
    }
    for (guint i = linked; ok && i < names->len; i++)
        g_ptr_array_add(rest, g_strdup(names->pdata[i]));
    g_ptr_array_free(names, TRUE);
    g_ptr_array_free(root, TRUE);
    return ok;
}

/* Whether anything listens on PORT of HOST. */
static bool port_answers(const char *host, int port)
{
    GSocketClient *client = g_socket_client_new();
    g_socket_client_set_timeout(client, 3);
    GSocketConnection *connection = g_socket_client_connect_to_host(client, host, (guint16)port, NULL, NULL);
    bool answers = connection != NULL;
    g_clear_object(&connection);
    g_object_unref(client);
    return answers;
}

/* The request's folder, mounted (or, with FIND, only if it is) and linked:
 * "unc/SERVER/...". */
static bool connect_folder(GHashTable *request, const char *remote, const char *prefix, bool find, char **reply,
                           Refusal *why)
{
    Address address;
    char *right = g_str_has_prefix(remote, "\\\\") ? spelling(prefix, remote) : g_strdup(remote);
    bool parsed = parse_remote(right, &address, why);
    g_free(right);
    if (!parsed)
        return false;
    const char *user = *request_text(request, "user") ? request_text(request, "user") : address.user;
    char *unc = g_build_filename(prefix, "dosdevices/unc", NULL), *name = address_server(&address);
    char *spelled = existing(unc, name), *server = g_build_filename(unc, spelled, NULL);
    /* A server is connected as one user, as a share is; without a name, as the
     * one it is connected as. */
    char *login = connected_user(server), *last = NULL;
    bool ok = true;
    Login as = { 0 };
    if (user && *user && login && !same_folded(login, user))
        ok = refuse(why, SESSION_CREDENTIAL_CONFLICT, "\\\\%s is connected with another user name.", spelled);
    else if ((!user || !*user) && login)
        user = login;
    /* A drive's or a shortcut's UNC name has no place for the user an address names. */
    else if ((!user || !*user) && g_str_has_prefix(remote, "\\\\"))
        user = last = last_user(spelled);
    char *host = server_name(address.host), *uri = folder_uri(&address, host, user, address.path);
    Mounted mounted = { 0 };
    Trust trust = { request_get(request, "trust"),
                    strcmp(address.protocol->scheme, "davs") ? NULL
                    : g_strdup_printf("%s:%d ", address.host, address.port), false };
    if (ok && find)
        ok = do_find(uri, &mounted, why);
    else if (ok) {
        as = (Login){ .user = user ? user : "", .domain = "", .password = request_get(request, "password"),
                      .save = password_save(request), .trusted = is_trusted, .data = &trust };
        ok = do_mount(uri, &as, &mounted, why);
        if (ok && trust.now && trust.line)
            keep_trust(&trust);
        /* gvfs has one text for all that goes wrong with an NFS server. */
        if (!ok && !strcmp(address.protocol->scheme, "nfs") && why->code == BAD_NET_NAME && !fake() &&
            !port_answers(host, address.port ? address.port : NFS_PORT))
            why->code = BAD_NETPATH;
    }
    GPtrArray *link = g_ptr_array_new_with_free_func(g_free), *rest = g_ptr_array_new_with_free_func(g_free);
    char *target = NULL;
    const char *path = address.path ? address.path : address.protocol->whole ? mounted.home : mounted.root;
    ok = ok && link_parts(address.protocol, &mounted, path, link, rest, &target, why);
    if (ok) {
        /* The folder itself, before it gets a link. */
        GString *folder = g_string_new(target);
        for (guint i = 0; i < rest->len; i++)
            g_string_append_printf(folder, "/%s", (char *)rest->pdata[i]);
        struct stat st;
        if (stat(folder->str, &st))
            ok = refuse(why, errno == EACCES ? ACCESS_DENIED : errno == ENOENT || errno == ENOTDIR ? BAD_NET_NAME
                        : BAD_NETPATH, "%s: %s", path, g_strerror(errno));
        else if (!S_ISDIR(st.st_mode))
            ok = refuse(why, BAD_NET_NAME, "%s is not a folder.", path);
        g_string_free(folder, TRUE);
    }
    if (ok) {
        GString *relative = g_string_new("unc/");
        g_string_append(relative, spelled);
        char *at = g_strdup(server);
        bool linked = false;   /* a folder above it is a link already */
        for (guint i = 0; i < link->len; i++) {
            char *there = existing(at, link->pdata[i]), *next = g_build_filename(at, there, NULL);
            g_string_append_printf(relative, "/%s", there);
            linked = linked || (i + 1 < link->len && g_file_test(next, G_FILE_TEST_IS_SYMLINK));
            g_free(there);
            g_free(at);
            at = next;
        }
        if (!linked && !find) {
            struct stat st;
            if (!lstat(at, &st) && S_ISDIR(st.st_mode))
                ok = refuse(why, SESSION_CREDENTIAL_CONFLICT, "Folders in %s are connected.", path);
            else
                ok = replace_link(at, target, why);
        }
        g_free(at);
        for (guint i = 0; i < rest->len; i++)
            g_string_append_printf(relative, "/%s", (char *)rest->pdata[i]);
        *reply = g_string_free(relative, FALSE);
        if (ok && !find)
            remember_folder(*reply + strlen("unc/"), user);
    }
    /* A mount that was made for nothing goes: the next connection would not be asked
     * for its password, and have none to keep. */
    Refusal ignored = { 0 };
    if (!ok && as.fresh && mounted.path)
        do_unmount(mounted.path, true, &ignored);
    g_free(target);
    g_ptr_array_free(rest, TRUE);
    g_ptr_array_free(link, TRUE);
    g_free(trust.line);
    mounted_clear(&mounted);
    g_free(uri);
    g_free(host);
    g_free(login);
    g_free(last);
    g_free(server);
    g_free(spelled);
    g_free(name);
    g_free(unc);
    address_clear(&address);
    return ok;
}

static gint by_name(gconstpointer a, gconstpointer b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

/* The known folders below the UNC name REMOTE, as UNC names, when it is not one itself. XP's
 * shell and its shortcuts connect to a server's first name ("\\\\nas@SSL\\DavWWWRoot"),
 * but a WebDAV or NFS server may serve only what is deeper ("\\\\nas@SSL\\DavWWWRoot\\dav"). */
static GPtrArray *folders_below(const char *prefix, const char *remote)
{
    GPtrArray *below = g_ptr_array_new_with_free_func(g_free);
    Address address;
    Refusal ignored = { 0 };
    if (!g_str_has_prefix(remote, "\\\\") || !strchr(remote + 2, '\\') || !parse_remote(remote, &address, &ignored))
        return below;
    bool whole = address.protocol->whole;
    address_clear(&address);
    if (whole)
        return below;
    char *right = spelling(prefix, remote);
    g_strdelimit(right, "\\", '/');
    size_t length = strlen(right);
    while (right[length - 1] == '/')
        right[--length] = 0;
    GPtrArray *known = known_folders(prefix);
    bool itself = false;
    for (guint i = 0; i < known->len; i++) {
        const char *name = known->pdata[i];
        itself = itself || !strcmp(name, right + 2);
        if (g_str_has_prefix(name, right + 2) && name[length - 2] == '/' && name[length - 1]) {
            char *unc = g_strconcat("\\\\", name, NULL);
            g_strdelimit(unc, "/", '\\');
            if (g_ptr_array_find_with_equal_func(below, unc, g_str_equal, NULL))
                g_free(unc);
            else
                g_ptr_array_add(below, unc);
        }
    }
    if (itself)
        g_ptr_array_set_size(below, 0);
    g_ptr_array_sort(below, by_name);   /* a folder before those in it */
    g_ptr_array_free(known, TRUE);
    g_free(right);
    return below;
}

static bool mount_folder(GHashTable *request, const char *prefix, char **reply, Refusal *why)
{
    const char *remote = request_text(request, "remote");
    GPtrArray *below = folders_below(prefix, remote);
    bool ok = false;
    /* The first refusal is the one to tell; a server that asks something is asked no
     * more until it has its answer. */
    for (guint i = 0; i < below->len && (ok || !i || why->code == BAD_NET_NAME); i++) {
        char *answer = NULL;
        Refusal other = { 0 };
        bool connected = connect_folder(request, below->pdata[i], prefix, false, &answer, ok || i ? &other : why);
        ok = ok || connected;
        g_free(answer);
    }
    if (ok) {
        char *right = spelling(prefix, remote);
        g_strdelimit(right, "\\", '/');
        for (char *end = right + strlen(right); end[-1] == '/';)
            *--end = 0;
        *reply = g_strconcat("unc", right + 1, NULL);
        g_free(right);
    }
    bool done = below->len > 0;
    g_ptr_array_free(below, TRUE);
    return done ? ok : connect_folder(request, remote, prefix, false, reply, why);
}

static bool name_folder(GHashTable *request, const char *prefix, char **reply, Refusal *why)
{
    /* An NFS server has no folder of its own, only the list of those it exports. */
    Address address;
    if (parse_remote(request_text(request, "remote"), &address, why)) {
        bool server = !address.path && !strcmp(address.protocol->scheme, "nfs");
        char *name = address_server(&address);
        address_clear(&address);
        if (server)
            *reply = g_strconcat("unc/", name, NULL);
        g_free(name);
        if (server)
            return true;
    }
    return connect_folder(request, request_text(request, "remote"), prefix, true, reply, why);
}

/* Whether a drive other than LETTER is on RELATIVE, "unc/...", or in it. */
static bool drive_on(const char *prefix, const char *relative, char letter)
{
    size_t length = strlen(relative);
    bool found = false;
    for (char drive = 'a'; drive <= 'z' && !found; drive++) {
        char *path = g_strdup_printf("%s/dosdevices/%c:", prefix, drive), *target = g_file_read_link(path, NULL);
        found = drive != g_ascii_tolower(letter) && target && !strncmp(target, relative, length) &&
                (!target[length] || target[length] == '/');
        g_free(target);
        g_free(path);
    }
    return found;
}

/* Remove the link that the request's UNC name goes through, and unmount what it
 * points to unless another link of the server does too. While another drive is
 * on the link, that keeps it. */
static bool unmount_folder(GHashTable *request, const char *prefix, char **reply, Refusal *why)
{
    (void)reply;
    const char *remote = request_text(request, "remote"), *letter = request_text(request, "letter");
    bool force = !strcmp(request_text(request, "force"), "1");
    char **names;
    if (g_str_has_prefix(remote, "\\\\"))
        names = g_strsplit(remote + 2, "\\", -1);
    else {
        /* An address: by the name it is connected as, after "unc/". */
        char *name = NULL;
        if (!connect_folder(request, remote, prefix, true, &name, why))
            return false;
        names = g_strsplit(name + strlen("unc/"), "/", -1);
        g_free(name);
    }
    char *at = g_build_filename(prefix, "dosdevices/unc", NULL), *target = NULL, *server = NULL;
    GString *relative = g_string_new("unc");
    bool ok = true;
    for (char **name = names; *name && !target && ok; name++) {
        if (!**name)
            continue;
        ok = check_name(*name, why);
        if (!ok)
            break;
        char *there = existing(at, *name), *next = g_build_filename(at, there, NULL);
        g_string_append_printf(relative, "/%s", there);
        g_free(there);
        g_free(at);
        at = next;
        if (!server)
            server = g_strdup(at);
        target = g_file_read_link(at, NULL);
    }
    char *mount = target ? mount_folder_of(target) : NULL;
    if (ok && !target)
        ok = refuse(why, NOT_CONNECTED, "%s is not connected.", remote);
    else if (ok && drive_on(prefix, relative->str, *letter))
        ok = *letter ? true : refuse(why, NOT_CONNECTED, "%s has a drive letter.", remote);
    else if (ok && !force && open_files(target))
        ok = refuse(why, OPEN_FILES, "Files are open on %s.", remote);
    else if (ok) {
        GPtrArray *links = g_ptr_array_new_with_free_func(g_free);
        bool shared = false;
        collect_links(server, links);
        for (guint i = 0; i < links->len && !shared; i++) {
            char *other = strcmp(links->pdata[i], at) ? g_file_read_link(links->pdata[i], NULL) : NULL;
            char *others = other ? mount_folder_of(other) : NULL;
            shared = others && !strcmp(others, mount);
            g_free(others);
            g_free(other);
        }
        g_ptr_array_free(links, TRUE);
        if (!shared && !do_unmount(mount, force, why) && !force)
            ok = false;
        if (ok) {
            unlink(at);
            /* The folders it was in, up to the server's: they stay with others. */
            for (char *folder = g_path_get_dirname(at); ; ) {
                bool last = !strcmp(folder, server) || strlen(folder) < strlen(server);
                bool gone = !rmdir(folder);
                char *above = g_path_get_dirname(folder);
                g_free(folder);
                folder = above;
                if (last || !gone) {
                    g_free(folder);
                    break;
                }
            }
        }
    }
    g_free(mount);
    g_free(target);
    g_free(server);
    g_free(at);
    g_string_free(relative, TRUE);
    g_strfreev(names);
    return ok;
}

/* The first folders of the request's server, as share_lines gives them. Those of
 * a WebDAV or NFS server only it knows. */
static bool browse_folders(GHashTable *request, const char *prefix, char **reply, Refusal *why)
{
    Address address;
    if (!parse_remote(request_text(request, "remote"), &address, why))
        return false;
    GPtrArray *found = g_ptr_array_new_with_free_func((GDestroyNotify)share_free);
    bool ok = true;
    if (address.protocol->whole) {
        char *unc = g_build_filename(prefix, "dosdevices/unc", NULL), *name = address_server(&address);
        char *server = g_build_filename(unc, name, NULL), *login = connected_user(server);
        if (!login)
            login = last_user(name);
        const char *user = *request_text(request, "user") ? request_text(request, "user")
                           : address.user ? address.user : login ? login : "";
        char *host = server_name(address.host), *uri = folder_uri(&address, host, user, NULL);
        Trust trust = { request_get(request, "trust"), NULL, false };
        Login as = { .user = user, .domain = "", .password = request_get(request, "password"),
                     .save = password_save(request) == G_PASSWORD_SAVE_NEVER ? G_PASSWORD_SAVE_FOR_SESSION
                             : G_PASSWORD_SAVE_PERMANENTLY, .trusted = is_trusted, .data = &trust };
        Mounted mounted = { 0 };
        ok = do_mount(uri, &as, &mounted, why);
        GDir *dir = ok ? g_dir_open(mounted.path, 0, NULL) : NULL;
        for (const char *entry; dir && (entry = g_dir_read_name(dir));) {
            char *path = g_build_filename(mounted.path, entry, NULL);
            if (*entry != '.' && g_file_test(path, G_FILE_TEST_IS_DIR)) {
                Share *share = g_new0(Share, 1);
                share->name = g_strdup(entry);
                share->comment = g_strdup("");
                g_ptr_array_add(found, share);
            }
            g_free(path);
        }
        if (dir)
            g_dir_close(dir);
        mounted_clear(&mounted);
        g_free(uri);
        g_free(host);
        g_free(login);
        g_free(server);
        g_free(name);
        g_free(unc);
    }
    if (ok)
        *reply = share_lines(found);
    g_ptr_array_free(found, TRUE);
    address_clear(&address);
    return ok;
}

static bool answer(GHashTable *request, char **reply, Refusal *why)
{
    const char *op = request_get(request, "op"), *prefix = g_getenv("WINEPREFIX");
    bool other = request_get(request, "remote") != NULL;
    bool (*operation)(GHashTable *, const char *, char **, Refusal *) =
        !g_strcmp0(op, "mount") ? (other ? mount_folder : mount_share)
        : !g_strcmp0(op, "unmount") ? (other ? unmount_folder : unmount_share)
        : !g_strcmp0(op, "list") ? (other ? browse_folders : browse)
        : !g_strcmp0(op, "name") && other ? name_folder
        : !g_strcmp0(op, "user") && other ? name_user
        : !g_strcmp0(op, "spell") && other ? spell_folder : NULL;
    if (!operation) {
        char *shown = py_repr(op);
        refuse(why, INVALID_PARAMETER, "Unknown request: %s", shown);
        g_free(shown);
        return false;
    }
    if (!prefix || !*prefix)
        return refuse(why, INVALID_PARAMETER, "WINEPREFIX is not set.");
    /* One at a time: two connections to one share, or one and the watch over
     * them (session/netdrive-watch.c), must not race on its link. A listing
     * touches no link: a server slow to answer holds up no drive. */
    int lock = operation == browse || operation == browse_folders || operation == name_folder ||
               operation == spell_folder ? -1 : lock_runtime("win4wine-smb");
    bool ok = operation(request, prefix, reply, why);
    unlock_runtime(lock);
    return ok;
}

static char *subject(GHashTable *request)
{
    const char *server = request_get(request, "server"), *share = request_get(request, "share");
    if (request_get(request, "remote"))
        return g_strdup(request_get(request, "remote"));
    return g_strdup_printf("\\\\%s%s%s", server ? server : "None", share ? "\\" : "", share ? share : "");
}

/* Checks: the functions as JSON ------------------------------------------------------ */

static const char *arg_str(const Json *args, guint i)
{
    const Json *v = args && args->type == J_ARRAY && i < args->items->len ? args->items->pdata[i] : NULL;
    return v && v->type == J_STRING ? v->string : "";
}

static const Json *arg(const Json *args, guint i)
{
    return args && args->type == J_ARRAY && i < args->items->len ? args->items->pdata[i] : NULL;
}

static bool known_name(const char *name, void *data)
{
    const Json *known = data;
    for (guint i = 0; known && known->type == J_ARRAY && i < known->items->len; i++) {
        Json *item = known->items->pdata[i];
        if (item->type == J_STRING && !strcmp(item->string, name))
            return true;
    }
    return false;
}

/* A share that gives each stat the next of the outcomes (the last for ever),
 * each taking some seconds. */
typedef struct {
    const Json *outcomes;
    double seconds, now;
    int asked;
} Pretend;

static int pretend_stat(const char *path, void *data)
{
    (void)path;
    Pretend *p = data;
    guint index = MIN((guint)p->asked, p->outcomes->items->len - 1);
    p->asked++;
    p->now += p->seconds;
    return (int)((Json *)p->outcomes->items->pdata[index])->number;
}

static double pretend_clock(void *data)
{
    return ((Pretend *)data)->now;
}

static void pretend_sleep(double seconds, void *data)
{
    ((Pretend *)data)->now += seconds;
}

static void check_call(const Json *call, GString *out)
{
    const char *f = json_str(call, "f", "");
    const Json *args = json_get(call, "a");
    Refusal why = { 0, NULL };
    if (!strcmp(f, "parse_request")) {
        GHashTable *request = request_parse(arg_str(args, 0));
        GList *keys = g_list_sort(g_hash_table_get_keys(request), (GCompareFunc)strcmp);
        g_string_append_c(out, '{');
        for (GList *key = keys; key; key = key->next) {
            if (key != keys)
                g_string_append(out, ", ");
            json_quote(out, key->data);
            g_string_append(out, ": ");
            json_quote(out, request_get(request, key->data));
        }
        g_string_append_c(out, '}');
        g_list_free(keys);
        g_hash_table_destroy(request);
    } else if (!strcmp(f, "check_name")) {
        if (check_name(arg_str(args, 0), &why))
            g_string_append(out, "null");
        else
            g_string_append_printf(out, "%d", why.code);
    } else if (!strcmp(f, "smb_uri")) {
        char *uri = smb_uri(arg_str(args, 0), arg_str(args, 1), arg_str(args, 2), arg_str(args, 3));
        json_quote(out, uri);
        g_free(uri);
    } else if (!strcmp(f, "parse_remote")) {
        Address address;
        if (parse_remote(arg_str(args, 0), &address, &why)) {
            char *uri = address_uri(&address, address.user), *server = address_server(&address);
            g_string_append_c(out, '[');
            json_quote(out, uri);
            g_string_append(out, ", ");
            json_quote(out, server);
            g_string_append(out, ", ");
            if (address.path)
                json_quote(out, address.path);
            else
                g_string_append(out, "null");
            g_string_append_c(out, ']');
            g_free(server);
            g_free(uri);
            address_clear(&address);
        } else
            g_string_append_printf(out, "%d", why.code);
    } else if (!strcmp(f, "fingerprint")) {
        char *print = fingerprint(arg_str(args, 0));
        if (print)
            json_quote(out, print);
        else
            g_string_append(out, "null");
        g_free(print);
    } else if (!strcmp(f, "resolve")) {
        char *name = resolve(arg_str(args, 0), known_name, (void *)arg(args, 1));
        json_quote(out, name);
        g_free(name);
    } else if (!strcmp(f, "error_code")) {
        g_string_append_printf(out, "%d", error_code(arg_str(args, 0), arg_str(args, 1), json_is_true(arg(args, 2))));
    } else if (!strcmp(f, "link_login")) {
        char *value = link_login(arg_str(args, 0), *arg_str(args, 1) ? arg_str(args, 1) : "user");
        json_quote(out, value);
        g_free(value);
    } else if (!strcmp(f, "share_lines")) {
        GPtrArray *shares = g_ptr_array_new_with_free_func((GDestroyNotify)share_free);
        const Json *list = arg(args, 0);
        for (guint i = 0; list && list->type == J_ARRAY && i < list->items->len; i++) {
            Share *share = g_new0(Share, 1);
            share->name = g_strdup(arg_str(list->items->pdata[i], 0));
            share->comment = g_strdup(arg_str(list->items->pdata[i], 1));
            g_ptr_array_add(shares, share);
        }
        char *lines = share_lines(shares);
        json_quote(out, lines);
        g_free(lines);
        g_ptr_array_free(shares, TRUE);
    } else if (!strcmp(f, "wait_for_answer")) {
        const Json *seconds = arg(args, 1);
        Pretend pretend = { arg(args, 0), seconds && seconds->type == J_NUMBER ? seconds->number : 0.25, 0, 0 };
        Asking asking = { pretend_stat, pretend_clock, pretend_sleep, &pretend };
        if (!pretend.outcomes || pretend.outcomes->type != J_ARRAY || !pretend.outcomes->items->len)
            g_string_append(out, "null");
        else if (wait_for_answer("/share", &asking, &why))
            g_string_append_printf(out, "{\"asked\": %d, \"error\": null}", pretend.asked);
        else
            g_string_append_printf(out, "{\"asked\": %d, \"error\": %d}", pretend.asked, why.code);
    } else if (!strcmp(f, "open_files")) {
        g_string_append(out, open_files(arg_str(args, 0)) ? "true" : "false");
    } else
        g_string_append(out, "null");
    g_free(why.message);
}

static int check(void)
{
    char *line = NULL;
    size_t size = 0;
    while (getline(&line, &size, stdin) > 0) {
        Json *call = json_parse(line, NULL);
        GString *out = g_string_new(NULL);
        if (call)
            check_call(call, out);
        else
            g_string_append(out, "null");
        printf("%s\n", out->str);
        fflush(stdout);
        g_string_free(out, TRUE);
        json_free(call);
    }
    free(line);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc != 2 || !strcmp(argv[1], "-h") || !strcmp(argv[1], "--help")) {
        fputs("usage: net-connect REQUEST\n\n"
              "Mount and unmount network folders with gvfs, for XP's network drives. REQUEST is a\n"
              "file of \"key=value\" lines (op=mount, unmount, list or name; result=, server=,\n"
              "share=, remote=, user=, domain=, password=, save=1, trust=, force=1, letter=), deleted as soon as it is read.\n", stderr);
        return 2;
    }
    if (!strcmp(argv[1], "--check"))
        return check();
    /* Only the mounts themselves are of interest: without this the first call
     * starts gvfs's monitors for phones, cameras and online accounts (50 MB). */
    g_setenv("GIO_USE_VOLUME_MONITOR", "unix", FALSE);
    /* gvfs's texts, which says() compares, are in the session's language. */
    setlocale(LC_MESSAGES, "");
    return request_serve(argv[1], answer, subject);
}
