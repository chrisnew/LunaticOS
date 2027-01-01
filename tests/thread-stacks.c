/* Thread stacks and sparse tables (Wine L0124): many threads at once that use their stacks
 * to the depth, a growing stack past its guard page, a stack overflow that is caught, and the
 * protections of many pages over the address space.
 *
 *   thread-stacks.exe [SECONDS]     SECONDS: stay that long at the end with 40 idle threads,
 *                                   to read the process's memory in /proc/PID/smaps
 *
 * Prints PASS when everything is right. 32-bit and 64-bit; runs on a real XP as well. */
#include <windows.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

static LONG good;
static HANDLE go;

static __attribute__((noinline)) unsigned int deep( int kb )
{
    volatile unsigned char page[4000];
    unsigned int i, sum = 0;

    for (i = 0; i < sizeof(page); i += 500) page[i] = (unsigned char)(kb + i);
    if (kb > 4) sum = deep( kb - 4 );
    for (i = 0; i < sizeof(page); i += 500)
        if (page[i] != (unsigned char)(kb + i)) return 0x80000000;
    return sum + 1;
}

static DWORD WINAPI deep_thread( void *arg )
{
    WaitForSingleObject( go, INFINITE );
    if (deep( (int)(INT_PTR)arg ) < 0x80000000) InterlockedIncrement( &good );
    return 0;
}

static DWORD WINAPI idle_thread( void *arg )
{
    (void)arg;
    Sleep( INFINITE );
    return 0;
}

static volatile LONG overflows;
static DWORD overflow_code;

static LONG CALLBACK handler( EXCEPTION_POINTERS *info )
{
    if (info->ExceptionRecord->ExceptionCode != EXCEPTION_STACK_OVERFLOW) return EXCEPTION_CONTINUE_SEARCH;
    overflow_code = info->ExceptionRecord->ExceptionCode;
    InterlockedIncrement( &overflows );
    ExitThread( 42 );
}

static __attribute__((noinline)) int endless( volatile int *p )
{
    volatile int room[256];
    room[0] = *p + 1;
    if (*p == INT_MAX) return 0;  /* never reached, for the compiler */
    return endless( room ) + room[0];
}

static DWORD WINAPI overflow_thread( void *arg )
{
    volatile int x = 0;
    (void)arg;
    return endless( &x );
}

static int check( const char *what, int ok )
{
    printf( "%s: %s\n", ok ? "ok" : "FAIL", what );
    fflush( stdout );
    return ok;
}

int main( int argc, char **argv )
{
    enum { THREADS = 60 };
    HANDLE threads[THREADS];
    int i, round, ok = 1, created = 0, right = 0;
    DWORD code = 0;

    go = CreateEventA( NULL, TRUE, FALSE, NULL );
    for (round = 0; round < 5; round++)
    {
        ResetEvent( go );
        for (i = 0; i < THREADS; i++)
        {
            threads[i] = CreateThread( NULL, 1024 * 1024, deep_thread, (void *)(INT_PTR)(i % 2 ? 900 : 200),
                                       STACK_SIZE_PARAM_IS_A_RESERVATION, NULL );
            if (threads[i]) created++;
        }
        SetEvent( go );
        for (i = 0; i < THREADS; i++) { WaitForSingleObject( threads[i], 60000 ); CloseHandle( threads[i] ); }
    }
    ok &= check( "300 threads started", created == 5 * THREADS );
    ok &= check( "each used 200 or 900 kB of its stack", good == 5 * THREADS );

    AddVectoredExceptionHandler( 1, handler );
    for (i = 0; i < 5; i++)
    {
        HANDLE thread = CreateThread( NULL, 0, overflow_thread, NULL, 0, NULL );
        WaitForSingleObject( thread, 60000 );
        GetExitCodeThread( thread, &code );
        CloseHandle( thread );
        if (code == 42) right++;
    }
    ok &= check( "a stack overflow is an exception and ends only its thread",
                 right == 5 && overflows == 5 && overflow_code == EXCEPTION_STACK_OVERFLOW );

    for (i = right = 0; i < 400; i++)
    {
        MEMORY_BASIC_INFORMATION info;
        DWORD old;
        char *p = VirtualAlloc( NULL, 0x40000, MEM_RESERVE, PAGE_NOACCESS );

        if (!p) break;
        if (VirtualAlloc( p + 0x3000, 0x2000, MEM_COMMIT, PAGE_READWRITE ) && (p[0x3000] = 1) &&
            VirtualProtect( p + 0x4000, 0x1000, PAGE_READONLY, &old ) && old == PAGE_READWRITE &&
            VirtualQuery( p + 0x4000, &info, sizeof(info) ) && info.Protect == PAGE_READONLY && info.RegionSize == 0x1000 &&
            VirtualQuery( p, &info, sizeof(info) ) && info.State == MEM_RESERVE && info.RegionSize == 0x3000 &&
            IsBadWritePtr( p + 0x4000, 1 ) && !IsBadReadPtr( p + 0x4000, 1 ))
            right++;
        if (i % 3 == 0) VirtualFree( p, 0, MEM_RELEASE );
    }
    ok &= check( "pages keep their protections in 400 areas", right == 400 );

    printf( "%s\n", ok ? "PASS" : "FAILED" );
    fflush( stdout );
    if (argc > 1)
    {
        for (i = 0; i < 40; i++) CloseHandle( CreateThread( NULL, 0, idle_thread, NULL, 0, NULL ) );
        Sleep( 1000 * atoi( argv[1] ) );
    }
    return !ok;
}
