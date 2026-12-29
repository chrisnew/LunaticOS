package pins

import (
	"os"
	"path/filepath"
	"reflect"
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

func TestParseMail(t *testing.T) {
	m := parseMail(strings.ReplaceAll(before, "\n", "\r\n"))
	if m.current != outlook || !m.opens || !reflect.DeepEqual(m.programs, []string{outlook, "Outlook Express"}) ||
		!reflect.DeepEqual(m.stale, []string{nativeClient, "thunderbird"}) {
		t.Errorf("parseMail = %+v", m)
	}
	// What the old step and Outlook's own start left: a name that opens nothing.
	m = parseMail("[" + clientsKey + "\\Mail]\n@=\"Microsoft Outlook\"\n\n[" + clientsKey + "\\Mail\\Microsoft Outlook\\Protocols]\n")
	if m.current != outlook || m.opens || m.programs != nil || m.stale != nil {
		t.Errorf("parseMail of the remains = %+v", m)
	}
}

func TestStandard(t *testing.T) {
	const express = "Outlook Express"
	both := []string{express, outlook}
	for _, c := range []struct {
		current, ours string
		programs      []string
		want          string
	}{
		{outlook, "thunderbird", both, outlook},
		{express, "thunderbird", both, express},
		{"thunderbird", "thunderbird", both, "thunderbird"},
		{"thunderbird", "", both, outlook}, // uninstalled
		{nativeClient, "", both[:1], ""},   // it has no program to open
		{outlook, "", nil, ""},
		{"", "", nil, ""},
	} {
		if got := (mailClients{programs: c.programs, current: c.current}).standard(c.ours); got != c.want {
			t.Errorf("%q, %q, %q: standard = %q, want %q", c.current, c.ours, c.programs, got, c.want)
		}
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
