/* IPX through Winsock (plans/ipx.md). It needs the kernel module and a bound network card on Linux.
 *
 *   ipx-test.exe info                       what Winsock says about IPX
 *   ipx-test.exe answer SOCKET SECONDS      answer every packet for that time; fails if none came
 *   ipx-test.exe ask SOCKET [NODE]          send to NODE (12 hex digits; without it a broadcast) and
 *                                           wait 2 s for an answer; fails without one
 *
 * SOCKET is hexadecimal. Exit code 1 and the failing call with its Winsock error on a failure. */
#include <winsock2.h>
#include <wsipx.h>
#include <wsnwlink.h>
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fail(const char *what)
{
    printf("FAIL %s: error %d\n", what, WSAGetLastError());
    return 1;
}

static void show(const char *what, const SOCKADDR_IPX *a)
{
    const unsigned char *n = (const unsigned char *)a->sa_nodenum, *w = (const unsigned char *)a->sa_netnum;
    printf("%s %02X%02X%02X%02X:%02X%02X%02X%02X%02X%02X:%04X\n", what, w[0], w[1], w[2], w[3],
           n[0], n[1], n[2], n[3], n[4], n[5], ntohs(a->sa_socket));
    fflush(stdout);
}

static int info(SOCKET s)
{
    static char buffer[16384];
    WSAPROTOCOL_INFOA *p = (WSAPROTOCOL_INFOA *)buffer;
    DWORD size = sizeof(buffer);
    int adapters = 0, len = sizeof(adapters), count = WSAEnumProtocolsA(NULL, p, &size);
    IPX_ADDRESS_DATA data;

    if (count == SOCKET_ERROR) return fail("WSAEnumProtocols");
    for (int i = 0; i < count; i++)
        if (p[i].iAddressFamily == AF_IPX)
            printf("protocol %d type %d: %s\n", p[i].iProtocol, p[i].iSocketType, p[i].szProtocol);
    if (getsockopt(s, NSPROTO_IPX, IPX_MAX_ADAPTER_NUM, (char *)&adapters, &len)) return fail("IPX_MAX_ADAPTER_NUM");
    printf("adapters %d\n", adapters);
    memset(&data, 0, sizeof(data));
    len = sizeof(data);
    if (getsockopt(s, NSPROTO_IPX, IPX_ADDRESS, (char *)&data, &len)) return fail("IPX_ADDRESS");
    printf("adapter 0: network %02X%02X%02X%02X node %02X%02X%02X%02X%02X%02X largest packet %lu\n",
           data.netnum[0], data.netnum[1], data.netnum[2], data.netnum[3], data.nodenum[0], data.nodenum[1],
           data.nodenum[2], data.nodenum[3], data.nodenum[4], data.nodenum[5], (unsigned long)data.maxpkt);
    return 0;
}

int main(int argc, char **argv)
{
    int answer = argc == 4 && !strcmp(argv[1], "answer"), ask = argc >= 3 && !strcmp(argv[1], "ask");
    int only_info = argc == 2 && !strcmp(argv[1], "info"), len, got = 0, type = 0, wanted = 4;
    SOCKADDR_IPX a, from;
    BOOL on = TRUE;
    char data[600];
    WSADATA wsa;
    SOCKET s;

    if (!answer && !ask && !only_info) {
        printf("usage: ipx-test info | answer SOCKET SECONDS | ask SOCKET [NODE]\n");
        return 2;
    }
    if (WSAStartup(MAKEWORD(1, 1), &wsa)) return fail("WSAStartup");
    s = socket(AF_IPX, SOCK_DGRAM, NSPROTO_IPX);
    if (s == INVALID_SOCKET) return fail("socket");
    if (setsockopt(s, SOL_SOCKET, SO_BROADCAST, (char *)&on, sizeof(on))) return fail("SO_BROADCAST");
    if (setsockopt(s, NSPROTO_IPX, IPX_PTYPE, (char *)&wanted, sizeof(wanted))) return fail("setting IPX_PTYPE");
    len = sizeof(type);
    if (getsockopt(s, NSPROTO_IPX, IPX_PTYPE, (char *)&type, &len)) return fail("reading IPX_PTYPE");
    if (type != wanted) { printf("FAIL IPX_PTYPE: %d instead of %d\n", type, wanted); return 1; }

    memset(&a, 0, sizeof(a));
    a.sa_family = AF_IPX;
    if (answer) a.sa_socket = htons(strtoul(argv[2], NULL, 16));
    if (bind(s, (struct sockaddr *)&a, sizeof(a))) return fail("bind");
    len = sizeof(a);
    if (getsockname(s, (struct sockaddr *)&a, &len)) return fail("getsockname");
    show("bound to", &a);
    if (only_info) return info(s);

    if (ask) {
        a.sa_socket = htons(strtoul(argv[2], NULL, 16));
        memset(a.sa_netnum, 0, sizeof(a.sa_netnum));
        memset(a.sa_nodenum, 0xff, sizeof(a.sa_nodenum));
        for (int i = 0; argc > 3 && i < 6; i++) {
            unsigned v;
            if (sscanf(argv[3] + 2 * i, "%2x", &v) != 1) return 2;
            a.sa_nodenum[i] = (char)v;
        }
        if (sendto(s, "ask", 4, 0, (struct sockaddr *)&a, sizeof(a)) != 4) return fail("sendto");
        show("sent to", &a);
    }
    for (DWORD start = GetTickCount(), time = answer ? strtoul(argv[3], NULL, 10) * 1000 : 2000;
         GetTickCount() - start < time;) {
        struct timeval wait = {0, 250000};
        fd_set set;
        FD_ZERO(&set);
        FD_SET(s, &set);
        if (select(0, &set, NULL, NULL, &wait) <= 0) continue;
        len = sizeof(from);
        memset(&from, 0, sizeof(from));
        if (recvfrom(s, data, sizeof(data), 0, (struct sockaddr *)&from, &len) < 0) return fail("recvfrom");
        show(answer ? "asked by" : "answer from", &from);
        got++;
        if (ask) return 0;
        if (sendto(s, "answer", 7, 0, (struct sockaddr *)&from, len) != 7) return fail("sendto");
    }
    printf("%d packets\n", got);
    return !got;
}
