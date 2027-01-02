/* The shells a session can start, and the environment its Wine programs run in (session/shells.h). */
#include "shells.h"

#include "scanners.h"

#include <string.h>
#include <sys/stat.h>

const Shell SHELLS[] = {
    { "xp", "xp-shell.json", "xp-explorer", "C:\\xp\\xp-explorer.exe", { "stage", NULL },
      "xp-splash", true, NULL, NULL, "session.json" },
    { "reactos", "reactos-shell.json", "ros-explorer", "C:\\ros\\ros-explorer.exe", { "reactos", "stage" },
      NULL, true, "reactos", "reactos", "reactos-session.json" },
    /* Experimental: Windows 7's x64 explorer (w4w win7, not taken: dormant). */
    { "win7", "win7-shell.json", "w7-explorer", "C:\\w7\\w7-explorer.exe", { "win7", "stage" },
      "greeter/w7-splash.py", true, "win7", "win7", "win7-session.json" },
};
const size_t SHELL_COUNT = G_N_ELEMENTS(SHELLS);

const Shell *shell_find(const char *key)
{
    /* LunaticOS: upstream's other shells stay in the code, but only XP runs
     * (plans/upstream-sync-2026-12-13.md, D4). */
    for (size_t i = 0; key && i < SHELL_COUNT; i++)
        if (!strcmp(SHELLS[i].key, key) && !strcmp(key, "xp"))
            return &SHELLS[i];
    return NULL;
}

PrefixState prefix_state(const char *wine, const char *prefix)
{
    char *bin = g_path_get_dirname(wine), *root = g_path_get_dirname(bin);
    char *inf = g_build_filename(root, "share/wine/wine.inf", NULL);
    char *file = g_build_filename(prefix, ".update-timestamp", NULL), *text = NULL;
    struct stat info;
    bool found = g_file_get_contents(file, &text, NULL, NULL);
    PrefixState state = PREFIX_CURRENT;
    if (found && g_str_has_prefix(text, "disable:w4w-update"))
        state = PREFIX_CUT_OFF;
    else if (!stat(inf, &info) && (!found || (!g_str_has_prefix(text, "disable") &&
                                              g_ascii_strtoll(text, NULL, 10) != (gint64)info.st_mtime)))
        state = PREFIX_OUTDATED;
    g_free(text);
    g_free(file);
    g_free(inf);
    g_free(root);
    g_free(bin);
    return state;
}

char **session_variables(char **env)
{
    env = g_environ_unsetenv(env, "WIN4WINE_SESSION_VARIABLES");
    GString *names = g_string_new(NULL);
    for (size_t i = 0; env[i]; i++) {
        const char *end = strchr(env[i], '=');
        if (end && end != env[i])
            g_string_append_printf(names, "%s%.*s", names->len ? ";" : "", (int)(end - env[i]), env[i]);
    }
    env = g_environ_setenv(env, "WIN4WINE_SESSION_VARIABLES", names->str, TRUE);
    g_string_free(names, TRUE);
    return env;
}

char **shell_environment(char **env, const Shell *shell, const char *wine, const char *prefix, const char *locale,
                         const char *settings)
{
    /* WIN4WINE_EXTERNAL_SHELL is the opt-in of win4wine's Wine changes: without
     * it a program gets Wine's own behaviour (no Windows 7 Basic frames, for one).
     * No winemenubuilder: for each link an installer saves on the desktop it
     * writes a Linux launcher (NAME.desktop) beside it, into the prefix's
     * Desktop folder, which the shell shows as a desktop item of its own.
     * mscoree stays Wine's: .NET 5 and later bring their own runtime, but Wine
     * loads its IL-only assemblies through it. Only creating and updating a
     * prefix run without it (w4w), as registering it offers Wine Mono.
     * No Gecko. In XP's prefix the registry disables mshtml (for
     * every program but iexplore.exe, which gets XP's): an override here would
     * beat it and leave Internet Explorer 6 without its HTML engine. */
    char *overrides = g_strdup_printf("explorer=b;%s=n;%suxtheme=b;winemenubuilder.exe=d", shell->module,
                                      strcmp(shell->module, "xp-explorer") ? "mshtml=;" : "");
    env = g_environ_setenv(env, "WINEPREFIX", prefix, TRUE);
    env = g_environ_setenv(env, "WIN4WINE_EXTERNAL_SHELL", "1", TRUE);
    env = g_environ_setenv(env, "WINEDLLOVERRIDES", overrides, TRUE);
    g_free(overrides);
    /* Wine's explorer.exe hands folder windows to the shell's own explorer. */
    if (shell->folders)
        env = g_environ_setenv(env, "WIN4WINE_FOLDER_SHELL", shell->command, TRUE);
    /* The proxy draws ReactOS's Alt+Tab window instead of XP's. */
    if (shell->switcher)
        env = g_environ_setenv(env, "WIN4WINE_SWITCHER", shell->switcher, TRUE);
    /* Wine leaves ReactOS's own controls to it (Start button, dialogs); with
     * Windows 7's shell the XP shell's taskbar replacements are left out and
     * the Windows 7 changes apply (patches 0120 to 0137). */
    if (shell->name)
        env = g_environ_setenv(env, "WIN4WINE_SHELL", shell->name, TRUE);
    /* Windows' settings dialogs change the Linux system through this helper (Wine patch 0213). */
    env = g_environ_setenv(env, "WIN4WINE_SETTINGS", settings, TRUE);
    /* The prefix decides its architecture; the recovery prefix takes Wine's default. */
    env = g_environ_unsetenv(env, "WINEARCH");
    /* "wine" in the session's prefix must be this Wine, not another one in
     * PATH, which would update the prefix to its own version. */
    char *directory = g_path_get_dirname(wine);
    const char *old = g_environ_getenv(env, "PATH");
    char *joined = old && *old ? g_strconcat(directory, ":", old, NULL) : g_strdup(directory);
    env = g_environ_setenv(env, "PATH", joined, TRUE);
    g_free(joined);
    g_free(directory);
    /* Wine derives its user locale and ANSI code page from the Unix locale.
     * A Japanese XP shell expects Japanese formats and code page 932 even
     * when the Linux session itself runs in another locale. */
    if (locale && *locale) {
        env = g_environ_setenv(env, "LANG", locale, TRUE);
        env = g_environ_setenv(env, "LC_ALL", locale, TRUE);
    }
    /* Looking for scanners takes 2 seconds instead of 8. */
    env = scanner_environment(env);
    return session_variables(env);
}
