/* UDisks2 for the helpers that change a disk themselves (session/floppy-format.c,
 * session/disc-burn.c): its objects, their properties, and calls that ask nobody
 * for a password. bridge-wm/build.sh builds it into each. */
#ifndef UDISKS_H
#define UDISKS_H

#include "request.h"

#include <gio/gio.h>

#define UDISKS "org.freedesktop.UDisks2"
#define UDISKS_ROOT "/org/freedesktop/UDisks2"
#define BLOCK UDISKS ".Block"
#define DRIVE UDISKS ".Drive"
#define FILESYSTEM UDISKS ".Filesystem"
#define JOB UDISKS ".Job"

#define ERROR_GEN_FAILURE 31

/* UDisks2's objects, once udisks_connect has answered true. */
extern GDBusObjectManager *udisks;
bool udisks_connect(Refusal *why);
GDBusConnection *udisks_bus(void);

/* A property of the object PATH, or NULL when it has none of this TYPE. */
GVariant *udisks_property(const char *path, const char *interface, const char *name, const char *type);
/* A flag; UNKNOWN when UDisks2 does not say. */
bool udisks_flag(const char *path, const char *interface, const char *name, bool unknown);
/* A text, "" when UDisks2 does not say. */
char *udisks_text(const char *path, const char *interface, const char *name);
/* The object of the block device DEVICE ("/dev/sr0"), whose name is only letters
 * and digits, or NULL; the object of its drive in *DRIVE_PATH (NULL if none). */
char *udisks_block(const char *device, char **drive_path);
/* Where PATH is mounted now, or NULL. */
char *udisks_mount_point(const char *path);

/* Options for a call: the session's user may do it, nobody is asked. */
GVariantBuilder *udisks_options(void);
/* The arguments of a call that takes nothing but options, which are used up. */
GVariant *udisks_only(GVariantBuilder *options);
/* Call METHOD, which takes nothing but options, and wait for it, however long it
 * takes. The error's text is UDisks2's own. */
bool udisks_call(const char *path, const char *interface, const char *method, GError **error);

#endif
