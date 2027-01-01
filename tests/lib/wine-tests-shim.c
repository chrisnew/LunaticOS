/* What Wine's own tests take from winecrt0, which MinGW's C library does not have
 * (tests/wine-tests.sh). */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <windef.h>
#include <winbase.h>
#include <wingdi.h>
/* A test that only asks for its DLL's functions by name does not import it (urlmon:protocol). */
static void __attribute__((constructor)) load_tested_dll(void) { LoadLibraryA( TESTED_DLL ); }
const char * __cdecl __wine_dbg_strdup( const char *str )
{
    static char *list[64]; static LONG pos; unsigned int i = InterlockedIncrement( &pos ) % 64;
    char *new = HeapAlloc( GetProcessHeap(), 0, strlen( str ) + 1 );
    strcpy( new, str );
    HeapFree( GetProcessHeap(), 0, InterlockedExchangePointer( (void **)&list[i], new ));
    return new;
}
const char * __cdecl debugstr_wn( const WCHAR *s, int n )
{
    char b[330], *p = b; int i;
    if (!s) return "(null)";
    if (n == -1) n = 50;
    *p++ = 'L'; *p++ = '"';
    for (i = 0; i < n && i < 50 && s[i]; i++) p += sprintf( p, s[i] >= 32 && s[i] < 127 ? "%c" : "\\%04x", s[i] );
    strcpy( p, "\"" );
    return __wine_dbg_strdup( b );
}
const char * __cdecl debugstr_a( const char *s )
{
    char b[330]; if (!s) return "(null)";
    snprintf( b, sizeof(b), "\"%.300s\"", s ); return __wine_dbg_strdup( b );
}
const char * __cdecl debugstr_w( const WCHAR *s ) { return debugstr_wn( s, -1 ); }
const char * __cdecl debugstr_guid( const GUID *g )
{
    char b[40]; if (!g) return "(null)";
    sprintf( b, "{%08lx-%04x-%04x-%02x%02x}", (long)g->Data1, g->Data2, g->Data3, g->Data4[0], g->Data4[1] );
    return __wine_dbg_strdup( b );
}
#ifndef TEST_msg
void dump_region( HRGN rgn ) { }
#endif
const char * __cdecl debugstr_an( const char *s, int n )
{
    char b[330]; if (!s) return "(null)";
    snprintf( b, sizeof(b), "\"%.*s\"", n < 0 || n > 300 ? 300 : n, s ); return __wine_dbg_strdup( b );
}
