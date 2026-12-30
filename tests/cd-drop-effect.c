/* What a plain drag onto a folder does, as XP's shell asks it: DefaultDropEffect in the folder's desktop.ini.
 * The folder where files wait for the CD answers 1 (copy) although it has no such file (Wine L0102); every
 * other folder answers nothing, so that dragging within a drive still moves. A real file's value counts.
 *
 *   i686-w64-mingw32-gcc -municode -O2 -o cd-drop-effect.exe tests/cd-drop-effect.c   (and x86_64-…)
 *
 * On a real XP the first two lines show 0 (default), unless XP has such a file there. */
#include <windows.h>
#include <stdio.h>

static int failed;

static void check( const WCHAR *what, const WCHAR *file, const WCHAR *entry, UINT expected )
{
    UINT value = GetPrivateProfileIntW( L".ShellClassInfo", entry, 0, file );
    WCHAR text[16];
    DWORD len = GetPrivateProfileStringW( L".ShellClassInfo", entry, L"", text, 16, file );
    BOOL ok = value == expected && (expected ? len == 1 && text[0] == '0' + expected : !len);

    if (!ok) failed = 1;
    printf( "%s %ls: %u \"%ls\"\n", ok ? "ok  " : "FAIL", what, value, text );
}

int wmain(void)
{
    WCHAR local[MAX_PATH], temp[MAX_PATH], burn[MAX_PATH], file[MAX_PATH], dir[MAX_PATH];

    GetTempPathW( MAX_PATH, temp );
    GetEnvironmentVariableW( L"USERPROFILE", local, MAX_PATH );
    swprintf( burn, MAX_PATH, L"%ls\\Local Settings\\Application Data\\Microsoft\\CD Burning", local );

    swprintf( file, MAX_PATH, L"%ls\\desktop.ini", burn );
    check( L"the waiting folder", file, L"DefaultDropEffect", 1 );
    if (GetFileAttributesW( file ) != INVALID_FILE_ATTRIBUTES) { printf( "FAIL a desktop.ini is there\n" ); failed = 1; }
    swprintf( file, MAX_PATH, L"%ls\\Garden 2004\\desktop.ini", burn );
    check( L"a folder in it", file, L"DefaultDropEffect", 1 );
    swprintf( file, MAX_PATH, L"%ls\\desktop.ini", burn );
    check( L"another entry", file, L"ConfirmFileOp", 0 );
    swprintf( file, MAX_PATH, L"%ls\\other.ini", burn );
    check( L"another file there", file, L"DefaultDropEffect", 0 );
    swprintf( file, MAX_PATH, L"%ls\\desktop.ini", temp );
    check( L"another folder", file, L"DefaultDropEffect", 0 );

    /* a value in a real file wins; made beside the real folder, not in it */
    swprintf( dir, MAX_PATH, L"%lsw4w-drop", temp ); CreateDirectoryW( dir, NULL );
    swprintf( file, MAX_PATH, L"%ls\\Microsoft", dir ); CreateDirectoryW( file, NULL );
    swprintf( file, MAX_PATH, L"%ls\\Microsoft\\CD Burning", dir ); CreateDirectoryW( file, NULL );
    swprintf( file, MAX_PATH, L"%ls\\Microsoft\\CD Burning\\desktop.ini", dir );
    WritePrivateProfileStringW( L".ShellClassInfo", L"DefaultDropEffect", L"2", file );
    check( L"a file that says 2", file, L"DefaultDropEffect", 2 );
    DeleteFileW( file );
    swprintf( file, MAX_PATH, L"%ls\\Microsoft\\CD Burning", dir ); RemoveDirectoryW( file );
    swprintf( file, MAX_PATH, L"%ls\\Microsoft", dir ); RemoveDirectoryW( file ); RemoveDirectoryW( dir );

    puts( failed ? "FAIL" : "PASS" );
    return failed;
}
