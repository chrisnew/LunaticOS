/* What Security Center (lunaticwsc.c), Automatic Updates (lunaticwu.c) and the alerts in the notification area
 * (xptray.c) share: the state that the Linux helper "security" reads
 * (session/security.c) and the user's choices in the registry. */
#include "linuxhelper.h"

#define SECURITY_HELPER L"C:\\xp\\bin\\security"
#define SECURITY_KEY L"Software\\win4wine\\Security"
/* Broadcast when the user's choices change, so that the alerts are looked at again. */
#define SECURITY_MESSAGE L"win4wine-security-settings"

/* The user's choices, "Flags" in SECURITY_KEY, as XP's window has them: what someone
 * watches themselves ("NOT MONITORED"), and the ticks of "Change the way Security
 * Center alerts me". Without the value there is no tick. */
#define FLAG_OWN_VIRUS 0x01000000
#define FLAG_OWN_FIREWALL 0x02000000
#define FLAG_ALERT_VIRUS 0x00010000
#define FLAG_ALERT_FIREWALL 0x00020000
#define FLAG_ALERT_UPDATES 0x00040000
#define FLAG_ALERTS (FLAG_ALERT_VIRUS | FLAG_ALERT_FIREWALL | FLAG_ALERT_UPDATES)
#define FLAGS (FLAG_OWN_VIRUS | FLAG_OWN_FIREWALL | FLAG_ALERTS)

#define VIRUS_ON 1
#define VIRUS_UP_TO_DATE 2
#define UPDATES_OFF 1
#define UPDATES_NOTIFY 2
#define UPDATES_DOWNLOAD 3
#define UPDATES_ON 4

/* The helper's numbers; NOT_THERE for a firewall or an antivirus that is not installed. */
enum { NOT_THERE = -1 };
struct security { int firewall, updates, virus; };

static inline DWORD security_flags(void)
{
    DWORD flags = 0, size = sizeof(flags);

    RegGetValueW(HKEY_CURRENT_USER, SECURITY_KEY, L"Flags", RRF_RT_REG_DWORD, NULL, &flags, &size);
    return flags & FLAGS;
}

static inline int security_number(const char *reply, const char *key)
{
    size_t length = strlen(key);

    for (; reply && *reply; reply = strchr(reply, '\n') ? strchr(reply, '\n') + 1 : NULL)
        if (!strncmp(reply, key, length) && reply[length] == '=') return atoi(reply + length + 1);
    return NOT_THERE;
}

static inline BOOL read_security(struct security *state)
{
    struct request request = {.length = 0};
    char reply[512];

    add_line(&request, "op", L"status");
    if (run_helper_at(SECURITY_HELPER, &request, reply, sizeof(reply), HELPER_MS)) return FALSE;
    state->firewall = security_number(reply, "firewall");
    state->updates = security_number(reply, "updates");
    state->virus = security_number(reply, "virus");
    return TRUE;
}

/* When the files last changed in which the firewall and the updates are switched on:
 * looking at them starts nothing. LAST holds the times; TRUE when they differ from it. */
#define SECURITY_FILES 2

static inline BOOL security_files_changed(FILETIME last[SECURITY_FILES])
{
    static const WCHAR *const files[SECURITY_FILES] = { L"Z:\\etc\\ufw\\ufw.conf", L"Z:\\etc\\apt\\apt.conf.d" };
    BOOL differs = FALSE;

    for (int i = 0; i < SECURITY_FILES; i++)
    {
        WIN32_FILE_ATTRIBUTE_DATA data;

        if (!GetFileAttributesExW(files[i], GetFileExInfoStandard, &data)) ZeroMemory(&data, sizeof(data));
        if (CompareFileTime(&last[i], &data.ftLastWriteTime)) differs = TRUE;
        last[i] = data.ftLastWriteTime;
    }
    return differs;
}
