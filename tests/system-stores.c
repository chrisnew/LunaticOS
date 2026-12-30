/* The names of the system certificate stores, that each is listed once, and that an open store knows its name
 * when asked to (Wine patch L0081); and that a certificate's friendly name is saved (L0083) and it is
 * found by its purposes (L0089). Prints PASS or
 * FAIL lines; the exit code is the number of FAILs. Runs on XP too.
 *
 *   i686-w64-mingw32-gcc -o system-stores.exe system-stores.c -lcrypt32 -ladvapi32 */
#define UNICODE
#include <windows.h>
#include <wincrypt.h>
#include <stdio.h>
#include <wchar.h>

static int failed;

static void check(const char *what, BOOL ok)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", what);
    failed += !ok;
}

static BOOL WINAPI count_root(const void *store, DWORD flags, PCERT_SYSTEM_STORE_INFO info, void *reserved, void *arg)
{
    (void)flags; (void)info; (void)reserved;
    if (!_wcsicmp(store, L"Root")) ++*(int *)arg;
    return TRUE;
}

/* A certificate's friendly name is set in one open store and read in the next. */
static BOOL name_is_kept(void)
{
    static const WCHAR probe[] = L"W4wProbe", given[] = L"Kept";
    CRYPT_DATA_BLOB blob = {sizeof(given), (BYTE *)given};
    HCERTSTORE root = CertOpenSystemStoreW(0, L"Root"), store;
    PCCERT_CONTEXT cert = root ? CertEnumCertificatesInStore(root, NULL) : NULL;
    WCHAR name[16] = L"";
    DWORD size = sizeof(name);
    int i;

    for (i = 0; cert && i < 3; i++)
    {
        PCCERT_CONTEXT found;
        store = CertOpenStore(CERT_STORE_PROV_SYSTEM_REGISTRY_W, 0, 0, CERT_SYSTEM_STORE_CURRENT_USER, probe);
        if (!i) CertAddCertificateContextToStore(store, cert, CERT_STORE_ADD_REPLACE_EXISTING, NULL);
        else if ((found = CertEnumCertificatesInStore(store, NULL)))
        {
            if (i == 1) CertSetCertificateContextProperty(found, CERT_FRIENDLY_NAME_PROP_ID, 0, &blob);
            else CertGetCertificateContextProperty(found, CERT_FRIENDLY_NAME_PROP_ID, name, &size);
            CertFreeCertificateContext(found);
        }
        CertCloseStore(store, 0);
    }
    RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\Microsoft\\SystemCertificates\\W4wProbe");
    if (cert) CertFreeCertificateContext(cert);
    if (root) CertCloseStore(root, 0);
    return !wcscmp(name, given);
}

/* How many certificates of the store a search by purpose finds. */
static int count_by_usage(HCERTSTORE store, DWORD flags, char *oid)
{
    CERT_ENHKEY_USAGE usage = {1, &oid};
    PCCERT_CONTEXT cert = NULL;
    int count = 0;

    while ((cert = CertFindCertificateInStore(store, X509_ASN_ENCODING, flags, CERT_FIND_ENHKEY_USAGE, &usage, cert)))
        ++count;
    return count;
}

static void check_usages(void)
{
    HCERTSTORE store = CertOpenStore(CERT_STORE_PROV_MEMORY, 0, 0, CERT_STORE_CREATE_NEW_FLAG, NULL);
    HCERTSTORE root = CertOpenSystemStoreW(0, L"Root");
    PCCERT_CONTEXT cert = NULL, copy;
    static char server[] = szOID_PKIX_KP_SERVER_AUTH, client[] = szOID_PKIX_KP_CLIENT_AUTH;
    char *ids[] = {server};
    CERT_ENHKEY_USAGE only_server = {1, ids}, nothing = {0, NULL};
    int i, found = 0;

    /* Three that have no usage of their own: the first is left so, one gets "server", one gets "nothing". */
    while (found < 3 && (cert = CertEnumCertificatesInStore(root, cert)))
    {
        DWORD size = 0;
        if (CertGetEnhancedKeyUsage(cert, CERT_FIND_EXT_ONLY_ENHKEY_USAGE_FLAG, NULL, &size)) continue;
        if (!CertAddEncodedCertificateToStore(store, X509_ASN_ENCODING, cert->pbCertEncoded, cert->cbCertEncoded,
                                              CERT_STORE_ADD_NEW, &copy)) continue;
        if (found == 1) CertSetEnhancedKeyUsage(copy, &only_server);
        if (found == 2) CertSetEnhancedKeyUsage(copy, &nothing);
        CertFreeCertificateContext(copy);
        ++found;
    }
    if (cert) CertFreeCertificateContext(cert);
    check("three certificates to search", found == 3);
    i = count_by_usage(store, 0, server);
    check("by purpose: only the one that names it", i == 1);
    i = count_by_usage(store, CERT_FIND_OPTIONAL_ENHKEY_USAGE_FLAG | CERT_FIND_VALID_ENHKEY_USAGE_FLAG, server);
    check("by purpose, optional and valid: the one without a list too", i == 2);
    i = count_by_usage(store, CERT_FIND_OPTIONAL_ENHKEY_USAGE_FLAG | CERT_FIND_VALID_ENHKEY_USAGE_FLAG, client);
    check("by another purpose: only the one without a list", i == 1);
    i = count_by_usage(store, CERT_FIND_NO_ENHKEY_USAGE_FLAG, server);
    check("without a purpose: the one without a list", i == 1);
    CertCloseStore(store, 0);
    if (root) CertCloseStore(root, 0);
}

int main(void)
{
    static const struct { const WCHAR *store, *name; } names[] =
    {
        {L"Root", L"Trusted Root Certification Authorities"}, {L"MY", L"Personal"},
        {L"AuthRoot", L"Third-Party Root Certification Authorities"}, {L"Trust", L"Enterprise Trust"},
        {L"TrustedPeople", L"Trusted People"}, {L"Disallowed", L"Untrusted Certificates"},
    };
    char text[64];
    int roots = 0;
    HCERTSTORE store;

    for (unsigned i = 0; i < ARRAYSIZE(names); i++)
    {
        const WCHAR *name = CryptFindLocalizedName(names[i].store);
        snprintf(text, sizeof(text), "the name of %ls", names[i].store);
        check(text, name && !wcscmp(name, names[i].name));
    }
    /* Opened once, it is in the registry. */
    store = CertOpenStore(CERT_STORE_PROV_SYSTEM_W, 0, 0, CERT_SYSTEM_STORE_LOCAL_MACHINE, L"Root");
    check("Root opens", store != NULL);
    if (store) CertCloseStore(store, 0);
    check("the local machine's stores can be listed",
          CertEnumSystemStore(CERT_SYSTEM_STORE_LOCAL_MACHINE, NULL, &roots, count_root));
    snprintf(text, sizeof(text), "Root is listed once (%d)", roots);
    check(text, roots == 1);
    store = CertOpenStore(CERT_STORE_PROV_SYSTEM_W, 0, 0,
                          CERT_SYSTEM_STORE_LOCAL_MACHINE | CERT_STORE_SET_LOCALIZED_NAME_FLAG, L"Root");
    {
        WCHAR name[64] = L"";
        DWORD size = sizeof(name);
        check("CERT_STORE_SET_LOCALIZED_NAME_FLAG gives the open store its name",
              store && CertGetStoreProperty(store, CERT_STORE_LOCALIZED_NAME_PROP_ID, name, &size) &&
              !wcscmp(name, L"Trusted Root Certification Authorities"));
    }
    if (store) CertCloseStore(store, 0);
    check("a certificate's new friendly name is saved", name_is_kept());
    check_usages();
    return failed;
}
