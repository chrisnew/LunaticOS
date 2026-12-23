/* version.dll's VerQueryValueIndexW, which XP's shell32 calls for the Version
 * tab of a file's Properties: name and value of the entry with a number.
 *
 *   version-index-test.exe [DLL]    the checks; exit code 0 and PASS when all pass
 *
 * DLL is another version.dll, such as XP's own (I386/VERSION.DL_ on the XP
 * media, extracted under another name into .local/); it passes under Wine.
 * Not documented, so the arguments were found by calling XP's. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define STRINGS L"\\StringFileInfo\\040904B0"

typedef DWORD (WINAPI *size_t_)(const WCHAR *, DWORD *);
typedef BOOL (WINAPI *info_t)(const WCHAR *, DWORD, DWORD, void *);
typedef BOOL (WINAPI *index_t)(const void *, const WCHAR *, DWORD, WCHAR **, void **, UINT *);

static index_t query;
static int failures;

static void check(int ok, const WCHAR *what, DWORD index)
{
    if (ok) return;
    failures++;
    printf("FAIL %ls [%lu]\n", what, index);
}

static void found(const void *block, const WCHAR *path, DWORD index, const WCHAR *name,
                  const void *data, UINT size, UINT length)
{
    WCHAR *key = NULL;
    void *value = NULL;
    UINT len = 0xcccc;
    BOOL ret = query(block, path, index, &key, &value, &len);

    check(ret && key && !wcscmp(key, name) && value && len == length &&
          !memcmp(value, data, size), path, index);
}

static void missing(const void *block, const WCHAR *path, DWORD index)
{
    WCHAR *key = NULL;
    void *value = NULL;
    UINT len = 0xcccc;
    BOOL ret;

    SetLastError(0xdeadbeef);
    ret = query(block, path, index, &key, &value, &len);
    check(!ret && GetLastError() == ERROR_RESOURCE_TYPE_NOT_FOUND && !len && !key && !value,
          path, index);
}

/* A 16-bit program's resource has ANSI strings. Made here: root, StringFileInfo,
 * 040904E4 and its strings. XP's own 32-bit version.dll was not asked about these. */
static unsigned int put16(BYTE *block, unsigned int *pos, const char *key, const void *value, WORD len)
{
    unsigned int start = *pos;

    memcpy(block + start + 2, &len, 2);
    strcpy((char *)block + start + 4, key);
    *pos = (start + 4 + strlen(key) + 1 + 3) & ~3u;
    if (len) memcpy(block + *pos, value, len);
    *pos = (*pos + len + 3) & ~3u;
    return start;
}

static void end16(BYTE *block, unsigned int start, unsigned int pos)
{
    WORD len = pos - start;
    memcpy(block + start, &len, 2);
}

static void sixteen(const char *copyright)
{
    static BYTE block[4096];
    static const VS_FIXEDFILEINFO fixed;
    unsigned int pos = 0, root, info, table, entry;

    memset(block, 0, sizeof(block));
    root = put16(block, &pos, "VS_VERSION_INFO", &fixed, sizeof(fixed));
    info = put16(block, &pos, "StringFileInfo", NULL, 0);
    table = put16(block, &pos, "040904E4", NULL, 0);
    entry = put16(block, &pos, "CompanyName", "Maxis", 6);
    end16(block, entry, pos);
    entry = put16(block, &pos, "Empty", NULL, 0);
    end16(block, entry, pos);
    entry = put16(block, &pos, "LegalCopyright", copyright, strlen(copyright) + 1);
    end16(block, entry, pos);
    end16(block, table, pos);
    end16(block, info, pos);
    end16(block, root, pos);

    if (strlen(copyright) > 60)
    {
        WCHAR wide[200];
        int len = MultiByteToWideChar(CP_ACP, 0, copyright, -1, wide, 200);

        found(block, L"\\StringFileInfo\\040904E4", 0, L"CompanyName", L"Maxis", 12, 6);
        found(block, L"\\StringFileInfo\\040904E4", 1, L"Empty", L"", 2, 0);
        found(block, L"\\StringFileInfo\\040904E4", 2, L"LegalCopyright", wide, len * 2, len);
        missing(block, L"\\StringFileInfo\\040904E4", 3);
    }
    else  /* the area for the converted strings is too small for the last one */
    {
        WCHAR *key = NULL;
        void *value = NULL;
        UINT len = 0xcccc;

        SetLastError(0xdeadbeef);
        check(!query(block, L"\\StringFileInfo\\040904E4", 2, &key, &value, &len) && !len &&
              !key && !value && GetLastError() == ERROR_INSUFFICIENT_BUFFER, L"small 16-bit", 2);
    }
}

int wmain(int argc, WCHAR **argv)
{
    static const WORD translation[] = { 0x409, 1200, 0x407, 1200 };
    HMODULE module = LoadLibraryW(argc > 1 ? argv[1] : L"version.dll");
    size_t_ get_size = (size_t_)(void *)GetProcAddress(module, "GetFileVersionInfoSizeW");
    info_t get_info = (info_t)(void *)GetProcAddress(module, "GetFileVersionInfoW");
    WCHAR path[MAX_PATH];
    DWORD size, handle;
    void *block;

    query = (index_t)(void *)GetProcAddress(module, "VerQueryValueIndexW");
    if (!get_size || !get_info || !query)
    {
        printf("FAIL no VerQueryValueIndexW\n");
        return 1;
    }
    GetModuleFileNameW(NULL, path, MAX_PATH);
    size = get_size(path, &handle);
    block = calloc(1, size + 1);
    if (!size || !block || !get_info(path, 0, size, block))
    {
        printf("FAIL no version resource\n");
        return 1;
    }

    found(block, STRINGS, 0, L"CompanyName", L"LunaticOS", 20, 10);
    found(block, STRINGS, 1, L"Empty", L"", 2, 1);
    found(block, STRINGS, 2, L"FileDescription", L"Version index probe", 40, 20);
    found(block, STRINGS, 3, L"Odd", L"abc", 8, 4);
    missing(block, STRINGS, 4);
    found(block, L"StringFileInfo\\040904b0", 0, L"CompanyName", L"LunaticOS", 20, 10);
    found(block, L"\\StringFileInfo\\040704B0", 0, L"CompanyName", L"Zweite", 14, 7);
    missing(block, L"\\StringFileInfo\\040704B0", 1);
    found(block, L"\\StringFileInfo", 1, L"040704B0", L"", 0, 0);
    missing(block, L"\\StringFileInfo", 2);
    found(block, L"\\VarFileInfo", 0, L"Translation", translation, sizeof(translation), sizeof(translation));
    missing(block, L"\\VarFileInfo\\Translation", 0);
    missing(block, L"\\StringFileInfo\\040904B0\\CompanyName", 0);
    missing(block, L"\\", 0);
    missing(block, L"\\Nope", 0);
    if (argc == 1)
    {
        sixteen("Copyright 1995 Maxis. All rights reserved. This text makes the resource as long as real ones are.");
        sixteen("1995");
    }

    if (!failures) printf("PASS\n");
    return failures != 0;
}
