/* Look at, write, erase and eject a CD or DVD, for XP's CD Writing Wizard.
 *
 *   disc-burn REQUEST
 *
 * LunaticOS's IMAPI server (xp-explorer/helpers/imapi.c) runs it from C:\xp\bin
 * with a request (session/request.h):
 *
 *   op=list
 *       answers a line for each drive that can write discs: its device, maker,
 *       model, revision and the kinds of discs it takes, with tabs between them
 *   op=query    device=/dev/sr0
 *       answers "key=value" lines about the disc (query(), below)
 *   op=record   device=  folder=DIR  label=TEXT  speed=N  eject=0 or 1  progress=FILE
 *       writes what is in DIR: to a blank disc, or beside the files that an open
 *       disc has. N is a multiple of a CD's normal speed; without it, the fastest
 *   op=erase    device=  full=0 or 1  eject=0 or 1  progress=FILE
 *       makes a rewritable disc blank
 *   op=eject    device=
 *
 * Meanwhile FILE has one line, "PHASE DONE TOTAL": prepare, write (in blocks of
 * 2 KB), close and check, or erase (in percent). FILE.stop, made by the server,
 * cancels, and so does SIGTERM; a disc that is being written is lost then, as on
 * XP. record and erase answer "ejected=0" or "ejected=1", and keep the computer
 * from going to sleep until they are done.
 *
 * It writes to discs, so it does not trust the caller's idea of the drive. The
 * device must be a CD-ROM device for the kernel, /dev/srN of SCSI type 5, and an
 * optical drive for UDisks2. Disks, sticks and disc images on loop devices are
 * refused before anything else is done, whatever the drive letter is.
 *
 * xorriso does the work (the Debian package xorriso). It alone knows whether a
 * disc is open: UDisks2 does not say, and goes on calling a disc blank after it
 * was written, until it is ejected. A disc with files is never erased but by
 * op=erase, and nothing is added to one whose files would be out of reach then,
 * or whose last writing was broken off.
 *
 * For tests, WIN4WINE_SYS_BLOCK stands for /sys/block; xorriso is found in $PATH.
 * bridge-wm/build.sh builds it into .local/bridge/disc-burn. */
#define _GNU_SOURCE
#include "udisks.h"

#include <errno.h>
#include <fcntl.h>
#include <gio/gunixfdlist.h>
#include <glib-unix.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <unistd.h>

/* The kernel's number for a CD-ROM device (/sys/block/sr0/device/type). */
#define TYPE_ROM 5
/* An ISO 9660 volume name's bytes. */
#define LABEL_BYTES 32
/* What libburn calls 1x, a CD's normal speed, in KB/s. */
#define CD_SPEED 176.4
/* A drive needs up to half a minute to make out a disc, a bad one longer. */
#define LOOK_SECONDS 120
/* How long to wait for another request's work on the drive. */
#define LOCK_SECONDS 10

/* Windows error codes: what the server tells the wizard's pages apart by. */
#define ERROR_FILE_NOT_FOUND 2     /* no xorriso */
#define ERROR_PATH_NOT_FOUND 3     /* no such folder, or a file in it that cannot be read */
#define ERROR_ACCESS_DENIED 5      /* not a drive for discs, or not the user's */
#define ERROR_WRITE_PROTECT 19     /* a disc that takes no more files */
#define ERROR_NOT_READY 21         /* no disc */
#define ERROR_CRC 23               /* written, but it cannot be read again */
#define ERROR_WRITE_FAULT 29       /* writing or erasing failed */
#define ERROR_NOT_SUPPORTED 50     /* erasing a disc that can be written once */
#define ERROR_DRIVE_LOCKED 108     /* a program uses the disc */
#define ERROR_DISK_FULL 112
#define ERROR_BUSY 170             /* another request works on the drive */
#define ERROR_CANCELLED 1223

/* ---- the drive ------------------------------------------------------------ */

typedef struct {
    const char *device;
    char *block, *drive;       /* UDisks2's objects */
} Drive;

/* The kinds of discs that UDisks2 says the drive takes, or NULL. */
static char **media_of(const char *drive)
{
    GVariant *value = udisks_property(drive, DRIVE, "MediaCompatibility", "as");
    char **out = value ? g_variant_dup_strv(value, NULL) : NULL;

    if (value)
        g_variant_unref(value);
    return out;
}

/* Whether one of MEDIA has TEXT in its name; false for NULL. */
static bool any_medium(char **media, const char *text)
{
    for (; media && *media; media++)
        if (strstr(*media, text))
            return true;
    return false;
}

/* The kernel's side: /dev/srN, which is a CD-ROM device. */
static bool kernel_drive(const char *device)
{
    const char *base = g_getenv("WIN4WINE_SYS_BLOCK"), *number;
    char *file, *text = NULL;
    bool out;

    if (!device || !g_str_has_prefix(device, "/dev/sr"))
        return false;
    number = device + strlen("/dev/sr");
    if (!*number || strspn(number, "0123456789") != strlen(number))
        return false;
    file = g_strdup_printf("%s/sr%s/device/type", base ? base : "/sys/block", number);
    out = g_file_get_contents(file, &text, NULL, NULL) && atoi(text) == TYPE_ROM;
    g_free(file);
    g_free(text);
    return out;
}

/* Whether DEVICE is a drive for discs; every request but op=list begins with it. */
static bool find_drive(const char *device, Drive *out, Refusal *why)
{
    char **media = NULL;
    bool good = kernel_drive(device);

    if (good && (out->block = udisks_block(device, &out->drive)) && out->drive)
        media = media_of(out->drive);
    good = good && any_medium(media, "optical_") && !udisks_flag(out->block, BLOCK, "HintIgnore", true);
    g_strfreev(media);
    out->device = device;
    return good || refuse(why, ERROR_ACCESS_DENIED, "%s is not a CD or DVD drive", device && *device ? device : "It");
}

/* One request at a time may work on the drive: even looking at a disc can spoil
 * it while it is being written. Looks may overlap. */
static bool lock_drive(const Drive *drive, bool alone, Refusal *why)
{
    const char *runtime = g_getenv("XDG_RUNTIME_DIR");
    char *path = g_strdup_printf("%s/disc-burn-%s-%u.lock", runtime && *runtime ? runtime : g_get_tmp_dir(),
                                 strrchr(drive->device, '/') + 1, (unsigned)getuid());
    int lock = open(path, O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
    bool out = false;

    g_free(path);
    if (lock < 0)
        return refuse(why, ERROR_GEN_FAILURE, "No lock for %s: %s", drive->device, g_strerror(errno));
    /* Held until the program ends. */
    for (int tries = 0; !(out = !flock(lock, (alone ? LOCK_EX : LOCK_SH) | LOCK_NB)) && alone && tries < LOCK_SECONDS * 5;
         tries++)
        g_usleep(200000);
    return out || refuse(why, ERROR_BUSY, "%s is being written or erased", drive->device);
}

/* Keep the computer awake until the program ends, also with its lid closed: sleep
 * would spoil the disc. The user may ask logind that without a password. Where
 * there is no logind, the disc is written all the same. */
static void stay_awake(void)
{
    GError *error = NULL;
    GUnixFDList *descriptors = NULL;
    GVariant *reply = g_dbus_connection_call_with_unix_fd_list_sync(
        udisks_bus(), "org.freedesktop.login1", "/org/freedesktop/login1", "org.freedesktop.login1.Manager", "Inhibit",
        g_variant_new("(ssss)", "sleep:handle-lid-switch", "LunaticOS", "A disc is being written", "block"),
        G_VARIANT_TYPE("(h)"), G_DBUS_CALL_FLAGS_NONE, 5000, NULL, &descriptors, NULL, &error);
    gint32 index;

    if (!reply) {
        fprintf(stderr, "The computer may go to sleep: %s\n", error->message);
        g_error_free(error);
        return;
    }
    g_variant_get(reply, "(h)", &index);
    if (!descriptors || g_unix_fd_list_get(descriptors, index, NULL) < 0)     /* held until the program ends */
        fprintf(stderr, "The computer may go to sleep\n");
    g_clear_object(&descriptors);
    g_variant_unref(reply);
}

/* ---- xorriso -------------------------------------------------------------- */

typedef enum { NONE, BLANK, OPEN, CLOSED } State;
static const char *const state_names[] = { "none", "blank", "open", "closed" };

/* What xorriso says of the disc, and of its work. */
typedef struct {
    State state;
    char *medium;                           /* "CD-R" */
    char *label;                            /* the last session's */
    int sessions;
    bool rewritable, last_is_iso;
    gint64 start, end;                      /* the last session's blocks */
    gint64 readable, writable, next;        /* blocks */
    GString *speeds;                        /* for writing, "24,16,8" */
    gint64 image, after;                    /* what is to be written, and the room left then (< 0: too little) */
    char *complaint;                        /* the first thing it called an error */
    bool denied, busy, unreadable;          /* what kind it was */
} Report;

/* A run of xorriso. */
typedef struct {
    Report *report;
    const char *progress;                   /* the file for it, or NULL */
    char *stop;                             /* the file that cancels, or NULL */
    GSubprocess *process;
    GDataInputStream *output;
    GMainLoop *loop;
    char *told;                             /* what the progress file has */
    bool touched;                           /* it has begun to change the disc */
    bool stopped, late;
} Run;

/* SIGTERM and the like: also between two runs. */
static bool ending;

static void report_free(Report *r)
{
    g_free(r->medium);
    g_free(r->label);
    g_free(r->complaint);
    if (r->speeds)
        g_string_free(r->speeds, TRUE);
    memset(r, 0, sizeof(*r));
}

static void tell(Run *run, const char *phase, gint64 done, gint64 total)
{
    char *text;

    if (!run->progress || !*run->progress)
        return;
    text = g_strdup_printf("%s %" G_GINT64_FORMAT " %" G_GINT64_FORMAT "\n", phase, CLAMP(done, 0, total), total);
    if (g_strcmp0(text, run->told)) {
        request_write_result(run->progress, text, ".new");
        g_free(run->told);
        run->told = text;
    } else
        g_free(text);
}

/* The text after LABEL and its colon if LINE is "LABEL   : text", else NULL. */
static const char *after(const char *line, const char *label)
{
    if (!g_str_has_prefix(line, label))
        return NULL;
    line += strlen(label);
    line += strspn(line, " ");
    return *line == ':' ? line + 1 + strspn(line + 1, " ") : NULL;
}

/* xorriso's "WHO : SEVERITY : TEXT", from SORRY upwards. */
static void read_complaint(Report *r, const char *line)
{
    static const char *const severities[] = { ": SORRY :", ": MISHAP :", ": FAILURE :", ": FATAL :", ": ABORT :" };
    const char *found = NULL;

    for (size_t i = 0; !found && i < G_N_ELEMENTS(severities); i++)
        if ((found = strstr(line, severities[i])))
            found += strlen(severities[i]);
    if (!found)
        return;
    r->denied |= strstr(found, "Permission denied") != NULL;
    r->busy |= strstr(found, "busy device") != NULL;
    r->unreadable |= strstr(found, "Access to file is not allowed") || strstr(found, "attributes of source file");
    /* libisofs says this first, whatever the drive's own trouble is. */
    if (!r->complaint && !strstr(found, "Image write cancelled"))
        r->complaint = g_strdup(found + strspn(found, " "));
}

/* A line of the table of contents, "ISO session  :   1 ,   0 ,   29331s , LABEL". */
static void read_session(Report *r, const char *text, bool iso)
{
    char **parts = g_strsplit(text, ",", 4);

    if (g_strv_length(parts) == 4) {
        r->sessions = atoi(parts[0]);
        r->start = g_ascii_strtoll(parts[1], NULL, 10);
        r->end = r->start + g_ascii_strtoll(parts[2], NULL, 10);
        r->last_is_iso = iso;
        g_free(r->label);
        r->label = g_strdup(iso ? g_strstrip(parts[3]) : "");
    }
    g_strfreev(parts);
}

static void read_state(Report *r, const char *text)
{
    if (strstr(text, "is blank"))
        r->state = BLANK;
    else if (strstr(text, "is appendable"))
        r->state = OPEN;
    else if (strstr(text, "is not present"))
        r->state = NONE;
    else
        r->state = CLOSED;
}

static void read_line(Run *run, const char *line)
{
    Report *r = run->report;
    const char *text;
    gint64 blocks, more;
    double kilobytes;

    if ((text = after(line, "Media current"))) {
        g_free(r->medium);
        r->medium = g_strdup(strstr(text, "not recognizable") ? "" : text);
        r->rewritable = strstr(text, "RW") || strstr(text, "RAM") || strstr(text, "BD-RE") || strstr(text, "overwriteable");
    } else if ((text = after(line, "Media status")))
        read_state(r, text);
    else if ((text = after(line, "Media blocks"))) {
        if (sscanf(text, "%" G_GINT64_FORMAT " readable , %" G_GINT64_FORMAT " writable", &blocks, &more) == 2) {
            r->readable = blocks;
            r->writable = more;
        }
    } else if ((text = after(line, "Media nwa")))
        r->next = g_ascii_strtoll(text, NULL, 10);
    else if ((text = after(line, "ISO session")))
        read_session(r, text, true);
    else if ((text = after(line, "Other session")))
        read_session(r, text, false);
    else if ((text = after(line, "Write speed"))) {
        if ((kilobytes = g_ascii_strtod(text, NULL)) > 0) {
            if (!r->speeds)
                r->speeds = g_string_new(NULL);
            g_string_append_printf(r->speeds, "%s%d", r->speeds->len ? "," : "", (int)(kilobytes / CD_SPEED + 0.5));
        }
    } else if ((text = after(line, "Image size")))
        r->image = g_ascii_strtoll(text, NULL, 10);
    else if ((text = after(line, "After commit")))
        r->after = g_ascii_strtoll(text, NULL, 10);
    else if ((text = strstr(line, "UPDATE : Writing:"))) {
        run->touched = true;
        blocks = g_ascii_strtoll(text + strlen("UPDATE : Writing:"), NULL, 10);
        tell(run, blocks < r->image ? "write" : "close", blocks, r->image);
    } else if ((text = strstr(line, "UPDATE : Blanking")) || (text = strstr(line, "UPDATE : Formatting"))) {
        run->touched = true;
        if ((text = strchr(text, '(')))
            tell(run, "erase", g_ascii_strtoll(text + 1 + strspn(text + 1, " "), NULL, 10), 100);
    } else if (strstr(line, "UPDATE : Closing track/session")) {
        run->touched = true;
        tell(run, "close", r->image, r->image);
    } else if (strstr(line, "Working since"))
        run->touched = true;                /* the drive measures its laser's power on the disc */
    else
        read_complaint(r, line);
    /* Everything but the ticking goes to the log. */
    if (*line && !strstr(line, ": UPDATE :") && run->progress)
        fprintf(stderr, "%s\n", line);
}

static void got_line(GObject *source, GAsyncResult *result, gpointer data)
{
    Run *run = data;
    char *line = g_data_input_stream_read_line_finish(G_DATA_INPUT_STREAM(source), result, NULL, NULL), *valid;

    if (!line) {
        g_main_loop_quit(run->loop);
        return;
    }
    valid = g_utf8_make_valid(line, -1);
    read_line(run, valid);
    g_free(valid);
    g_free(line);
    g_data_input_stream_read_line_async(run->output, G_PRIORITY_DEFAULT, NULL, got_line, run);
}

static bool wants_stop(const Run *run)
{
    return ending || (run->stop && !access(run->stop, F_OK));
}

/* The wizard's Cancel: the server makes a file. xorriso brings the drive to rest
 * on SIGTERM. That takes a while, and it is never killed: the drive would hang. */
static gboolean look_for_stop(gpointer data)
{
    Run *run = data;

    if (!run->stopped && wants_stop(run)) {
        run->stopped = true;
        g_subprocess_send_signal(run->process, SIGTERM);
    }
    return G_SOURCE_CONTINUE;
}

static gboolean too_late(gpointer data)
{
    Run *run = data;

    run->late = true;
    g_subprocess_send_signal(run->process, SIGTERM);
    return G_SOURCE_CONTINUE;
}

static gboolean on_signal(gpointer data)
{
    ending = true;
    return G_SOURCE_CONTINUE;
}

/* Run xorriso with ARGUMENTS (used up), at most SECONDS (0: as long as it takes),
 * and read what it says into RUN's report. Whether it ended well. */
static bool xorriso(Run *run, GPtrArray *arguments, int seconds, Refusal *why)
{
    GSubprocessLauncher *launcher = g_subprocess_launcher_new(G_SUBPROCESS_FLAGS_STDOUT_PIPE |
                                                              G_SUBPROCESS_FLAGS_STDERR_MERGE);
    GError *error = NULL;
    guint timer, limit = 0;
    bool good;

    g_ptr_array_add(arguments, NULL);
    g_subprocess_launcher_setenv(launcher, "LC_ALL", "C.UTF-8", TRUE);
    run->process = g_subprocess_launcher_spawnv(launcher, (const char *const *)arguments->pdata, &error);
    g_object_unref(launcher);
    g_ptr_array_unref(arguments);
    if (!run->process) {
        refuse(why, ERROR_FILE_NOT_FOUND, "%s", error->message);
        g_error_free(error);
        return false;
    }
    run->loop = g_main_loop_new(NULL, FALSE);
    run->output = g_data_input_stream_new(g_subprocess_get_stdout_pipe(run->process));
    g_data_input_stream_set_newline_type(run->output, G_DATA_STREAM_NEWLINE_TYPE_ANY);
    g_data_input_stream_read_line_async(run->output, G_PRIORITY_DEFAULT, NULL, got_line, run);
    timer = g_timeout_add(200, look_for_stop, run);
    if (seconds)
        limit = g_timeout_add_seconds(seconds, too_late, run);
    g_main_loop_run(run->loop);
    g_source_remove(timer);
    if (limit)
        g_source_remove(limit);
    g_subprocess_wait(run->process, NULL, NULL);
    good = g_subprocess_get_if_exited(run->process) && !g_subprocess_get_exit_status(run->process);
    g_object_unref(run->output);
    g_object_unref(run->process);
    g_main_loop_unref(run->loop);
    if (good)
        return true;
    if (run->stopped)
        return refuse(why, ERROR_CANCELLED, run->touched ? "Cancelled; the disc is lost" : "Cancelled before writing");
    if (run->late)
        return refuse(why, ERROR_NOT_READY, "The drive did not get ready");
    return refuse(why, run->report->busy ? ERROR_DRIVE_LOCKED : run->report->denied ? ERROR_ACCESS_DENIED :
                  run->report->unreadable ? ERROR_PATH_NOT_FOUND : run->report->after < 0 ? ERROR_DISK_FULL :
                  ERROR_WRITE_FAULT, "%s", run->report->complaint ? run->report->complaint : "xorriso failed");
}

/* xorriso's arguments up to a NULL. -no_rc: only these count, no settings of the
 * user's. Whatever it cannot do ends it, before anything is written. */
static GPtrArray *arguments(const char *first, ...)
{
    static const char *const always[] = { "xorriso", "-no_rc", "-abort_on", "SORRY", "-return_with", "SORRY", "32" };
    GPtrArray *out = g_ptr_array_new_with_free_func(g_free);
    va_list more;

    for (size_t i = 0; i < G_N_ELEMENTS(always); i++)
        g_ptr_array_add(out, g_strdup(always[i]));
    va_start(more, first);
    for (const char *word = first; word; word = va_arg(more, const char *))
        g_ptr_array_add(out, g_strdup(word));
    va_end(more);
    return out;
}

static void add(GPtrArray *words, const char *option, const char *value)
{
    g_ptr_array_add(words, g_strdup(option));
    g_ptr_array_add(words, g_strdup(value));
}

/* What disc is in the drive. This also works while it is mounted. */
static bool look(const Drive *drive, Report *report, Refusal *why)
{
    Run run = { .report = report };

    return xorriso(&run, arguments("-drive_access", "shared:readonly", "-outdev", drive->device, "-toc",
                                   "-list_speeds", NULL), LOOK_SECONDS, why);
}

/* Why nothing can be added to the disc, or NULL. */
static const char *closed_for(const Report *r)
{
    if (r->state == CLOSED)
        return "The disc is closed or can only be read";
    if (r->state != OPEN)
        return NULL;
    if (!r->last_is_iso)
        return "The disc has something else than files on it, which would be out of reach";
    /* A cancelled or failed writing: its table of contents names files that are not there. */
    if (r->end > r->readable)
        return "The last writing to the disc was not finished";
    return NULL;
}

/* ---- the disc's place in the system --------------------------------------- */

/* Unmount the disc if it is mounted; *WAS says whether it was. */
static bool unmount(const Drive *drive, bool *was, Refusal *why)
{
    GError *error = NULL;
    char *point = udisks_mount_point(drive->block);

    *was = point != NULL;
    g_free(point);
    if (!*was || udisks_call(drive->block, FILESYSTEM, "Unmount", &error))
        return true;
    refuse(why, strstr(error->message, "ot authorized") ? ERROR_ACCESS_DENIED : ERROR_DRIVE_LOCKED, "%s", error->message);
    g_error_free(error);
    return false;
}

static void mount_again(const Drive *drive)
{
    udisks_call(drive->block, FILESYSTEM, "Mount", NULL);
}

static bool open_tray(const Drive *drive, Refusal *why)
{
    GError *error = NULL;

    if (udisks_call(drive->drive, DRIVE, "Eject", &error))
        return true;
    refuse(why, strstr(error->message, "ot authorized") ? ERROR_ACCESS_DENIED : ERROR_DRIVE_LOCKED, "%s", error->message);
    g_error_free(error);
    return false;
}

/* The disc has changed: out with it, or at least have the system look at it again.
 * Its own success is not the request's: the disc is written. */
static bool renew(const Drive *drive, bool eject)
{
    Refusal why = { 0, NULL };
    GError *error = NULL;
    bool out = eject && open_tray(drive, &why);

    if (eject && !out)
        fprintf(stderr, "%s stays in: %s\n", drive->device, why.message);
    g_free(why.message);
    if (!out && !udisks_call(drive->block, BLOCK, "Rescan", &error)) {
        fprintf(stderr, "%s: %s\n", drive->device, error->message);
        g_error_free(error);
    }
    return out;
}

/* ---- the requests --------------------------------------------------------- */

static bool list(char **reply)
{
    GString *out = g_string_new(NULL);
    GList *objects = g_dbus_object_manager_get_objects(udisks);

    for (GList *l = objects; l; l = l->next) {
        const char *path = g_dbus_object_get_object_path(l->data);
        GVariant *value = udisks_property(path, BLOCK, "Device", "ay");
        Drive drive = { 0 };
        char **media = NULL;

        if (!value)
            continue;
        if (find_drive(g_variant_get_bytestring(value), &drive, NULL) && (media = media_of(drive.drive)) &&
            any_medium(media, "_r")) {       /* optical_cd_r, _cd_rw, _dvd_plus_r, _dvd_ram, _bd_re ... */
            char *words[] = { udisks_text(drive.drive, DRIVE, "Vendor"), udisks_text(drive.drive, DRIVE, "Model"),
                              udisks_text(drive.drive, DRIVE, "Revision"), g_strjoinv(",", media) };
            g_string_append_printf(out, "%s%s", out->len ? "\n" : "", drive.device);
            for (size_t i = 0; i < G_N_ELEMENTS(words); i++) {
                g_string_append_printf(out, "\t%s", g_strstrip(g_strdelimit(words[i], "\t\r\n", ' ')));
                g_free(words[i]);
            }
        }
        g_strfreev(media);
        g_free(drive.block);
        g_free(drive.drive);
        g_variant_unref(value);
    }
    g_list_free_full(objects, g_object_unref);
    *reply = g_string_free(out, FALSE);
    return true;
}

/* state: none (no disc), blank, open (takes more files) or closed. media:
 * "CD-R". sessions; start: the last one's first block; next: the next block to
 * be written; free: blocks left; used: blocks that can be read. speeds: multiples of a CD's normal speed. */
static bool query(const Drive *drive, char **reply, Refusal *why)
{
    Report r = { 0 };
    State state;
    bool good = look(drive, &r, why);

    if (good) {
        state = closed_for(&r) ? CLOSED : r.state;
        *reply = g_strdup_printf("state=%s\nmedia=%s\nrewritable=%d\nsessions=%d\nstart=%" G_GINT64_FORMAT
                                 "\nnext=%" G_GINT64_FORMAT "\nfree=%" G_GINT64_FORMAT "\nused=%" G_GINT64_FORMAT
                                 "\nlabel=%s\nspeeds=%s",
                                 state_names[state], r.medium ? r.medium : "", r.rewritable, r.sessions, r.start,
                                 state == CLOSED ? 0 : r.next, state == CLOSED ? 0 : r.writable, r.readable,
                                 r.label ? r.label : "", r.speeds ? r.speeds->str : "");
    }
    report_free(&r);
    return good;
}

/* The name for the disc, at most as long as ISO 9660 allows. */
static char *disc_label(const char *text)
{
    size_t length = strlen(text);

    if (length > LABEL_BYTES)
        for (length = LABEL_BYTES; (text[length] & 0xc0) == 0x80; length--) {
        }
    return g_strndup(text, length);
}

/* Read the disc again, with its folders: it must have one session more than the
 * SESSIONS it had, and all of it. */
static bool check(const Drive *drive, int sessions, Refusal *why)
{
    Report r = { 0 };
    Run run = { .report = &r };
    Refusal reason = { 0, NULL };
    bool good = xorriso(&run, arguments("-indev", drive->device, "-toc", NULL), LOOK_SECONDS, &reason);

    if (good && (r.sessions != sessions + 1 || !r.last_is_iso || r.end > r.readable)) {
        fprintf(stderr, "%s has %d sessions, the last to %" G_GINT64_FORMAT " of %" G_GINT64_FORMAT " blocks\n",
                drive->device, r.sessions, r.end, r.readable);
        good = false;
    }
    if (!good)
        refuse(why, ERROR_CRC, "The disc was written but cannot be read again%s%s", reason.message ? ": " : "",
               reason.message ? reason.message : "");
    g_free(reason.message);
    report_free(&r);
    return good;
}

static bool record(const Drive *drive, GHashTable *request, char **reply, Refusal *why)
{
    const char *folder = request_text(request, "folder"), *speed = request_text(request, "speed"), *closed;
    bool eject = !strcmp(request_text(request, "eject"), "1"), was_mounted, good;
    char *label = NULL, *source = NULL, *factor;
    Report r = { 0 };
    Run run = { .report = &r, .progress = request_get(request, "progress") };
    GPtrArray *words;

    if (!g_path_is_absolute(folder) || !g_file_test(folder, G_FILE_TEST_IS_DIR))
        return refuse(why, ERROR_PATH_NOT_FOUND, "There is no folder %s", folder);
    if (strlen(speed) > 3 || strspn(speed, "0123456789") != strlen(speed))
        return refuse(why, ERROR_INVALID_PARAMETER, "%s is no speed", speed);
    if (run.progress && *run.progress)
        run.stop = g_strconcat(run.progress, ".stop", NULL);
    tell(&run, "prepare", 0, 0);

    good = look(drive, &r, why);
    if (good && r.state == NONE)
        good = refuse(why, ERROR_NOT_READY, "There is no disc in %s", drive->device);
    else if (good && (closed = closed_for(&r)))
        good = refuse(why, ERROR_WRITE_PROTECT, "%s", closed);
    if (good && wants_stop(&run))
        good = refuse(why, ERROR_CANCELLED, "Cancelled before writing");
    if (!good || !unmount(drive, &was_mounted, why)) {
        good = false;
        goto out;
    }

    /* A blank disc is only the target. One with files is read first, and the new
     * session has the old files too. */
    words = arguments(r.state == BLANK ? "-outdev" : "-dev", drive->device, "-joliet", "on",
                      "-compliance", "joliet_long_names:joliet_long_paths", "-close", "as_needed",
                      "-disk_pattern", "off", "-iso_rr_pattern", "off", NULL);
    if (atoi(speed)) {
        factor = g_strdup_printf("%dxCD", atoi(speed));
        add(words, "-speed", factor);
        g_free(factor);
    }
    label = disc_label(request_text(request, "label"));
    if (*label)
        add(words, "-volid", label);
    source = g_strconcat(folder, "/", NULL);
    add(words, "-map", source);
    g_ptr_array_add(words, g_strdup("/"));
    /* On other Linux computers too, everybody may read the files. */
    add(words, "-find", "/");
    add(words, "-exec", "mkisofs_r");
    g_ptr_array_add(words, g_strdup("--"));
    g_ptr_array_add(words, g_strdup("-print_size"));
    g_ptr_array_add(words, g_strdup("-tell_media_space"));
    /* "none": xorriso neither ejects the disc nor reads it again. */
    add(words, "-commit_eject", "none");
    good = xorriso(&run, words, 0, why);

    if (good) {
        tell(&run, "check", 0, 0);
        good = check(drive, r.sessions, why);
    }
    if (run.touched || good)
        eject = renew(drive, eject);
    else if (was_mounted)
        mount_again(drive);
    if (good)
        *reply = g_strdup_printf("ejected=%d", eject);
out:
    g_free(source);
    g_free(label);
    g_free(run.stop);
    g_free(run.told);
    report_free(&r);
    return good;
}

static bool erase(const Drive *drive, GHashTable *request, char **reply, Refusal *why)
{
    bool eject = !strcmp(request_text(request, "eject"), "1"), was_mounted, good;
    Report r = { 0 };
    Run run = { .report = &r, .progress = request_get(request, "progress") };

    if (run.progress && *run.progress)
        run.stop = g_strconcat(run.progress, ".stop", NULL);
    tell(&run, "prepare", 0, 0);
    good = look(drive, &r, why);
    if (good && r.state == NONE)
        good = refuse(why, ERROR_NOT_READY, "There is no disc in %s", drive->device);
    else if (good && !r.rewritable)
        good = refuse(why, ERROR_NOT_SUPPORTED, "A %s cannot be erased", r.medium);
    if (good && wants_stop(&run))
        good = refuse(why, ERROR_CANCELLED, "Cancelled before erasing");
    if (!good || !unmount(drive, &was_mounted, why)) {
        good = false;
        goto out;
    }
    good = xorriso(&run, arguments("-outdev", drive->device, "-blank",
                                   !strcmp(request_text(request, "full"), "1") ? "all" : "fast", NULL), 0, why);
    if (good) {
        report_free(&r);
        good = look(drive, &r, why);
        if (good && r.state != BLANK)
            good = refuse(why, ERROR_WRITE_FAULT, "The disc still has something on it");
    }
    if (run.touched || good)
        eject = renew(drive, eject);
    else if (was_mounted)
        mount_again(drive);
    if (good)
        *reply = g_strdup_printf("ejected=%d", eject);
out:
    g_free(run.stop);
    g_free(run.told);
    report_free(&r);
    return good;
}

static bool answer(GHashTable *request, char **reply, Refusal *why)
{
    const char *op = request_text(request, "op");
    bool changes = !strcmp(op, "record") || !strcmp(op, "erase"), was_mounted;
    Drive drive = { 0 };

    if (!udisks_connect(why))
        return false;
    if (!strcmp(op, "list"))
        return list(reply);
    if (!find_drive(request_get(request, "device"), &drive, why))
        return false;
    if (!changes && strcmp(op, "query") && strcmp(op, "eject"))
        return refuse(why, ERROR_INVALID_PARAMETER, "Nothing to do");
    if (!lock_drive(&drive, strcmp(op, "query"), why))
        return false;
    if (!strcmp(op, "query"))
        return query(&drive, reply, why);
    if (changes)
        stay_awake();
    if (!strcmp(op, "record"))
        return record(&drive, request, reply, why);
    if (!strcmp(op, "erase"))
        return erase(&drive, request, reply, why);
    return unmount(&drive, &was_mounted, why) && open_tray(&drive, why);
}

static char *subject(GHashTable *request)
{
    return g_strdup(request_text(request, "device"));
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        g_printerr("usage: disc-burn REQUEST\n");
        return 2;
    }
    g_unix_signal_add(SIGTERM, on_signal, NULL);
    g_unix_signal_add(SIGINT, on_signal, NULL);
    g_unix_signal_add(SIGHUP, on_signal, NULL);
    return request_serve(argv[1], answer, subject);
}
