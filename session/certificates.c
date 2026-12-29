/* Have Linux trust a certificate, or no longer: what XP's Certificates console
 * changes in the computer's Trusted Root Certification Authorities.
 *
 * xp-explorer/helpers/lunaticcerts.dll runs it (session/request.h has the form of
 * the request and the answer):
 *
 *   op=add|remove
 *   cert=BASE64         the certificate (DER)
 *
 * It asks for an administrator's password, by way of session/certificates-root.c
 * and pkexec (session/account-setup.c), but not for what is so already: Linux's
 * list, /etc/ssl/certs/ca-certificates.crt, can be read by everyone. An answer of
 * ERROR_CANCELLED means that the password was not given, ERROR_ACCESS_DENIED that
 * polkit refused, or that the certificate shares its file with others.
 *
 * bridge-wm/build.sh builds it into .local/bridge/certificates; w4w extras puts it
 * into C:\xp\bin, beside the DLL. */
#include "pem.h"
#include "request.h"

#include <gio/gio.h>
#include <sys/prctl.h>

#define HELPER "/usr/local/libexec/win4wine-certificates"
/* The process that runs pkexec, which the permission prompt shows as the program
 * (Linux keeps 15 characters). */
#define PROGRAM_NAME "Certificates"

enum { ACCESS_DENIED = 5, INVALID_DATA = 13, CANCELLED = 1223 };
/* pkexec's own: the prompt was cancelled, or it was not allowed (or is missing). */
enum { PKEXEC_CANCELLED = 126, PKEXEC_REFUSED = 127 };
/* session/certificates-root.c's. */
enum { NO_CERTIFICATE = 4, SHARED_FILE = 5 };

static bool answer(GHashTable *request, char **reply, Refusal *why)
{
    const char *op = request_text(request, "op"), *text = request_text(request, "cert");
    bool add = !strcmp(op, "add"), there = false, done = false;
    size_t size = 0;
    (void)reply;
    if (!add && strcmp(op, "remove"))
        return refuse(why, ERROR_INVALID_PARAMETER, "no such request: %s", op);
    unsigned char *der = base64_decode(text, strlen(text), &size);
    if (!der || !size) {
        free(der);
        return refuse(why, INVALID_DATA, "not a certificate");
    }
    pem_file(CA_BUNDLE, der, size, &there);
    free(der);
    if (there == add)
        return true;

    GError *error = NULL;
    char *err = NULL;
    const char *argv[] = { "pkexec", "--disable-internal-agent", HELPER, op, NULL };
    GSubprocess *child = g_subprocess_newv(argv, G_SUBPROCESS_FLAGS_STDIN_PIPE | G_SUBPROCESS_FLAGS_STDOUT_SILENCE |
                                                     G_SUBPROCESS_FLAGS_STDERR_PIPE, &error);
    if (!child || !g_subprocess_communicate_utf8(child, text, NULL, NULL, &err, &error)) {
        refuse(why, ACCESS_DENIED, "pkexec: %s", error->message);
        g_clear_error(&error);
    } else {
        int status = g_subprocess_get_if_exited(child) ? g_subprocess_get_exit_status(child) : -1;
        char *said = join_words(err ? err : "");
        done = !status;
        if (status)
            refuse(why, status == PKEXEC_CANCELLED ? CANCELLED :
                        status == PKEXEC_REFUSED || status == SHARED_FILE ? ACCESS_DENIED :
                        status == NO_CERTIFICATE ? INVALID_DATA : ERROR_UNEXP_NET_ERR,
                   "win4wine-certificates ended with %d: %s", status, said);
        g_free(said);
    }
    g_clear_object(&child);
    g_free(err);
    return done;
}

static char *subject(GHashTable *request)
{
    (void)request;
    return g_strdup("");
}

int main(int argc, char **argv)
{
    if (argc != 2 || argv[1][0] == '-') {
        fputs("usage: certificates REQUEST\n\nREQUEST is a file with op=add|remove, cert= and result= lines\n", stderr);
        return 2;
    }
    prctl(PR_SET_NAME, PROGRAM_NAME);
    return request_serve(argv[1], answer, subject);
}
