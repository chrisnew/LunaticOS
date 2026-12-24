/* IPX packets between two Linux machines, without Wine (plans/ipx.md).
 *
 *   ipx-packets answer SOCKET SECONDS         answer every packet for that time; exit 1 if none came
 *   ipx-packets ask SOCKET NETWORK [NODE]     send to NODE (12 hex digits; without it a broadcast)
 *                                             and wait 2 s for an answer; exit 1 without one
 *
 * SOCKET and NETWORK are hexadecimal. Build: cc -Wall -o ipx-packets tests/ipx-packets.c */
#include <arpa/inet.h>
#include <netipx/ipx.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

static void show(const char *what, const struct sockaddr_ipx *a)
{
    const unsigned char *n = a->sipx_node;
    printf("%s %08X:%02X%02X%02X%02X%02X%02X:%04X type %u\n", what, ntohl(a->sipx_network),
           n[0], n[1], n[2], n[3], n[4], n[5], ntohs(a->sipx_port), a->sipx_type);
    fflush(stdout);
}

static int fail(const char *what)
{
    perror(what);
    return 1;
}

int main(int argc, char **argv)
{
    int answer = argc == 4 && !strcmp(argv[1], "answer"), one = 1, got = 0;
    struct sockaddr_ipx a = {.sipx_family = AF_IPX, .sipx_type = 4}, from;
    socklen_t len = sizeof(a);
    char data[600];

    if (!answer && !(argc >= 4 && !strcmp(argv[1], "ask"))) {
        fprintf(stderr, "usage: ipx-packets answer SOCKET SECONDS | ask SOCKET NETWORK [NODE]\n");
        return 2;
    }
    int fd = socket(AF_IPX, SOCK_DGRAM, 0);
    if (fd < 0) return fail("socket");
    if (setsockopt(fd, SOL_SOCKET, SO_BROADCAST, &one, sizeof(one))) return fail("SO_BROADCAST");
    if (answer) a.sipx_port = htons(strtoul(argv[2], NULL, 16));
    if (bind(fd, (struct sockaddr *)&a, sizeof(a))) return fail("bind");
    if (getsockname(fd, (struct sockaddr *)&a, &len)) return fail("getsockname");
    show("bound to", &a);

    if (!answer) {
        a.sipx_port = htons(strtoul(argv[2], NULL, 16));
        a.sipx_network = htonl(strtoul(argv[3], NULL, 16));
        a.sipx_type = 4;
        memset(a.sipx_node, 0xff, 6);
        if (argc > 4)
            for (int i = 0; i < 6; i++) {
                unsigned v;
                if (sscanf(argv[4] + 2 * i, "%2x", &v) != 1) return 2;
                a.sipx_node[i] = v;
            }
        if (sendto(fd, "ask", 4, 0, (struct sockaddr *)&a, sizeof(a)) != 4) return fail("sendto");
        show("sent to", &a);
    }
    time_t end = time(NULL) + (answer ? atoi(argv[3]) : 2);
    struct pollfd p = {.fd = fd, .events = POLLIN};
    while (time(NULL) <= end) {
        if (poll(&p, 1, 250) <= 0) continue;
        len = sizeof(from);
        ssize_t n = recvfrom(fd, data, sizeof(data), 0, (struct sockaddr *)&from, &len);
        if (n < 0) return fail("recvfrom");
        show(answer ? "asked by" : "answer from", &from);
        got++;
        if (!answer) return 0;
        from.sipx_type = 4;
        if (sendto(fd, "answer", 7, 0, (struct sockaddr *)&from, sizeof(from)) != 7) return fail("sendto");
    }
    printf("%d packets\n", got);
    return !got;
}
