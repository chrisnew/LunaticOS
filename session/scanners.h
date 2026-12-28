/* SANE's settings for the session's programs (session/scanners.c). */
#ifndef WIN4WINE_SCANNERS_H
#define WIN4WINE_SCANNERS_H

#include <glib.h>

/* The files of SANE's settings in SYSTEM (/etc/sane.d) that are changed for the session, made anew
 * in OWN; every other one stays SYSTEM's. The value for SANE_CONFIG_DIR, or NULL when nothing is
 * to be changed or OWN cannot be written. */
char *scanner_settings(const char *system, const char *own);

/* ENV (consumed) with SANE_CONFIG_DIR, unless it is set already. */
char **scanner_environment(char **env);

#endif
