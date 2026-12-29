/* The certificates that Linux trusts, for XP's Certificates console. Runs as
 * root: through pkexec, or from Debian's update-ca-certificates.
 *
 *   win4wine-certificates add       trust the certificate on stdin
 *   win4wine-certificates remove    trust it no longer
 *   win4wine-certificates follow    write Chromium's policy (see below)
 *
 * The certificate is its DER form in base64. What is trusted is Debian's to keep:
 *
 *   /etc/ca-certificates.conf         the package's own; a line that begins with "!"
 *                                     is switched off, which updates of the package keep
 *   /usr/local/share/ca-certificates  what was added here, by hand or by "add"
 *                                     (lunaticos-SHA1.crt)
 *
 * and update-ca-certificates makes /etc/ssl/certs of it. So "remove" switches one of
 * Debian's off, and "add" switches it on again; another one's file goes to
 * /var/lib/lunaticos/removed-certificates, not away. When the bundle does not
 * say afterwards what was asked for, all is put back.
 *
 * Chromium has a list of its own and does not read Debian's. "follow", which the hook
 * /etc/ca-certificates/update.d/lunaticos-chromium runs at the end of every
 * update-ca-certificates, whoever started it, gives it the differences as a policy:
 * what was added, and what is switched off. Without any there is no policy, and
 * Chromium does not say that it is managed.
 *
 * Installed as /usr/local/libexec/win4wine-certificates, a root-owned copy of
 * .local/bridge/win4wine-certificates (session/account-setup.c makes it). It runs only
 * from there, so that no file the user can write ever runs as root. The action is
 * org.lunaticos.certificates, after an administrator's password.
 *
 * session/certificates.c runs it. Exit status 0 when it is as asked, 1 or 2 for a wrong
 * call, 3 when something failed, 4 when it is no certificate, 5 when it shares its
 * file with others.
 *
 * Only the C library: nothing else is loaded into a program that runs as root.
 *
 * bridge-wm/build.sh builds it into .local/bridge/win4wine-certificates. */
#define _GNU_SOURCE
#include "pem.h"

#include <errno.h>
#include <fcntl.h>
#include <ftw.h>
#include <limits.h>
#include <sys/file.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define INSTALLED "/usr/local/libexec/win4wine-certificates"
#define CONF "/etc/ca-certificates.conf"
#define PACKAGED "/usr/share/ca-certificates"
#define LOCAL "/usr/local/share/ca-certificates"
#define REMOVED "/var/lib/lunaticos/removed-certificates"
#define POLICY_FOLDER "/etc/chromium/policies/managed"
#define POLICY POLICY_FOLDER "/lunaticos-certificates.json"
#define LOCK "/run/lock/win4wine-certificates.lock"
#define UPDATE "/usr/sbin/update-ca-certificates"
#define OPENSSL "/usr/bin/openssl"
/* Seconds until one of them is ended. */
#define TIMEOUT 120
enum { DONE, WRONG_SETUP, WRONG_WORDS, FAILED, NO_CERTIFICATE, SHARED_FILE };

/* Refuse to run unless this is the installed copy, as root, and from pkexec unless it only follows. */
static void check_setup(bool follows)
{
    char self[PATH_MAX];
    ssize_t length = readlink("/proc/self/exe", self, sizeof(self) - 1);
    const char *problem = NULL;
    if (geteuid() != 0)
        problem = "win4wine-certificates runs as root (through pkexec)";
    else if (length < 0 || (self[length] = 0, strcmp(self, INSTALLED)))
        problem = "win4wine-certificates runs only from " INSTALLED;
    else if (!follows && !getenv("PKEXEC_UID"))
        problem = "win4wine-certificates runs only through pkexec";
    if (problem) {
        fprintf(stderr, "%s\n", problem);
        exit(WRONG_SETUP);
    }
}

/* Run ARGV with INPUT (a file, or -1); whether it worked, with the start of what it said in OUT. */
static bool run(char *const argv[], int input, char *out, size_t room)
{
    int said[2], status = 1;
    size_t length = 0;
    ssize_t n;
    char rest[512];
    if (pipe2(said, O_CLOEXEC))
        return false;
    pid_t child = fork();
    if (child < 0)
        return false;
    if (!child) {
        char *environment[] = { "LC_ALL=C.UTF-8", "PATH=/usr/sbin:/usr/bin:/sbin:/bin", NULL };
        int null = open("/dev/null", O_RDWR);
        dup2(input < 0 ? null : input, 0);
        dup2(said[1], 1);
        alarm(TIMEOUT); /* kept across execve */
        execve(argv[0], argv, environment);
        _exit(127);
    }
    close(said[1]);
    while ((n = read(said[0], rest, sizeof(rest))) > 0 || (n < 0 && errno == EINTR))
        for (ssize_t i = 0; i < n; i++)
            if (length + 1 < room)
                out[length++] = rest[i];
    close(said[0]);
    if (room)
        out[length] = 0;
    while (waitpid(child, &status, 0) < 0 && errno == EINTR)
        ;
    return WIFEXITED(status) && !WEXITSTATUS(status);
}

/* update-ca-certificates; FRESH, which it needs to notice that a file has gone. */
static bool update(void)
{
    char *argv[] = { UPDATE, "--fresh", NULL };
    return run(argv, -1, NULL, 0);
}

static bool trusted(const unsigned char *der, size_t size)
{
    bool there;
    pem_file(CA_BUNDLE, der, size, &there);
    return there;
}

/* TEXT into the file PATH in one piece, or the file away without a TEXT. */
static bool put(const char *path, const char *text)
{
    char temporary[PATH_MAX];
    if (!text)
        return !unlink(path) || errno == ENOENT;
    /* (update-ca-certificates takes only names that end in .crt) */
    if (snprintf(temporary, sizeof(temporary), "%s.new", path) >= (int)sizeof(temporary))
        return false;
    unlink(temporary);
    int file = open(temporary, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0644);
    size_t length = strlen(text), done = 0;
    ssize_t n = 0;
    while (file >= 0 && done < length && (n = write(file, text + done, length - done)) > 0)
        done += (size_t)n;
    bool ok = file >= 0 && done == length && !fchmod(file, 0644) && !fsync(file);
    if (file >= 0)
        ok = !close(file) && ok;
    if (!ok || rename(temporary, path)) {
        fprintf(stderr, "%s: %s\n", path, strerror(errno));
        unlink(temporary);
        return false;
    }
    return true;
}

/* The folder PATH and those above it. */
static bool make_folders(const char *path)
{
    char part[PATH_MAX];
    snprintf(part, sizeof(part), "%s/", path);
    for (char *slash = part + 1; (slash = strchr(slash, '/')); *slash++ = '/') {
        *slash = 0;
        if (mkdir(part, 0755) && errno != EEXIST)
            return false;
    }
    return true;
}

/* What was changed, to put it back. */
static struct { char *path, *before; } changes[16];
static size_t changed;

static bool change(const char *path, const char *text)
{
    if (changed == sizeof(changes) / sizeof(changes[0]))
        return false;
    char *before = read_text(path, PEM_BYTES);
    if (!put(path, text)) {
        free(before);
        return false;
    }
    changes[changed].path = strdup(path);
    changes[changed++].before = before;
    return true;
}

/* Whether all is as asked now; otherwise it is put back. */
static int finish(const unsigned char *der, size_t size, bool wanted)
{
    if (update() && trusted(der, size) == wanted)
        return DONE;
    fputs("The certificates are put back as they were\n", stderr);
    while (changed--)
        put(changes[changed].path, changes[changed].before);
    update();
    return FAILED;
}

/* Switch Debian's own certificate on or off; how many of its lines changed, -1 when that failed. */
static int switch_packaged(const unsigned char *der, size_t size, bool on)
{
    char *conf = read_text(CONF, PEM_BYTES), *line, *rest = conf;
    if (!conf)
        return 0;
    char *text = calloc(2, strlen(conf) + 2), *end = text;
    int count = 0;
    while (text && rest && *rest) {
        char path[PATH_MAX];
        bool off, there = false;
        line = strsep(&rest, "\n");
        off = *line == '!';
        const char *name = line + off;
        if (*name && *name != '#' && off == on && !strstr(name, "..") &&
            snprintf(path, sizeof(path), PACKAGED "/%s", name) < (int)sizeof(path))
            pem_file(path, der, size, &there);
        if (there)
            count++;
        end += sprintf(end, "%s%s\n", there ? on ? "" : "!" : off ? "!" : "", name);
    }
    if (!text || (count && !change(CONF, text)))
        count = -1;
    free(text);
    free(conf);
    return count;
}

/* The certificate files below LOCAL, as update-ca-certificates finds them. */
static char *local[1024];
static size_t locals;

static int found_file(const char *path, const struct stat *st, int type, struct FTW *where)
{
    (void)where;
    size_t length = strlen(path);
    if (type == FTW_F && S_ISREG(st->st_mode) && length > 4 && !strcmp(path + length - 4, ".crt") &&
        locals < sizeof(local) / sizeof(local[0]))
        local[locals++] = strdup(path);
    return 0;
}

static int compare(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

static void find_locals(void)
{
    nftw(LOCAL, found_file, 8, 0);
    qsort(local, locals, sizeof(local[0]), compare);
}

/* The SHA-1 fingerprint, by which Windows names a certificate, as OpenSSL reads it; whether it is a certificate. */
static bool fingerprint(const unsigned char *der, size_t size, char name[41])
{
    char *argv[] = { OPENSSL, "x509", "-inform", "DER", "-noout", "-fingerprint", "-sha1", NULL };
    char said[256];
    int file = memfd_create("certificate", MFD_CLOEXEC);
    bool ok = file >= 0 && write(file, der, size) == (ssize_t)size && !lseek(file, 0, SEEK_SET) &&
              run(argv, file, said, sizeof(said));
    if (file >= 0)
        close(file);
    const char *c = ok ? strchr(said, '=') : NULL;
    size_t n = 0;
    for (; c && *c && n < 40; c++)
        if ((*c >= '0' && *c <= '9') || (*c >= 'A' && *c <= 'F'))
            name[n++] = *c;
    name[n] = 0;
    return n == 40;
}

/* DER in base64, in lines of WIDTH characters (0: one line), to be freed. */
static char *base64_encode(const unsigned char *der, size_t size, size_t width)
{
    static const char digits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    char *text = malloc(size * 2 + 8), *c = text;
    for (size_t i = 0, column = 0; text && i < size; i += 3) {
        unsigned bits = (unsigned)der[i] << 16 | (i + 1 < size ? (unsigned)der[i + 1] << 8 : 0) |
                        (i + 2 < size ? der[i + 2] : 0);
        *c++ = digits[bits >> 18];
        *c++ = digits[bits >> 12 & 63];
        *c++ = i + 1 < size ? digits[bits >> 6 & 63] : '=';
        *c++ = i + 2 < size ? digits[bits & 63] : '=';
        if (width && (column += 4) >= width) {
            *c++ = '\n';
            column = 0;
        }
    }
    if (text)
        *c = 0;
    return text;
}

static int add(const unsigned char *der, size_t size)
{
    char name[41], path[PATH_MAX], text[DER_BYTES * 2 + 256];
    if (!fingerprint(der, size, name)) {
        fputs("Not a certificate\n", stderr);
        return NO_CERTIFICATE;
    }
    if (trusted(der, size))
        return DONE;
    int switched = switch_packaged(der, size, true);
    if (!switched) {
        char *body = base64_encode(der, size, 64);
        snprintf(path, sizeof(path), LOCAL "/lunaticos-%s.crt", name);
        snprintf(text, sizeof(text), "-----BEGIN CERTIFICATE-----\n%s%s-----END CERTIFICATE-----\n", body ? body : "",
                 body && *body && body[strlen(body) - 1] != '\n' ? "\n" : "");
        free(body);
        if (!make_folders(LOCAL) || !change(path, text))
            switched = -1;
    }
    return switched < 0 ? FAILED : finish(der, size, true);
}

static int take_away(const unsigned char *der, size_t size)
{
    bool there;
    if (!trusted(der, size))
        return DONE;
    find_locals();
    for (size_t i = 0; i < locals; i++)
        if (pem_file(local[i], der, size, &there) > 1 && there) {
            fprintf(stderr, "%s holds other certificates too\n", local[i]);
            return SHARED_FILE;
        }
    bool ok = switch_packaged(der, size, false) >= 0 && make_folders(REMOVED);
    for (size_t i = 0; ok && i < locals; i++) {
        char kept[PATH_MAX];
        if (pem_file(local[i], der, size, &there) != 1 || !there)
            continue;
        char *text = read_text(local[i], PEM_BYTES);
        ok = snprintf(kept, sizeof(kept), REMOVED "/%s", strrchr(local[i], '/') + 1) < (int)sizeof(kept) && text &&
             put(kept, text) && change(local[i], NULL);
        free(text);
    }
    if (!ok && !changed)
        return FAILED;
    return finish(der, size, false);
}

/* Each certificate in the file PATH onto LIST, a list of JSON strings. */
static void list_file(FILE *list, const char *path)
{
    char *text = read_text(path, PEM_BYTES);
    const char *next = text;
    unsigned char *der;
    size_t size;
    while (text && (der = pem_next(&next, &size))) {
        char *body = base64_encode(der, size, 0);
        if (body)
            fprintf(list, "%s\n    \"%s\"", ftell(list) ? "," : "", body);
        free(body);
        free(der);
    }
    free(text);
}

static int follow(void)
{
    char *added = NULL, *off = NULL, *text = NULL, *conf = read_text(CONF, PEM_BYTES), *rest = conf;
    size_t added_size, off_size;
    FILE *adds = open_memstream(&added, &added_size), *offs = open_memstream(&off, &off_size);
    if (!adds || !offs)
        return FAILED;
    find_locals();
    for (size_t i = 0; i < locals; i++)
        list_file(adds, local[i]);
    while (rest && *rest) {
        char path[PATH_MAX];
        const char *line = strsep(&rest, "\n");
        bool is_off = *line == '!';
        const char *name = line + is_off;
        if (!*name || *name == '#' || strstr(name, "..") ||
            snprintf(path, sizeof(path), PACKAGED "/%s", name) >= (int)sizeof(path))
            continue;
        /* Chromium knows Mozilla's by itself: only those of another package are news to it. */
        if (is_off)
            list_file(offs, path);
        else if (strncmp(name, "mozilla/", 8))
            list_file(adds, path);
    }
    free(conf);
    if (fclose(adds) || fclose(offs))
        return FAILED;
    if ((*added || *off) &&
        asprintf(&text, "{\n  \"CACertificates\": [%s\n  ],\n  \"CADistrustedCertificates\": [%s\n  ]\n}\n", added, off) < 0)
        return FAILED;
    char *now = read_text(POLICY, PEM_BYTES);
    if (text ? now && !strcmp(now, text) : !now)
        return DONE;
    return (!text || make_folders(POLICY_FOLDER)) && put(POLICY, text) ? DONE : FAILED;
}

/* The certificate on stdin; it must be one DER sequence and nothing behind it. */
static unsigned char *read_certificate(size_t *size)
{
    static char text[DER_BYTES * 4 / 3 + 1024];
    size_t length = fread(text, 1, sizeof(text), stdin);
    unsigned char *der = length < sizeof(text) ? base64_decode(text, length, size) : NULL;
    if (!der || *size < 128 || *size > DER_BYTES || der[0] != 0x30)
        return NULL;
    size_t bytes = der[1] < 0x80 ? 0 : der[1] & 0x7f, inner = bytes ? 0 : der[1];
    if (bytes > 3)
        return NULL;
    for (size_t i = 0; i < bytes; i++)
        inner = inner << 8 | der[2 + i];
    return inner + 2 + bytes == *size ? der : NULL;
}

int main(int argc, char **argv)
{
    bool adds = argc == 2 && !strcmp(argv[1], "add"), removes = argc == 2 && !strcmp(argv[1], "remove");
    bool follows = argc == 2 && !strcmp(argv[1], "follow");
    if (!adds && !removes && !follows) {
        fputs("usage: win4wine-certificates add|remove < CERTIFICATE | follow\n", stderr);
        return WRONG_WORDS;
    }
    check_setup(follows);
    umask(022);
    if (follows)
        return follow(); /* (without the lock, which the one that started it may hold) */
    size_t size = 0;
    unsigned char *der = read_certificate(&size);
    if (!der) {
        fputs("Not a certificate\n", stderr);
        return NO_CERTIFICATE;
    }
    int lock = open(LOCK, O_RDWR | O_CREAT | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (lock < 0 || flock(lock, LOCK_EX)) {
        fprintf(stderr, "%s: %s\n", LOCK, strerror(errno));
        return FAILED;
    }
    return adds ? add(der, size) : take_away(der, size);
}
