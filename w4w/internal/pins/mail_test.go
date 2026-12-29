package pins

import (
	"os"
	"path/filepath"
	"strings"
	"testing"
)

const before = `Windows Registry Editor Version 5.00

[HKEY_LOCAL_MACHINE\Software\Clients\Mail]
@="Microsoft Outlook"

[HKEY_LOCAL_MACHINE\Software\Clients\Mail\Microsoft Outlook\shell\open\command]
@="\"C:\\Office10\\OUTLOOK.EXE\" Outlook:Inbox /recycle"

[HKEY_LOCAL_MACHINE\Software\Clients\Mail\Native Mail Client]
@="Native Mail Client"
"DLLPath"="C:\\windows\\system32\\winemapi.dll"

[HKEY_LOCAL_MACHINE\Software\Clients\Mail\Outlook Express]
"DLLPath"=hex(2):25,00

[HKEY_LOCAL_MACHINE\Software\Clients\Mail\thunderbird]
@="Thunderbird"

[HKEY_LOCAL_MACHINE\Software\Clients\Mail\thunderbird\DefaultIcon]
@="C:\\xp\\linux-apps\\icons\\thunderbird.desktop.ico,0"

[HKEY_LOCAL_MACHINE\Software\Clients\Mail\thunderbird\shell\open\command]
@="\"C:\\xp\\linux-apps\\apps\\thunderbird.exe\" thunderbird"

[HKEY_LOCAL_MACHINE\Software\Clients\Mailbox\Other\shell\open\command]
@="other.exe"

[HKEY_LOCAL_MACHINE\Software\Clients\News]
@="Outlook Express"
`

func TestOutlookOpens(t *testing.T) {
	if !outlookOpens(strings.ReplaceAll(before, "\n", "\r\n")) {
		t.Error("Outlook's program is not found")
	}
	// What the step before 2026-12-29 and Outlook's own start left: a name that opens nothing.
	if outlookOpens("[" + clientsKey + "\\Mail]\n@=\"Microsoft Outlook\"\n\n[" + clientsKey + "\\Mail\\Microsoft Outlook\\Protocols]\n@=\"\"\n") {
		t.Error("a name without a program opens")
	}
}

func TestOutlookKeys(t *testing.T) {
	prefix := t.TempDir()
	write := func(path, text string) {
		path = filepath.Join(prefix, path)
		os.MkdirAll(filepath.Dir(path), 0o755)
		if err := os.WriteFile(path, []byte(text), 0o644); err != nil {
			t.Fatal(err)
		}
	}
	app := func(folder string) string {
		return `[Software\\Wow6432Node\\Microsoft\\Windows\\CurrentVersion\\App Paths\\OUTLOOK.EXE] 1795466706` +
			"\n#time=1dd7b8b859a8f06\n" + `@="C:\\Program Files (x86)\\` + folder + `\\OUTLOOK.EXE"` + "\n\n[Other] 1\n"
	}
	if got := outlookKeys(prefix); got != nil {
		t.Errorf("without a registry: %q", got)
	}
	write("system.reg", app("Office12"))
	if got := outlookKeys(prefix); got != nil {
		t.Errorf("another Outlook: %q", got)
	}
	write("system.reg", app("Office10"))
	write("drive_c/Program Files (x86)/Common Files/System/Mapi/1033/MSMAPI32.DLL", "")
	got := strings.Join(outlookKeys(prefix), "\n")
	for _, want := range []string{
		`"DLLPathEx"="C:\\Program Files (x86)\\Common Files\\System\\MAPI\\1033\\msmapi32.dll"`,
		`@="\"C:\\Program Files (x86)\\Office10\\OUTLOOK.EXE\" Outlook:Inbox /recycle"`,
	} {
		if !strings.Contains(got, want) {
			t.Errorf("no %s in\n%s", want, got)
		}
	}
}
