/* A program that looks for scanners must not stand still for long.
 *
 * SANE asks its drivers one after the other, inside the program (Wine's sane.ds, plans/twain.md, D4). Seven
 * drivers of older makers each search the network for up to 1.6 seconds, 8.4 seconds together with the two that
 * keep their search: airscan, which finds the scanners that need no driver of their own, and hpaio, HP's. The
 * seven search no more here; USB scanners are found as before, and so is a scanner whose address
 * somebody has entered in SANE's settings.
 *
 * /etc/sane.d stays as it is: the session's programs get changed copies of the few files concerned, in the
 * user's runtime directory, through SANE_CONFIG_DIR. They are made at every start of the session (and by
 * win4wine-wine), so a change in /etc/sane.d counts from then on. */
#include "scanners.h"

#include <glib/gstdio.h>
#include <string.h>

/* The first word of LINE, without its comment; "" for an empty line */
static char *first_word(const char *line)
{
    line += strspn(line, " \t");
    return g_strndup(line, strcspn(line, " \t\r#"));
}

/* Whether any line of TEXT (may be NULL) is a setting */
static gboolean has_settings(const char *text)
{
    char **lines = g_strsplit(text ? text : "", "\n", -1);
    gboolean found = FALSE;
    for (size_t i = 0; lines[i] && !found; i++) {
        char *word = first_word(lines[i]);
        found = *word != 0;
        g_free(word);
    }
    g_strfreev(lines);
    return found;
}

static char *read_file(const char *directory, const char *name)
{
    char *file = g_build_filename(directory, name, NULL), *text = NULL;
    g_file_get_contents(file, &text, NULL, NULL);
    g_free(file);
    return text;
}

/* "net autodiscovery" off, "net ADDRESS" kept. As all of these: the new text, or NULL without a change */
static char *no_autodiscovery(const char *system, const char *text)
{
    (void)system;
    GRegex *line = g_regex_new("^(?=[ \\t]*net[ \\t]+autodiscovery)", G_REGEX_MULTILINE, 0, NULL);
    char *changed = g_regex_match(line, text, 0, NULL) ? g_regex_replace_literal(line, text, -1, 0, "#", 0, NULL) : NULL;
    g_regex_unref(line);
    return changed;
}

/* pixma's "networking=no" has to be the first setting. Somebody's own settings there are addresses
 * (or that line): then the file stays. */
static char *no_networking(const char *system, const char *text)
{
    (void)system;
    return has_settings(text) ? NULL : g_strconcat("networking=no\n", text, NULL);
}

/* The list of drivers, without those that only know the network and have no address in their own settings */
static char *fewer_drivers(const char *system, const char *text)
{
    static const char *const NETWORK_ONLY[] = { "escl", "dell1600n_net" };
    char **lines = g_strsplit(text, "\n", -1);
    gboolean changed = FALSE;
    for (size_t i = 0; lines[i]; i++) {
        char *word = first_word(lines[i]);
        for (size_t k = 0; k < G_N_ELEMENTS(NETWORK_ONLY); k++) {
            if (strcmp(word, NETWORK_ONLY[k]))
                continue;
            char *name = g_strconcat(word, ".conf", NULL), *own = read_file(system, name);
            if (!has_settings(own)) {
                char *line = g_strconcat("#", lines[i], NULL);
                g_free(lines[i]);
                lines[i] = line;
                changed = TRUE;
            }
            g_free(own);
            g_free(name);
        }
        g_free(word);
    }
    char *joined = changed ? g_strjoinv("\n", lines) : NULL;
    g_strfreev(lines);
    return joined;
}

static const struct {
    const char *name;
    char *(*change)(const char *system, const char *text);
} FILES[] = {
    { "dll.conf", fewer_drivers },
    { "epson2.conf", no_autodiscovery },
    { "epsonds.conf", no_autodiscovery },
    { "kodakaio.conf", no_autodiscovery },
    { "magicolor.conf", no_autodiscovery },
    { "pixma.conf", no_networking },
};

char *scanner_settings(const char *system, const char *own)
{
    gboolean any = FALSE;
    if (g_mkdir_with_parents(own, 0700))
        return NULL;
    for (size_t i = 0; i < G_N_ELEMENTS(FILES); i++) {
        char *text = read_file(system, FILES[i].name);
        char *changed = text ? FILES[i].change(system, text) : NULL;
        char *file = g_build_filename(own, FILES[i].name, NULL);
        /* (written beside it and renamed: a program may be reading the old one) */
        if (changed && g_file_set_contents(file, changed, -1, NULL))
            any = TRUE;
        else
            g_unlink(file);
        g_free(file);
        g_free(changed);
        g_free(text);
    }
    /* The empty entry at the end stands for SANE's own directories */
    return any ? g_strconcat(own, ":", NULL) : NULL;
}

char **scanner_environment(char **env)
{
    const char *set = g_environ_getenv(env, "SANE_CONFIG_DIR");
    if (set && *set)
        return env;
    char *own = g_build_filename(g_get_user_runtime_dir(), "win4wine-sane", NULL);
    char *value = scanner_settings("/etc/sane.d", own);
    if (value)
        env = g_environ_setenv(env, "SANE_CONFIG_DIR", value, TRUE);
    g_free(value);
    g_free(own);
    return env;
}
