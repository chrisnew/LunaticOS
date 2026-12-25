/* BackupRead, BackupSeek and BackupWrite: a file, an empty file and a folder go out as streams and come
 * back the same, with their security, in pieces of any size (Wine patch L0046). XP's Backup works this way.
 *
 *   backup-stream.exe [FOLDER]   works in FOLDER (default: the temporary folder); PASS or FAIL per check
 *
 * Build: i686-w64-mingw32-gcc -municode -o backup-stream.exe tests/backup-stream.c -ladvapi32 */
#ifndef UNICODE
#define UNICODE
#endif
#define _WIN32_WINNT 0x0600
#include <windows.h>
#include <stddef.h>
#include <stdio.h>
#include <wchar.h>

#define HEADER offsetof(WIN32_STREAM_ID, cStreamName)
#define SIZE 300000

static BYTE data[SIZE], stream[SIZE + 65536], back[SIZE];
static int failures;

static void check(BOOL ok, const char *what)
{
    printf("%s %s", ok ? "PASS" : "FAIL", what);
    if (!ok) printf(" (error %lu)", GetLastError());
    printf("\n");
    failures += !ok;
}

static HANDLE open_file(const WCHAR *name, BOOL create)
{
    /* the access that XP's Backup asks for */
    DWORD access = create ? GENERIC_READ | GENERIC_WRITE | WRITE_DAC | WRITE_OWNER : GENERIC_READ;
    HANDLE file = CreateFileW(name, access, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                              create && GetFileAttributesW(name) == INVALID_FILE_ATTRIBUTES ? CREATE_NEW : OPEN_EXISTING,
                              FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if (file == INVALID_HANDLE_VALUE) printf("CreateFile %ls: error %lu\n", name, GetLastError());
    return file;
}

/* the whole stream of a file, read in pieces of STEP bytes */
static DWORD read_stream(const WCHAR *name, DWORD step, BOOL security)
{
    HANDLE file = open_file(name, FALSE);
    void *context = NULL;
    DWORD size = 0, got;

    while (BackupRead(file, stream + size, step, &got, FALSE, security, &context) && got) size += got;
    if (got) printf("BackupRead: error %lu\n", GetLastError());
    BackupRead(NULL, NULL, 0, NULL, TRUE, FALSE, &context);
    check(!context, "BackupRead with abort frees its context");
    CloseHandle(file);
    return size;
}

static BOOL write_stream(const WCHAR *name, DWORD size, DWORD step, BOOL security)
{
    HANDLE file = open_file(name, TRUE);
    void *context = NULL;
    DWORD done = 0, put;
    BOOL ret = TRUE;

    while (ret && done < size)
    {
        ret = BackupWrite(file, stream + done, min(step, size - done), &put, FALSE, security, &context);
        if (!ret) printf("BackupWrite at %lu: error %lu\n", done, GetLastError());
        done += put;
    }
    BackupWrite(NULL, NULL, 0, NULL, TRUE, FALSE, &context);
    CloseHandle(file);
    return ret;
}

static void print_stream(DWORD size)
{
    DWORD at = 0;

    while (at + HEADER <= size)
    {
        WIN32_STREAM_ID id;
        memcpy(&id, stream + at, HEADER);
        printf("  stream %lu, attributes %lu, %lu bytes, name %lu\n", id.dwStreamId, id.dwStreamAttributes,
               id.Size.LowPart, id.dwStreamNameSize);
        at += HEADER + id.dwStreamNameSize + id.Size.LowPart;
    }
    check(at == size, "the headers lead to the end of the stream");
}

/* gives a file a list with one entry: its owner may do everything */
static void only_for_owner(const WCHAR *name)
{
    BYTE sd[1024], list[256];
    SECURITY_DESCRIPTOR new_sd;
    PSID owner;
    BOOL defaulted;
    DWORD size;

    if (!GetFileSecurityW(name, OWNER_SECURITY_INFORMATION, sd, sizeof(sd), &size)) return;
    GetSecurityDescriptorOwner(sd, &owner, &defaulted);
    InitializeAcl((ACL *)list, sizeof(list), ACL_REVISION);
    AddAccessAllowedAce((ACL *)list, ACL_REVISION, FILE_ALL_ACCESS, owner);
    InitializeSecurityDescriptor(&new_sd, SECURITY_DESCRIPTOR_REVISION);
    SetSecurityDescriptorDacl(&new_sd, TRUE, (ACL *)list, FALSE);
    check(SetFileSecurityW(name, DACL_SECURITY_INFORMATION, &new_sd), "the file is only for its owner");
}

/* the list of a file, as bytes */
static DWORD get_list(const WCHAR *name, BYTE *buffer, DWORD size)
{
    return GetFileSecurityW(name, DACL_SECURITY_INFORMATION, (SECURITY_DESCRIPTOR *)buffer, size, &size) ? size : 0;
}

static BOOL same_list(const WCHAR *a, const WCHAR *b)
{
    static BYTE one[65536], two[65536];
    DWORD size = get_list(a, one, sizeof(one));

    return size && size == get_list(b, two, sizeof(two)) && !memcmp(one, two, size);
}

static BOOL same_content(const WCHAR *name, const BYTE *want, DWORD size)
{
    HANDLE file = open_file(name, FALSE);
    DWORD got = 0;
    BOOL ret = GetFileSize(file, NULL) == size && ReadFile(file, back, SIZE, &got, NULL) && got == size &&
               !memcmp(back, want, size);
    CloseHandle(file);
    return ret;
}

int wmain(int argc, WCHAR **argv)
{
    static const DWORD steps[] = {7, 20, 1000, 65536, sizeof(stream)};
    DWORD i, size, low, high, put;
    void *context;
    HANDLE file;

    if (argc < 2 || !SetCurrentDirectoryW(argv[1]))
    {
        WCHAR temp[MAX_PATH];
        GetTempPathW(MAX_PATH, temp);
        SetCurrentDirectoryW(temp);
    }
    DeleteFileW(L"bs-a"); DeleteFileW(L"bs-b"); DeleteFileW(L"bs-empty"); RemoveDirectoryW(L"bs-dir"); RemoveDirectoryW(L"bs-dir2");
    for (i = 0; i < SIZE; i++) data[i] = i * 7 + (i >> 8);
    file = open_file(L"bs-a", TRUE);
    WriteFile(file, data, SIZE, &put, NULL);
    CloseHandle(file);
    CloseHandle(open_file(L"bs-empty", TRUE));
    check(same_list(L"bs-a", L"bs-empty"), "two new files have the same security");
    only_for_owner(L"bs-a");
    check(!same_list(L"bs-a", L"bs-empty"), "and now not");
    CreateDirectoryW(L"bs-dir", NULL);
    CreateDirectoryW(L"bs-dir2", NULL);

    for (i = 0; i < ARRAYSIZE(steps); i++)
    {
        printf("in pieces of %lu bytes:\n", steps[i]);
        size = read_stream(L"bs-a", steps[i], TRUE);
        print_stream(size);
        DeleteFileW(L"bs-b");
        check(write_stream(L"bs-b", size, steps[i], TRUE), "BackupWrite takes the stream");
        check(same_content(L"bs-b", data, SIZE), "the content is the same");
        check(same_list(L"bs-a", L"bs-b"), "the security is the same");
    }

    printf("without security:\n");
    check(read_stream(L"bs-a", 65536, FALSE) == HEADER + SIZE, "only the data");
    printf("an empty file:\n");
    print_stream(size = read_stream(L"bs-empty", 65536, TRUE));
    DeleteFileW(L"bs-b");
    check(write_stream(L"bs-b", size, 65536, TRUE) && same_content(L"bs-b", data, 0), "comes back empty");
    printf("a folder:\n");
    print_stream(size = read_stream(L"bs-dir", 65536, TRUE));
    check(write_stream(L"bs-dir2", size, 65536, TRUE), "BackupWrite takes the stream");

    printf("BackupSeek:\n");
    file = open_file(L"bs-a", FALSE);
    context = NULL;
    check(BackupRead(file, stream, HEADER, &put, FALSE, FALSE, &context) && put == HEADER, "reads the header");
    check(BackupSeek(file, 1000, 0, &low, &high, &context) && low == 1000 && !high, "seeks in the data");
    check(BackupRead(file, back, 100, &put, FALSE, FALSE, &context) && put == 100 && !memcmp(back, data + 1000, 100),
          "reads from there");
    check(!BackupSeek(file, SIZE, 0, &low, &high, &context) && low == SIZE - 1100, "stops at the end of the stream");
    check(BackupRead(file, back, 100, &put, FALSE, FALSE, &context) && !put, "nothing comes after it");
    BackupRead(NULL, NULL, 0, NULL, TRUE, FALSE, &context);
    CloseHandle(file);

    printf("GetLastError after GetDriveType: ");
    SetLastError(0xdead);
    GetDriveTypeW(L"C:\\");
    check(GetLastError() == 0xdead, "unchanged");

    DeleteFileW(L"bs-a"); DeleteFileW(L"bs-b"); DeleteFileW(L"bs-empty"); RemoveDirectoryW(L"bs-dir"); RemoveDirectoryW(L"bs-dir2");
    printf("%d failed\n", failures);
    return failures != 0;
}
