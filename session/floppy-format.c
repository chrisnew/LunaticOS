/* Format a floppy disk with UDisks2, for XP's Format dialog.
 *
 *   floppy-format REQUEST
 *
 * fmifs.dll (xp-explorer/helpers/fmifs.c), which XP's shell32 formats disks
 * through, runs it from C:\xp\bin with a request (session/request.h):
 *
 *   op=query    device=/dev/sdb
 *       answers the disk's size in sectors of 512 bytes
 *   op=format   device=/dev/sdb  label=TEXT  full=0 or 1  progress=FILE
 *       answers the disk's size and free space in KB; meanwhile FILE gets the
 *       percentage done, and FILE.stop, made by the DLL, cancels
 *
 * It erases a disk, so it does not trust the caller's idea of the drive. The
 * device must be a whole device of a removable drive that UDisks2 calls a floppy
 * drive, not a system device, and the kernel must say that what is in it holds
 * no more than 2.88 MB, the largest floppy disk. Sticks, hard disks, disk images
 * and folders are refused whatever the drive letter is.
 *
 * UDisks2 writes the file system (mkfs.fat, the Debian package dosfstools). It
 * opens the device for itself alone, so a disk a program still uses is not
 * formatted, nor one put in while the kernel still has the last one's files.
 *
 * For tests, WIN4WINE_SYS_BLOCK stands for /sys/block.
 * bridge-wm/build.sh builds it into .local/bridge/floppy-format. */
#define _GNU_SOURCE
#include "request.h"

#include <gio/gio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/statvfs.h>
#include <unistd.h>

#define UDISKS "org.freedesktop.UDisks2"
#define ROOT "/org/freedesktop/UDisks2"
#define BLOCK UDISKS ".Block"
#define DRIVE UDISKS ".Drive"
#define FILESYSTEM UDISKS ".Filesystem"
#define JOB UDISKS ".Job"

/* 2.88 MB, in sectors of 512 bytes. */
#define LARGEST 5760
#define LABEL_CHARS 11

/* Windows error codes: what fmifs.dll tells XP's dialog apart by. */
#define ERROR_ACCESS_DENIED 5
#define ERROR_WRITE_PROTECT 19
#define ERROR_NOT_READY 21
#define ERROR_GEN_FAILURE 31
#define ERROR_DRIVE_LOCKED 108
#define ERROR_LABEL_TOO_LONG 154
#define ERROR_CANCELLED 1223

static GDBusObjectManager *manager;

static GVariant *property(const char *path, const char *interface, const char *name, const char *type)
{
    GDBusInterface *proxy = g_dbus_object_manager_get_interface(manager, path, interface);
    GVariant *value = proxy ? g_dbus_proxy_get_cached_property(G_DBUS_PROXY(proxy), name) : NULL;

    if (proxy)
        g_object_unref(proxy);
    if (value && !g_variant_is_of_type(value, G_VARIANT_TYPE(type))) {
        g_variant_unref(value);
        value = NULL;
    }
    return value;
}

/* A flag; UNKNOWN when UDisks2 does not say. */
static bool flag(const char *path, const char *interface, const char *name, bool unknown)
{
    GVariant *value = property(path, interface, name, "b");
    bool out = value ? g_variant_get_boolean(value) : unknown;

    if (value)
        g_variant_unref(value);
    return out;
}

static bool floppy_drive(const char *drive)
{
    GVariant *value = property(drive, DRIVE, "MediaCompatibility", "as");
    bool out = false;

    if (value) {
        const char **media = g_variant_get_strv(value, NULL);
        out = g_strv_contains(media, "floppy");
        g_free(media);
        g_variant_unref(value);
    }
    return out;
}

/* What the kernel says of the block device NAME. */
static char *in_sys(const char *name, const char *what)
{
    const char *base = g_getenv("WIN4WINE_SYS_BLOCK");

    return g_strdup_printf("%s/%s/%s", base ? base : "/sys/block", name, what);
}

static bool connect_udisks(Refusal *why)
{
    GError *error = NULL;

    manager = g_dbus_object_manager_client_new_for_bus_sync(G_BUS_TYPE_SYSTEM, G_DBUS_OBJECT_MANAGER_CLIENT_FLAGS_NONE,
                                                            UDISKS, ROOT, NULL, NULL, NULL, NULL, &error);
    if (manager)
        return true;
    refuse(why, ERROR_GEN_FAILURE, "UDisks2 does not answer: %s", error->message);
    g_error_free(error);
    return false;
}

/* The object path of DEVICE if it is a floppy drive, with the size of the disk
 * in it in *SECTORS; else NULL with WHY. */
static char *floppy(const char *device, guint64 *sectors, Refusal *why)
{
    const char *name = device && g_str_has_prefix(device, "/dev/") ? device + 5 : "";
    char *path = NULL, *drive = NULL, *file, *text = NULL;
    GVariant *value;
    bool good = *name && strspn(name, "abcdefghijklmnopqrstuvwxyz0123456789") == strlen(name);

    if (good && g_str_has_prefix(name, "loop")) {
        refuse(why, ERROR_WRITE_PROTECT, "%s is a disk image, which is open for reading only", device);
        return NULL;
    }
    if (good) {
        path = g_strdup_printf(ROOT "/block_devices/%s", name);
        value = property(path, BLOCK, "Device", "ay");
        good = value && !g_strcmp0(g_variant_get_bytestring(value), device);
        if (value)
            g_variant_unref(value);
    }
    if (good && (value = property(path, BLOCK, "Drive", "o"))) {
        drive = g_variant_dup_string(value, NULL);
        g_variant_unref(value);
    }
    good = good && drive && floppy_drive(drive) && flag(drive, DRIVE, "Removable", false) &&
        !flag(path, BLOCK, "HintSystem", true) && !flag(path, BLOCK, "HintIgnore", true) &&
        !property(path, UDISKS ".Partition", "Number", "u");
    g_free(drive);
    if (!good) {
        g_free(path);
        refuse(why, ERROR_ACCESS_DENIED, "%s is not a floppy drive", device ? device : "It");
        return NULL;
    }

    file = in_sys(name, "size");
    *sectors = g_file_get_contents(file, &text, NULL, NULL) ? g_ascii_strtoull(text, NULL, 10) : G_MAXUINT64;
    g_free(file);
    g_free(text);
    if (*sectors && *sectors <= LARGEST)
        return path;
    if (!*sectors)
        refuse(why, ERROR_NOT_READY, "There is no disk in %s", device);
    else
        refuse(why, ERROR_ACCESS_DENIED, "What is in %s is larger than a floppy disk", device);
    g_free(path);
    return NULL;
}

/* ---- calls ---------------------------------------------------------------- */

typedef struct {
    const char *block, *progress; /* progress: the file for it, or NULL */
    guint64 sectors, written;     /* the disk's, and what the kernel had written to it before */
    char *stop;
    GMainLoop *loop;
    GVariant *result;
    GError *error;
    bool stopped;
} Call;

static void returned(GObject *source, GAsyncResult *result, gpointer data)
{
    Call *call = data;

    call->result = g_dbus_connection_call_finish(G_DBUS_CONNECTION(source), result, &call->error);
    g_main_loop_quit(call->loop);
}

/* Whether the job at PATH is one on the disk BLOCK. */
static bool job_on(const char *path, const char *block)
{
    GVariant *value = property(path, JOB, "Objects", "ao");
    bool out = false;

    if (value) {
        const char **objects = g_variant_get_objv(value, NULL);
        out = g_strv_contains(objects, block);
        g_free(objects);
        g_variant_unref(value);
    }
    return out;
}

/* How far erasing is: UDisks2 tells it only once each MB, the kernel counts
 * the sectors written (/sys/block/sdb/stat). */
static guint64 written(const char *name)
{
    char *file = in_sys(name, "stat"), *text = NULL, **words;
    guint64 out = 0;

    if (g_file_get_contents(file, &text, NULL, NULL)) {
        words = g_regex_split_simple("\\s+", g_strstrip(text), 0, 0);
        if (g_strv_length(words) > 6)
            out = g_ascii_strtoull(words[6], NULL, 10);
        g_strfreev(words);
    }
    g_free(text);
    g_free(file);
    return out;
}

static gboolean tell_progress(gpointer data)
{
    Call *call = data;
    guint64 done = written(strrchr(call->block, '/') + 1) - call->written;
    char *text = g_strdup_printf("%d\n", (int)(MIN(done, call->sectors) * 99 / call->sectors));

    request_write_result(call->progress, text, ".new");
    g_free(text);
    return G_SOURCE_CONTINUE;
}

/* The dialog's Cancel: the DLL makes a file. */
static gboolean look_for_stop(gpointer data)
{
    Call *call = data;

    if (call->stopped || access(call->stop, F_OK))
        return G_SOURCE_CONTINUE;
    GList *objects = g_dbus_object_manager_get_objects(manager);
    for (GList *l = objects; l; l = l->next) {
        const char *path = g_dbus_object_get_object_path(l->data);
        if (!job_on(path, call->block))
            continue;
        call->stopped = true;
        g_dbus_connection_call(g_dbus_object_manager_client_get_connection(G_DBUS_OBJECT_MANAGER_CLIENT(manager)), UDISKS,
                               path, JOB, "Cancel", g_variant_new_parsed("(@a{sv} {},)"), NULL, G_DBUS_CALL_FLAGS_NONE,
                               -1, NULL, NULL, NULL);
    }
    g_list_free_full(objects, g_object_unref);
    return G_SOURCE_CONTINUE;
}

/* Call METHOD of BLOCK's INTERFACE and wait as long as it takes: a slow drive
 * needs more than a minute for a whole disk. */
static bool call(Call *c, const char *interface, const char *method, GVariant *arguments)
{
    guint timer = 0, teller = 0;

    c->loop = g_main_loop_new(NULL, FALSE);
    c->result = NULL;
    c->error = NULL;
    if (c->stop)
        timer = g_timeout_add(200, look_for_stop, c);
    if (c->progress)
        teller = g_timeout_add(500, tell_progress, c);
    g_dbus_connection_call(g_dbus_object_manager_client_get_connection(G_DBUS_OBJECT_MANAGER_CLIENT(manager)), UDISKS,
                           c->block, interface, method, arguments, NULL, G_DBUS_CALL_FLAGS_NONE, G_MAXINT, NULL, returned,
                           c);
    g_main_loop_run(c->loop);
    if (timer)
        g_source_remove(timer);
    if (teller)
        g_source_remove(teller);
    g_main_loop_unref(c->loop);
    if (c->error)
        g_dbus_error_strip_remote_error(c->error);
    return c->result != NULL;
}

/* Nobody is asked for a password: the session's user may format a removable disk. */
static GVariantBuilder *options(void)
{
    GVariantBuilder *out = g_variant_builder_new(G_VARIANT_TYPE_VARDICT);

    g_variant_builder_add(out, "{sv}", "auth.no_user_interaction", g_variant_new_boolean(TRUE));
    return out;
}

static GVariant *only(GVariantBuilder *built)
{
    GVariant *out = g_variant_new("(a{sv})", built);

    g_variant_builder_unref(built);
    return out;
}

/* Mount the disk again; the session (removable.c) may have done it already. */
static void mount(const char *path)
{
    Call c = {.block = path};

    if (call(&c, FILESYSTEM, "Mount", only(options())))
        g_variant_unref(c.result);
    g_clear_error(&c.error);
}

static char *mount_point(const char *path)
{
    GVariant *value;
    char *out = NULL;

    while (g_main_context_iteration(NULL, FALSE)) {
    }
    if ((value = property(path, FILESYSTEM, "MountPoints", "aay"))) {
        if (g_variant_n_children(value)) {
            GVariant *first = g_variant_get_child_value(value, 0);
            out = g_strdup(g_variant_get_bytestring(first));
            g_variant_unref(first);
        }
        g_variant_unref(value);
    }
    return out;
}

/* ---- the requests --------------------------------------------------------- */

/* What FAT takes as a label, and UDisks2's mkfs.fat. */
static bool good_label(const char *label)
{
    if (strlen(label) > LABEL_CHARS)
        return false;
    for (const char *c = label; *c; c++)
        if (*c < ' ' || *c > '~' || strchr("*?/\\|.,;:+=[]<>\"", *c))
            return false;
    return true;
}

static int error_code(const GError *error)
{
    static const struct {
        const char *text;
        int code;
    } codes[] = {
        {"Read-only file system", ERROR_WRITE_PROTECT},
        {"No medium found", ERROR_NOT_READY},
        {"No such device", ERROR_NOT_READY},
        {"busy", ERROR_DRIVE_LOCKED},
        {"Not authorized", ERROR_ACCESS_DENIED},
        {"abel", ERROR_LABEL_TOO_LONG},
    };

    for (size_t i = 0; i < G_N_ELEMENTS(codes); i++)
        if (strstr(error->message, codes[i].text))
            return codes[i].code;
    return ERROR_GEN_FAILURE;
}

static bool format(const char *path, guint64 sectors, GHashTable *request, char **reply, Refusal *why)
{
    const char *label = request_text(request, "label"), *progress = request_get(request, "progress");
    Call c = {.block = path, .sectors = sectors};
    struct statvfs space;
    char *point;

    if (!good_label(label))
        return refuse(why, ERROR_LABEL_TOO_LONG, "FAT has no label %s", label);
    if (flag(path, BLOCK, "ReadOnly", false))
        return refuse(why, ERROR_WRITE_PROTECT, "The disk is write-protected");

    bool was_mounted = (point = mount_point(path)) != NULL;
    g_free(point);
    if (was_mounted) {
        if (!call(&c, FILESYSTEM, "Unmount", only(options()))) {
            refuse(why, error_code(c.error), "%s", c.error->message);
            g_error_free(c.error);
            return false;
        }
        g_variant_unref(c.result);
    }

    GVariantBuilder *how = options();
    if (*label)
        g_variant_builder_add(how, "{sv}", "label", g_variant_new_string(label));
    if (!strcmp(request_text(request, "full"), "1")) {
        g_variant_builder_add(how, "{sv}", "erase", g_variant_new_string("zero"));
        c.progress = progress;
        c.written = written(strrchr(path, '/') + 1);
    }
    if (progress)
        c.stop = g_strconcat(progress, ".stop", NULL);
    GVariant *arguments = g_variant_new("(sa{sv})", "vfat", how);
    g_variant_builder_unref(how);
    bool done = call(&c, BLOCK, "Format", arguments);
    g_free(c.stop);
    if (!done) {
        refuse(why, c.stopped ? ERROR_CANCELLED : error_code(c.error), "%s", c.error->message);
        g_error_free(c.error);
        if (was_mounted)
            mount(path); /* as it was, if the disk still has its files */
        return false;
    }
    g_variant_unref(c.result);

    mount(path);
    for (int tries = 0; !(point = mount_point(path)) && tries < 20; tries++)
        g_usleep(100000);
    if (point && !statvfs(point, &space))
        *reply = g_strdup_printf("%" G_GUINT64_FORMAT "\n%" G_GUINT64_FORMAT "\n",
                                 (guint64)space.f_blocks * space.f_frsize / 1024,
                                 (guint64)space.f_bavail * space.f_frsize / 1024);
    g_free(point);
    return true;
}

static bool answer(GHashTable *request, char **reply, Refusal *why)
{
    const char *op = request_text(request, "op");
    guint64 sectors;
    char *path;
    bool good = true;

    if (!connect_udisks(why) || !(path = floppy(request_get(request, "device"), &sectors, why)))
        return false;
    if (!strcmp(op, "query"))
        *reply = g_strdup_printf("%" G_GUINT64_FORMAT "\n", sectors);
    else if (!strcmp(op, "format"))
        good = format(path, sectors, request, reply, why);
    else
        good = refuse(why, ERROR_INVALID_PARAMETER, "Nothing to do");
    g_free(path);
    return good;
}

static char *subject(GHashTable *request)
{
    return g_strdup(request_text(request, "device"));
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        g_printerr("usage: floppy-format REQUEST\n");
        return 2;
    }
    return request_serve(argv[1], answer, subject);
}
