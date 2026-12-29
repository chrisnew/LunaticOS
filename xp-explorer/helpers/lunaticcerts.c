/* LunaticOS's provider for the computer's trusted root certificates: XP's
 * Certificates console changes those of the Linux system.
 *
 * Wine shows Linux's certificates in the local computer's Trusted Root Certification
 * Authorities, but keeps to itself what is changed there. In the programs with which a
 * person manages certificates, Wine's crypt32 asks this DLL first (patch L0082),
 * named by the value RootStoreProvider of HKLM\Software\win4wine (w4w extras):
 *
 *   RootStoreProviderChange    have Linux trust a certificate, or no longer. An error is
 *                              what the console then reports, and nothing changes
 *   RootStoreProviderChanged   whether Linux's list is another one than at the last
 *                              call: Wine then reads it again
 *
 * The change is made by "certificates" beside this DLL (session/certificates.c), after
 * an administrator's password.
 *
 * Public Win32 APIs, and Wine's path functions. */
#ifndef UNICODE
#define UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincrypt.h>
/* A certificate of 64 KB, in base64. */
#define REQUEST_BYTES 90112
#include "linuxhelper.h"
#include "waiting.h"

/* More than the helper takes: the prompt may wait for its turn and for the password. */
#define CHANGE_MS 420000

static HMODULE module;

DWORD WINAPI RootStoreProviderChange(const BYTE *cert, DWORD size, BOOL trust)
{
    static const char key[] = "cert=";
    struct request *request;
    WCHAR helper[MAX_PATH], *slash;
    DWORD length, error;

    if (!cert || !size) return ERROR_INVALID_PARAMETER;
    length = GetModuleFileNameW(module, helper, MAX_PATH);
    if (!length || length >= MAX_PATH - 16 || !(slash = wcsrchr(helper, '\\'))) return ERROR_FILE_NOT_FOUND;
    wcscpy(slash + 1, L"certificates");

    if (!(request = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*request)))) return ERROR_NOT_ENOUGH_MEMORY;
    add_line(request, "op", trust ? L"add" : L"remove");
    memcpy(request->text + request->length, key, sizeof(key) - 1);
    request->length += sizeof(key) - 1;
    length = sizeof(request->text) - request->length;
    if (!CryptBinaryToStringA(cert, size, CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, request->text + request->length,
                              &length))
        error = ERROR_INVALID_DATA;
    else
    {
        request->length += strlen(request->text + request->length);
        request->text[request->length++] = '\n';
        error = run_waiting(GetActiveWindow(), helper, request, NULL, 0, CHANGE_MS);
    }
    HeapFree(GetProcessHeap(), 0, request);
    return error;
}

BOOL WINAPI RootStoreProviderChanged(void)
{
    static FILETIME last;
    static BOOL known;
    WIN32_FILE_ATTRIBUTE_DATA data;
    BOOL changed;

    if (!GetFileAttributesExW(L"Z:\\etc\\ssl\\certs\\ca-certificates.crt", GetFileExInfoStandard, &data)) return FALSE;
    changed = known && CompareFileTime(&last, &data.ftLastWriteTime);
    last = data.ftLastWriteTime;
    known = TRUE;
    return changed;
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void *reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH)
    {
        module = instance;
        DisableThreadLibraryCalls(instance);
    }
    return TRUE;
}
