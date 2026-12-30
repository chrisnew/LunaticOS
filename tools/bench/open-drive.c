/* For the bench: the fake burner's device (udisks-mock.py, /dev/sr0) can be opened, as a real one can.
 *
 * A container that is not root's sees the device and may not open it. On a real computer the user may
 * (systemd lets whoever sits there use the CD drives), and XP's shell opens a drive before it takes it
 * for a recorder. With this, "bench.sh start"'s LD_PRELOAD, opening it gives /dev/null: the drive
 * opens, and whatever asks something of it fails. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <fcntl.h>
#include <stdarg.h>
#include <string.h>

static const char *place(const char *path)
{
    return path && !strcmp(path, "/dev/sr0") ? "/dev/null" : path;
}

#define OPEN(name)                                                      \
    int name(const char *path, int flags, ...)                          \
    {                                                                   \
        static int (*real)(const char *, int, ...);                     \
        va_list more;                                                   \
        int mode = 0;                                                   \
                                                                        \
        if (flags & (O_CREAT | __O_TMPFILE)) {                          \
            va_start(more, flags);                                      \
            mode = va_arg(more, int);                                   \
            va_end(more);                                               \
        }                                                               \
        if (!real)                                                      \
            real = (int (*)(const char *, int, ...))dlsym(RTLD_NEXT, #name); \
        return real(place(path), flags, mode);                          \
    }
OPEN(open)
OPEN(open64)
