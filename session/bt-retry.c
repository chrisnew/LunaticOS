/* Bind a Bluetooth controller to its driver again when it did not start.
 * Run as root.
 *
 *   win4wine-bt-retry hciN           wait for hciN to start; bind it again if it fails
 *   win4wine-bt-retry --force hciN   bind it again at once (the same by hand)
 *
 * The EeePC 1015PEM's Broadcom module (USB 13d3:3315) misses the first command
 * after a power-up now and then, at about one boot in two and after a resume:
 * "Bluetooth: hci0: command 0x1009 tx timeout". The kernel then keeps hciN
 * registered but never sets it up, so it has no address and BlueZ shows no
 * controller. Binding its USB interface to btusb again starts it every time
 * (plans/bluetooth.md, task 1).
 *
 * win4wine-bt-retry@hciN.service runs this for every controller the kernel adds
 * (a udev rule starts it; session/bluetooth-setup.c installs all three). It
 * asks the kernel about hciN (HCIGETDEVINFO) every quarter second:
 *
 * - an address: started, nothing to do;
 * - no address, and not up, not starting, not running, for 2 s in a row: the
 *   start failed, so unbind and bind its USB interface, if btusb has it;
 * - hciN gone: nothing to do;
 * - after 30 s still none of these: it gives up and does nothing.
 *
 * A bind adds the controller again, and that starts this again. So each USB
 * interface is bound again at most twice per boot (counted in
 * /run/win4wine-bt-retry/), and the count goes when the controller starts. One
 * line to stderr (the journal) says what it did.
 *
 * bridge-wm/build.sh builds it into .local/bridge/win4wine-bt-retry with only
 * the C library. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <libgen.h>
#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

/* From the kernel's include/net/bluetooth/hci_sock.h and hci.h: a stable
 * interface, written out so that no BlueZ headers are needed. */
#ifndef AF_BLUETOOTH
#define AF_BLUETOOTH 31
#endif
#define BTPROTO_HCI 1
#define HCIGETDEVINFO _IOR('H', 211, int)
enum { HCI_UP = 0, HCI_INIT = 1, HCI_RUNNING = 2 };

struct hci_dev_info {
    uint16_t dev_id;
    char name[8];
    uint8_t bdaddr[6];
    uint32_t flags;
    uint8_t type;
    uint8_t features[8];
    uint32_t pkt_type;
    uint32_t link_policy;
    uint32_t link_mode;
    uint16_t acl_mtu;
    uint16_t acl_pkts;
    uint16_t sco_mtu;
    uint16_t sco_pkts;
    uint32_t stat[10];
};

#define STATE_DIR "/run/win4wine-bt-retry"
#define MAX_BINDS 2
#define FAILED_FOR_MS 2000
#define GIVE_UP_MS 30000
#define STEP_MS 250

static const char *controller;

typedef enum { STARTED, FAILED, GONE, UNKNOWN } State;

static State state_of(int sock, int id)
{
    struct hci_dev_info info = { .dev_id = (uint16_t)id };
    if (ioctl(sock, HCIGETDEVINFO, &info) < 0)
        return errno == ENODEV ? GONE : UNKNOWN;
    static const uint8_t none[6];
    if (memcmp(info.bdaddr, none, sizeof none))
        return STARTED;
    if (info.flags & (1u << HCI_UP | 1u << HCI_INIT | 1u << HCI_RUNNING))
        return UNKNOWN;
    return FAILED;
}

/* The USB interface's name (5-1:1.0) into NAME, if btusb has it. */
static bool usb_interface(char name[NAME_MAX + 1])
{
    char link[PATH_MAX + 16], path[PATH_MAX], driver[PATH_MAX];
    snprintf(link, sizeof link, "/sys/class/bluetooth/%s/device", controller);
    if (!realpath(link, path)) {
        fprintf(stderr, "%s: no device: %s\n", controller, strerror(errno));
        return false;
    }
    snprintf(link, sizeof link, "%s/driver", path);
    ssize_t length = readlink(link, driver, sizeof driver - 1);
    if (length < 0) {
        fprintf(stderr, "%s: no driver: %s\n", controller, strerror(errno));
        return false;
    }
    driver[length] = 0;
    if (strcmp(basename(driver), "btusb")) {
        fprintf(stderr, "%s: driven by %s, not btusb: left alone\n", controller, basename(driver));
        return false;
    }
    snprintf(name, NAME_MAX + 1, "%s", basename(path));
    return true;
}

static bool write_text(const char *path, const char *text)
{
    int fd = open(path, O_WRONLY | O_CLOEXEC);
    if (fd < 0)
        return false;
    ssize_t length = (ssize_t)strlen(text), written = write(fd, text, (size_t)length);
    int saved = errno;
    close(fd);
    errno = saved;
    return written == length;
}

/* How often the interface was bound again this boot. */
static int binds(const char *interface)
{
    char path[PATH_MAX], text[16] = "";
    snprintf(path, sizeof path, STATE_DIR "/%s", interface);
    FILE *file = fopen(path, "re");
    if (!file)
        return 0;
    if (!fgets(text, sizeof text, file))
        text[0] = 0;
    fclose(file);
    return atoi(text);
}

static void count_bind(const char *interface, int count)
{
    char path[PATH_MAX], text[16];
    mkdir(STATE_DIR, 0755);
    snprintf(path, sizeof path, STATE_DIR "/%s", interface);
    snprintf(text, sizeof text, "%d\n", count);
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC | O_NOFOLLOW, 0644);
    if (fd >= 0) {
        if (write(fd, text, strlen(text)) < 0)
            fprintf(stderr, "%s: %s\n", path, strerror(errno));
        close(fd);
    }
}

static void forget_binds(void)
{
    char interface[NAME_MAX + 1], path[PATH_MAX];
    if (!usb_interface(interface))
        return;
    snprintf(path, sizeof path, STATE_DIR "/%s", interface);
    unlink(path);
}

static int bind_again(bool forced)
{
    char interface[NAME_MAX + 1];
    if (!usb_interface(interface))
        return 1;
    int count = binds(interface);
    if (!forced && count >= MAX_BINDS) {
        fprintf(stderr, "%s did not start, and %s was bound again %d times this boot already: left alone\n",
                controller, interface, count);
        return 1;
    }
    count_bind(interface, count + 1);
    if (!write_text("/sys/bus/usb/drivers/btusb/unbind", interface)) {
        fprintf(stderr, "%s: unbinding %s: %s\n", controller, interface, strerror(errno));
        return 1;
    }
    if (!write_text("/sys/bus/usb/drivers/btusb/bind", interface)) {
        fprintf(stderr, "%s: binding %s again: %s\n", controller, interface, strerror(errno));
        return 1;
    }
    fprintf(stderr, "%s %s: %s bound to btusb again (%d this boot)\n", controller,
            forced ? "by hand" : "did not start", interface, count + 1);
    return 0;
}

static void pause_ms(int ms)
{
    struct timespec step = { ms / 1000, (long)(ms % 1000) * 1000000L };
    while (nanosleep(&step, &step) && errno == EINTR)
        ;
}

int main(int argc, char **argv)
{
    bool forced = argc == 3 && !strcmp(argv[1], "--force");
    controller = argv[argc - 1];
    int id = -1, end = 0;
    if ((argc != 2 && !forced) || sscanf(controller, "hci%d%n", &id, &end) != 1 || controller[end] || id < 0 ||
        id > 0xffff) {
        fputs("usage: win4wine-bt-retry [--force] hciN\n", stderr);
        return 2;
    }
    if (forced)
        return bind_again(true);

    int sock = socket(AF_BLUETOOTH, SOCK_RAW | SOCK_CLOEXEC, BTPROTO_HCI);
    if (sock < 0) {
        fprintf(stderr, "%s: no Bluetooth socket: %s\n", controller, strerror(errno));
        return 1;
    }
    int failed_ms = 0;
    for (int waited = 0; waited < GIVE_UP_MS; waited += STEP_MS) {
        switch (state_of(sock, id)) {
        case STARTED:
            close(sock);
            forget_binds();
            fprintf(stderr, "%s started\n", controller);
            return 0;
        case GONE:
            close(sock);
            fprintf(stderr, "%s is gone\n", controller);
            return 0;
        case FAILED:
            failed_ms += STEP_MS;
            if (failed_ms >= FAILED_FOR_MS) {
                close(sock);
                return bind_again(false);
            }
            break;
        case UNKNOWN:
            failed_ms = 0;
            break;
        }
        pause_ms(STEP_MS);
    }
    close(sock);
    fprintf(stderr, "%s neither started nor failed in %d s: left alone\n", controller, GIVE_UP_MS / 1000);
    return 0;
}
