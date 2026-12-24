/* IPX bound to the wired network card, for as long as it runs. Run as root
 * (win4wine-ipx.service, which session/ipx-setup.c installs).
 *
 *   win4wine-ipx-bind FRAME [DEVICE]
 *
 * FRAME is 802.2, 802.3, EtherII or SNAP: the same as on the other computers.
 * It takes one card, because the module has one primary network, and a game
 * that names no network (they do not) uses only that: the wired card that has a
 * cable. With DEVICE it takes only that one, which may then be a virtual one too
 * (a layer 2 VPN's tap0).
 *
 * The kernel module drops a card's binding when the card goes down (a resume,
 * NetworkManager), so this waits for the kernel's word on every change of a
 * card and binds it again; it never polls. It needs no IP address: a
 * switch without a router is enough. The module is loaded by the first IPX
 * socket. Without the module it says so and ends with 0: nothing depends on it.
 * plans/ipx.md; bridge-wm/build.sh builds it. */
#define _GNU_SOURCE
#include <errno.h>
#include <linux/netlink.h>
#include <linux/rtnetlink.h>
#include <net/if.h>
#include <netipx/ipx.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

static const struct {
    const char *name;
    int type;
} frames[] = { { "802.2", IPX_FRAME_8022 },
               { "802.3", IPX_FRAME_8023 },
               { "EtherII", IPX_FRAME_ETHERII },
               { "SNAP", IPX_FRAME_SNAP } };

static volatile sig_atomic_t ending;

static void on_end(int signal)
{
    (void)signal;
    ending = 1;
}

static bool in_sysfs(const char *card, const char *name)
{
    char path[sizeof("/sys/class/net//phy80211") + IF_NAMESIZE + 16];
    snprintf(path, sizeof(path), "/sys/class/net/%s/%s", card, name);
    return !access(path, F_OK);
}

static bool is_ethernet(const char *card)
{
    char path[sizeof("/sys/class/net//type") + IF_NAMESIZE];
    int type = 0;
    snprintf(path, sizeof(path), "/sys/class/net/%s/type", card);
    FILE *file = fopen(path, "re");
    if (!file)
        return false;
    if (fscanf(file, "%d", &type) != 1)
        type = 0;
    fclose(file);
    return type == 1;
}

/* An IPX request about a card's binding: SIOCGIFADDR, or SIOCSIFADDR with an action. */
static int request(int ipx, unsigned long code, const char *card, int type, int action)
{
    struct ifreq data = { 0 };
    struct sockaddr_ipx *address = (struct sockaddr_ipx *)&data.ifr_addr;
    snprintf(data.ifr_name, sizeof(data.ifr_name), "%s", card);
    address->sipx_family = AF_IPX;
    address->sipx_type = type;
    address->sipx_action = action;
    if (action == IPX_CRTITF)
        address->sipx_special = IPX_PRIMARY;
    return ioctl(ipx, code, &data) ? errno : 0;
}

/* No binding of any card and frame type: at the start those of an earlier run,
 * perhaps with another choice, and at the end this one's. */
static void unbind_all(int ipx)
{
    struct if_nameindex *cards = if_nameindex();
    for (struct if_nameindex *c = cards; c && c->if_index; c++)
        for (size_t i = 0; i < sizeof(frames) / sizeof(*frames); i++)
            if (!request(ipx, SIOCGIFADDR, c->if_name, frames[i].type, 0))
                request(ipx, SIOCSIFADDR, c->if_name, frames[i].type, IPX_DLTITF);
    if (cards)
        if_freenameindex(cards);
}

/* The card that has IPX keeps it while it has a cable, or while no other has
 * one. Never binds a card that is bound: the module would lose count of it. */
static void bind_card(int ip, int ipx, const char *only, int type, const char *frame)
{
    static char said[IF_NAMESIZE + 64];
    char bound[IF_NAMESIZE] = "", best[IF_NAMESIZE] = "", text[sizeof(said)];
    bool bound_cable = false, best_cable = false;
    struct if_nameindex *cards = if_nameindex();
    if (!cards)
        return;
    for (struct if_nameindex *c = cards; c->if_index; c++) {
        struct ifreq flags = { 0 };
        if (only ? strcmp(c->if_name, only) != 0
                 : !in_sysfs(c->if_name, "device") || in_sysfs(c->if_name, "wireless") || in_sysfs(c->if_name, "phy80211"))
            continue;
        snprintf(flags.ifr_name, sizeof(flags.ifr_name), "%s", c->if_name);
        if (!is_ethernet(c->if_name) || ioctl(ip, SIOCGIFFLAGS, &flags) || !(flags.ifr_flags & IFF_UP))
            continue;
        bool cable = flags.ifr_flags & IFF_RUNNING;
        if (!request(ipx, SIOCGIFADDR, c->if_name, type, 0)) {
            snprintf(bound, sizeof(bound), "%s", c->if_name);
            bound_cable = cable;
        } else if (!best[0] || (cable && !best_cable)) {
            snprintf(best, sizeof(best), "%s", c->if_name);
            best_cable = cable;
        }
    }
    if_freenameindex(cards);
    int error = 0;
    if (best[0] && (!bound[0] || (!bound_cable && best_cable))) {
        if (bound[0])
            request(ipx, SIOCSIFADDR, bound, type, IPX_DLTITF);
        error = request(ipx, SIOCSIFADDR, best, type, IPX_CRTITF);
        snprintf(bound, sizeof(bound), "%s", best);
    }
    /* Each change is said once. */
    if (error)
        snprintf(text, sizeof(text), "No IPX on %s: %.40s", bound, strerror(error));
    else if (bound[0])
        snprintf(text, sizeof(text), "IPX on %s, frame type %s", bound, frame);
    else
        snprintf(text, sizeof(text), "No wired network card is up");
    if (strcmp(text, said)) {
        strcpy(said, text);
        puts(text);
        fflush(stdout);
    }
}

int main(int argc, char **argv)
{
    int type = -1;
    for (size_t i = 0; argc > 1 && i < sizeof(frames) / sizeof(*frames); i++)
        if (!strcmp(argv[1], frames[i].name))
            type = frames[i].type;
    if (argc < 2 || argc > 3 || type < 0 || (argc == 3 && (!argv[2][0] || strlen(argv[2]) >= IF_NAMESIZE))) {
        fputs("usage: win4wine-ipx-bind 802.2|802.3|EtherII|SNAP [DEVICE]\n", stderr);
        return 2;
    }
    int ipx = socket(AF_IPX, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    if (ipx < 0) {
        if (errno == EAFNOSUPPORT) {
            puts("This kernel has no IPX module (dkms status lunaticos-ipx)");
            return 0;
        }
        perror("IPX socket");
        return 1;
    }
    /* The module does not answer for a card without IPX, so its flags are asked for with an IP socket. */
    int ip = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    if (ip < 0) {
        perror("IP socket");
        return 1;
    }
    /* Listen first, look then, so that no change falls between the two. */
    int changes = socket(AF_NETLINK, SOCK_RAW | SOCK_CLOEXEC, NETLINK_ROUTE);
    struct sockaddr_nl groups = { .nl_family = AF_NETLINK, .nl_groups = RTMGRP_LINK };
    if (changes < 0 || bind(changes, (struct sockaddr *)&groups, sizeof(groups))) {
        perror("netlink");
        return 1;
    }
    /* A signal to end comes only while waiting (ppoll). */
    struct sigaction action = { .sa_handler = on_end };
    sigset_t ends, before;
    sigemptyset(&ends);
    sigaddset(&ends, SIGTERM);
    sigaddset(&ends, SIGINT);
    sigprocmask(SIG_BLOCK, &ends, &before);
    sigaction(SIGTERM, &action, NULL);
    sigaction(SIGINT, &action, NULL);
    unbind_all(ipx);
    for (;;) {
        char data[16384];
        struct pollfd wait = { .fd = changes, .events = POLLIN };
        bind_card(ip, ipx, argc == 3 ? argv[2] : NULL, type, argv[1]);
        if (ppoll(&wait, 1, NULL, &before) < 0 && errno != EINTR) {
            perror("ppoll");
            return 1;
        }
        if (ending)
            break;
        /* One look answers all changes that wait; ENOBUFS means that some were lost, so look too. */
        while (recv(changes, data, sizeof(data), MSG_DONTWAIT) > 0 || errno == ENOBUFS) {}
        if (errno != EAGAIN && errno != EINTR) {
            perror("netlink");
            return 1;
        }
    }
    unbind_all(ipx);
    return 0;
}
