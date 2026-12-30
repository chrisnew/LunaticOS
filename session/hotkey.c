/* A laptop's own keys (Fn and a function key) that LunaticOS acts on itself:
 * the WM (bridge-wm/wm.c, hotkeys) runs this program for one press of a key.
 *
 *   hotkey screen-off   the screen goes dark until a key or the pointer is used;
 *                       again while it is dark: it comes on
 *   hotkey touchpad     the touchpad off, or on again
 *   hotkey display      the next way of showing the picture on this computer's
 *                       screen and another monitor
 *   hotkey wlan         say whether the wireless network is on now: the kernel
 *                       has switched it (its rfkill input handler, KEY_WLAN)
 *
 * "settings touchpad" and "settings display-next" (session/settings.c) make the
 * change and say what is so now. The person at the machine hears it from a
 * balloon in the notification area, sent as a Linux program's notification
 * (session/notify.c). All keys share one, as XP shows the balloons of different
 * icons one after the other, 10 s each: the next message takes its place at
 * once. Its icon is XP's own, read from the user's XP files (.local/assets) when it shows.
 *
 * Dark is DPMS, as Power Options does it: any input ends it in the X server,
 * also the key that was pressed to light the screen again. So this program
 * stays until a second after the screen is on, and another one that finds it
 * there leaves the screen alone. Where the session has DPMS off, it is on for
 * that time only.
 *
 * bridge-wm/build.sh builds it into .local/bridge/hotkey. plans/acpi.md, task 4 */
#define _GNU_SOURCE
#include <X11/Xlib.h>
#include <X11/extensions/dpms.h>
#include <errno.h>
#include <fcntl.h>
#include <gio/gio.h>
#include "res.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <unistd.h>

static char *runtime_file(const char *action, const char *kind)
{
    char *name = g_strdup_printf("win4wine-hotkey-%s.%s", action, kind);
    char *path = g_build_filename(g_get_user_runtime_dir(), name, NULL);
    g_free(name);
    return path;
}

/* The lock of ACTION, held until this program ends; WAIT for another one's end, or give up. */
static bool take_lock(const char *action, bool wait)
{
    char *path = runtime_file(action, "lock");
    int lock = open(path, O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
    g_free(path);
    return lock < 0 || !flock(lock, LOCK_EX | (wait ? 0 : LOCK_NB));
}

/* The folder of this program, .local/bridge. */
static char *own_folder(void)
{
    char *self = g_file_read_link("/proc/self/exe", NULL), *folder = g_path_get_dirname(self ? self : ".");
    g_free(self);
    return folder;
}

/* XP's icon for ACTION as a notification's image-data, or NULL without XP's file. */
static GVariant *icon(const char *action)
{
    static const struct { const char *action, *file; guint32 number; } icons[] = {
        { "display", "cpl/desk.cpl", 100 }, { "touchpad", "settings/main.cpl", 100 }, { "wlan", "tray/netshell.dll", 1 },
    };
    cairo_surface_t *surface = NULL;
    for (size_t i = 0; i < G_N_ELEMENTS(icons); i++) {
        if (strcmp(icons[i].action, action))
            continue;
        char *folder = own_folder(), *path = g_build_filename(folder, "../assets", icons[i].file, NULL);
        Resources *file = res_open(path);
        if (file)
            surface = res_icon(file, RES_NUMBER(icons[i].number), 32);
        res_free(file);
        g_free(path);
        g_free(folder);
    }
    if (!surface)
        return NULL;
    int width = cairo_image_surface_get_width(surface), height = cairo_image_surface_get_height(surface);
    int stride = cairo_image_surface_get_stride(surface);
    const guint8 *pixels = cairo_image_surface_get_data(surface);
    guint8 *out = g_malloc((gsize)width * height * 4), *to = out;
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++, to += 4) {
            guint32 pixel;
            memcpy(&pixel, pixels + y * stride + x * 4, 4);
            guint alpha = pixel >> 24;
            for (int c = 0; c < 3; c++) /* cairo's are multiplied with alpha, a notification's are not */
                to[c] = alpha ? MIN(255, ((pixel >> (16 - 8 * c) & 0xff) * 255 + alpha / 2) / alpha) : 0;
            to[3] = alpha;
        }
    cairo_surface_destroy(surface);
    return g_variant_new("(iiibii@ay)", width, height, width * 4, TRUE, 8, 4,
                         g_variant_new_from_data(G_VARIANT_TYPE("ay"), out, (gsize)width * height * 4, TRUE, g_free, out));
}

/* A balloon with TITLE and TEXT and ACTION's icon, in place of the last one. */
static bool say(const char *action, const char *title, const char *text)
{
    char *path = runtime_file("balloon", "id"), *last = NULL;
    guint32 id = 0;
    if (g_file_get_contents(path, &last, NULL, NULL))
        id = strtoul(last, NULL, 10);
    g_free(last);
    GVariantBuilder hints;
    g_variant_builder_init(&hints, G_VARIANT_TYPE("a{sv}"));
    g_variant_builder_add(&hints, "{sv}", "transient", g_variant_new_boolean(TRUE));
    g_variant_builder_add(&hints, "{sv}", "suppress-sound", g_variant_new_boolean(TRUE));
    GVariant *image = icon(action);
    if (image)
        g_variant_builder_add(&hints, "{sv}", "image-data", image);
    GError *error = NULL;
    GDBusConnection *bus = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, &error);
    GVariant *reply = bus ? g_dbus_connection_call_sync(
        bus, "org.freedesktop.Notifications", "/org/freedesktop/Notifications", "org.freedesktop.Notifications",
        "Notify", g_variant_new("(susssasa{sv}i)", "LunaticOS", id, "", title, text, NULL, &hints, -1),
        G_VARIANT_TYPE("(u)"), G_DBUS_CALL_FLAGS_NONE, 5000, NULL, &error) : NULL;
    if (reply) {
        g_variant_get(reply, "(u)", &id);
        g_variant_unref(reply);
        char *number = g_strdup_printf("%u\n", id);
        g_file_set_contents(path, number, -1, NULL);
        g_free(number);
    } else
        fprintf(stderr, "hotkey: %s\n", error->message);
    g_clear_error(&error);
    g_free(path);
    return reply != NULL;
}

/* The word that "settings COMMAND", the program beside this one, prints. */
static char *settings(const char *command)
{
    char *folder = own_folder();
    char *program = g_build_filename(folder, "settings", NULL), *out = NULL;
    char *argv[] = { program, (char *)command, NULL };
    GError *error = NULL;
    if (!g_spawn_sync(NULL, argv, NULL, G_SPAWN_DEFAULT, NULL, NULL, &out, NULL, NULL, &error)) {
        fprintf(stderr, "hotkey: %s\n", error->message);
        g_clear_error(&error);
    }
    g_free(program);
    g_free(folder);
    return g_strstrip(out ? out : g_strdup(""));
}

static int screen_off(void)
{
    int event, error;
    CARD16 level = 0, standby = 0, suspend = 0, off = 0;
    BOOL enabled = False;
    if (!take_lock("screen-off", false))
        return 0; /* this press has lit the screen */
    Display *display = XOpenDisplay(NULL);
    if (!display || !DPMSQueryExtension(display, &event, &error) || !DPMSCapable(display)) {
        fputs("hotkey: this screen cannot be turned off\n", stderr);
        return 1;
    }
    g_usleep(300000); /* the key's release would light it again */
    DPMSInfo(display, &level, &enabled);
    if (!enabled) {
        DPMSGetTimeouts(display, &standby, &suspend, &off);
        DPMSSetTimeouts(display, 0, 0, 0);
        DPMSEnable(display);
    }
    DPMSForceLevel(display, DPMSModeOff);
    XSync(display, False);
    do {
        BOOL still = False;
        g_usleep(1000000);
        if (!DPMSInfo(display, &level, &still) || !still)
            break; /* DPMS turned off meanwhile */
    } while (level != DPMSModeOn);
    if (!enabled) {
        DPMSDisable(display);
        DPMSSetTimeouts(display, standby, suspend, off);
        XSync(display, False);
    }
    g_usleep(1000000);
    return 0;
}

static int touchpad(void)
{
    take_lock("touchpad", true);
    char *now = settings("touchpad");
    if (!strcmp(now, "off"))
        return !say("touchpad", "Touchpad turned off", "To turn it on again, press the same key.");
    if (!strcmp(now, "on"))
        return !say("touchpad", "Touchpad turned on", "The touchpad moves the pointer again.");
    fputs("hotkey: no touchpad\n", stderr);
    return 1;
}

static int display(void)
{
    static const char *const texts[][3] = {
        { "internal", "This computer's screen only", "The other monitor is off." },
        { "duplicate", "Same picture on both screens", "For one screen after the other, press the same key again." },
        { "extend", "Desktop on both screens", "You can move windows to the other monitor, on the right." },
        { "external", "Other monitor only", "This computer's screen is off. To turn it on again, press the same key." },
        { "single", "No other monitor found", "Connect a monitor or projector, turn it on and press the key again." },
        { "failed", "The screens could not be changed", "Check the monitor's cable, then press the key again." },
    };
    if (!take_lock("display", false))
        return 0; /* the last change is not finished */
    char *now = settings("display-next");
    for (size_t i = 0; i < G_N_ELEMENTS(texts); i++)
        if (!strcmp(now, texts[i][0]))
            return !say("display", texts[i][1], texts[i][2]);
    return 1;
}

static int wlan(void)
{
    const char *root = g_getenv("HOTKEY_RFKILL"); /* tests */
    GDir *folder;
    const char *name;
    int switches = 0, off = 0;
    take_lock("wlan", true);
    g_usleep(800000); /* the kernel switches on the same key */
    if (!root)
        root = "/sys/class/rfkill";
    folder = g_dir_open(root, 0, NULL);
    while (folder && (name = g_dir_read_name(folder))) {
        char *type_path = g_build_filename(root, name, "type", NULL), *type = NULL;
        char *state_path = g_build_filename(root, name, "state", NULL), *state = NULL;
        if (g_file_get_contents(type_path, &type, NULL, NULL) && g_str_has_prefix(type, "wlan") &&
            g_file_get_contents(state_path, &state, NULL, NULL)) {
            switches++;
            off += state[0] != '1';
        }
        g_free(type_path);
        g_free(state_path);
        g_free(type);
        g_free(state);
    }
    if (folder)
        g_dir_close(folder);
    if (!switches)
        return 0; /* no wireless network here */
    if (off)
        return !say("wlan", "Wireless network turned off", "To turn it on again, press the same key.");
    return !say("wlan", "Wireless network turned on", "Networks you have used before are connected by themselves.");
}

int main(int argc, char **argv)
{
    if (argc == 2 && !strcmp(argv[1], "screen-off"))
        return screen_off();
    if (argc == 2 && !strcmp(argv[1], "touchpad"))
        return touchpad();
    if (argc == 2 && !strcmp(argv[1], "display"))
        return display();
    if (argc == 2 && !strcmp(argv[1], "wlan"))
        return wlan();
    fputs("usage: hotkey screen-off|touchpad|display|wlan\n", stderr);
    return 2;
}
