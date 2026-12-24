/* DirectPlay sessions, as games of the 1990s make them (plans/ipx.md).
 *
 *   directplay-test.exe list                     the connections DirectPlay offers
 *   directplay-test.exe host tcp|ipx SECONDS     create a session and answer its players;
 *                                                fails if nobody came
 *   directplay-test.exe join tcp|ipx             find that session on the network, join it, and
 *                                                wait for an answer
 *
 * Exit code 1 and the failing call with its HRESULT on a failure. TCP/IP looks for sessions with a
 * broadcast, as a game does when its address field is left empty. */
#define INITGUID
#define COBJMACROS
#include <windows.h>
#include <objbase.h>
#include <dplay.h>
#include <dplobby.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

DEFINE_GUID(APPLICATION, 0x4c554e41, 0x5449, 0x434f, 0x53, 0x2d, 0x49, 0x50, 0x58, 0x2d, 0x31, 0x31);

static char connection[1024];
static GUID found;
static int sessions;

static int fail(const char *what, HRESULT hr)
{
    printf("FAIL %s: %08lx\n", what, (unsigned long)hr);
    return 1;
}

static BOOL CALLBACK on_connection(LPCGUID guid, LPVOID data, DWORD size, LPCDPNAME name, DWORD flags, LPVOID context)
{
    const GUID *wanted = context;
    (void)flags;
    if (!wanted) printf("connection: %s\n", name->lpszShortNameA);
    else if (IsEqualGUID(guid, wanted) && size <= sizeof(connection)) {
        memcpy(connection, data, size);
        return FALSE;
    }
    return TRUE;
}

static BOOL CALLBACK on_session(LPCDPSESSIONDESC2 desc, LPDWORD timeout, DWORD flags, LPVOID context)
{
    (void)timeout; (void)context;
    if (flags & DPESC_TIMEDOUT) return FALSE;
    printf("session: %s, %lu of %lu players\n", desc->lpszSessionNameA, desc->dwCurrentPlayers, desc->dwMaxPlayers);
    found = desc->guidInstance;
    sessions++;
    return TRUE;
}

/* An empty address, so that DirectPlay does not ask for one in a dialog. */
static HRESULT tcp_address(void)
{
    DPCOMPOUNDADDRESSELEMENT parts[2] = {
        {DPAID_ServiceProvider, sizeof(GUID), (void *)&DPSPGUID_TCPIP}, {DPAID_INet, 1, (void *)""}};
    IDirectPlayLobby3 *lobby;
    DWORD size = sizeof(connection);
    HRESULT hr = CoCreateInstance(&CLSID_DirectPlayLobby, NULL, CLSCTX_INPROC_SERVER, &IID_IDirectPlayLobby3A, (void **)&lobby);
    if (FAILED(hr)) return hr;
    hr = IDirectPlayLobby_CreateCompoundAddress(lobby, parts, 2, connection, &size);
    IDirectPlayLobby_Release(lobby);
    return hr;
}

int main(int argc, char **argv)
{
    int list = argc == 2 && !strcmp(argv[1], "list"), host = argc == 4 && !strcmp(argv[1], "host");
    int join = argc == 3 && !strcmp(argv[1], "join"), tcp, got = 0;
    DPSESSIONDESC2 desc = {.dwSize = sizeof(desc), .guidApplication = APPLICATION, .dwMaxPlayers = 8};
    DPNAME name = {.dwSize = sizeof(name)};
    IDirectPlay4 *dp;
    DPID me;
    HRESULT hr;

    if (!list && !host && !join) {
        printf("usage: directplay-test list | host tcp|ipx SECONDS | join tcp|ipx\n");
        return 2;
    }
    setvbuf(stdout, NULL, _IONBF, 0);
    CoInitialize(NULL);
    hr = CoCreateInstance(&CLSID_DirectPlay, NULL, CLSCTX_INPROC_SERVER, &IID_IDirectPlay4A, (void **)&dp);
    if (FAILED(hr)) return fail("CoCreateInstance", hr);
    if (list) {
        hr = IDirectPlayX_EnumConnections(dp, NULL, on_connection, NULL, 0);
        return FAILED(hr) ? fail("EnumConnections", hr) : 0;
    }
    tcp = !strcmp(argv[2], "tcp");
    if (tcp) hr = tcp_address();
    else hr = IDirectPlayX_EnumConnections(dp, NULL, on_connection, (void *)&DPSPGUID_IPX, 0);
    if (FAILED(hr)) return fail("the connection's address", hr);
    hr = IDirectPlayX_InitializeConnection(dp, connection, 0);
    if (FAILED(hr)) return fail("InitializeConnection", hr);

    if (host) {
        desc.dwFlags = DPSESSION_KEEPALIVE | DPSESSION_DIRECTPLAYPROTOCOL;
        desc.lpszSessionNameA = (char *)"LunaticOS";
        hr = IDirectPlayX_Open(dp, &desc, DPOPEN_CREATE);
        if (FAILED(hr)) return fail("Open (create)", hr);
        printf("hosting\n");
    } else {
        for (int i = 0; i < 5 && !sessions; i++) {
            hr = IDirectPlayX_EnumSessions(dp, &desc, 0, on_session, NULL, DPENUMSESSIONS_AVAILABLE);
            if (FAILED(hr)) return fail("EnumSessions", hr);
        }
        if (!sessions) { printf("FAIL no session found\n"); return 1; }
        desc.guidInstance = found;
        hr = IDirectPlayX_Open(dp, &desc, DPOPEN_JOIN);
        if (FAILED(hr)) return fail("Open (join)", hr);
        printf("joined\n");
    }
    name.lpszShortNameA = (char *)(host ? "host" : "guest");
    hr = IDirectPlayX_CreatePlayer(dp, &me, &name, NULL, NULL, 0, host ? DPPLAYER_SERVERPLAYER : 0);
    if (hr == DPERR_INVALIDFLAGS || hr == DPERR_INVALIDPARAMS || hr == DPERR_CANTCREATEPLAYER)
        hr = IDirectPlayX_CreatePlayer(dp, &me, &name, NULL, NULL, 0, 0);
    if (FAILED(hr)) return fail("CreatePlayer", hr);
    if (join) {
        hr = IDirectPlayX_Send(dp, me, DPID_ALLPLAYERS, DPSEND_GUARANTEED, (void *)"ask", 4);
        if (FAILED(hr)) return fail("Send", hr);
    }
    for (DWORD start = GetTickCount(), time = host ? strtoul(argv[3], NULL, 10) * 1000 : 8000; GetTickCount() - start < time;) {
        char data[2048];
        DWORD size = sizeof(data);
        DPID from, to = me;
        MSG msg;
        while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&msg);
        hr = IDirectPlayX_Receive(dp, &from, &to, DPRECEIVE_ALL, data, &size);
        if (hr == DPERR_NOMESSAGES) { Sleep(20); continue; }
        if (FAILED(hr)) return fail("Receive", hr);
        if (from == DPID_SYSMSG) { printf("system message %lu\n", ((DPMSG_GENERIC *)data)->dwType); continue; }
        printf("got \"%s\"\n", data);
        got++;
        if (join) break;
        hr = IDirectPlayX_Send(dp, me, from, DPSEND_GUARANTEED, (void *)"answer", 7);
        if (FAILED(hr)) return fail("Send", hr);
    }
    IDirectPlayX_Close(dp);
    IDirectPlayX_Release(dp);
    printf("%d messages\n", got);
    return !got;
}
