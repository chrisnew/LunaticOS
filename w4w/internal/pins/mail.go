package pins

import (
	"os"
	"path/filepath"
	"regexp"
	"strings"

	"win4wine/w4w/internal/pystr"
	"win4wine/w4w/internal/textenc"
	"win4wine/w4w/internal/winerun"
	"win4wine/w4w/internal/xputil"
)

const (
	clientsKey = `HKEY_LOCAL_MACHINE\Software\Clients`
	outlook    = "Microsoft Outlook"
)

// regString is S inside the quotes of a .reg file.
func regString(s string) string {
	return strings.ReplaceAll(strings.ReplaceAll(s, `\`, `\\`), `"`, `\"`)
}

// repairMail is the .reg lines that give Outlook 2002 its registration back,
// if it has no program to open. Which program is the standard one is
// session/linux-clients.c's part.
func repairMail(base []string, prefix, wine string) []string {
	env := winerun.Env(base, "WINEPREFIX="+prefix, "WINEDEBUG=-all")
	temp, err := os.MkdirTemp("", "tmp")
	must(err)
	defer os.RemoveAll(temp)
	// wine.inf makes the key Clients; regedit would wait for an OK without it.
	export := filepath.Join(temp, "clients-before.reg")
	xputil.Run(env, false, 0, wine, `C:\windows\syswow64\regedit.exe`, "/E", winerun.WindowsPath(export), clientsKey)
	data, _ := os.ReadFile(export)
	if outlookOpens(strings.TrimPrefix(textenc.UTF16LEReplace(data), "\ufeff")) {
		return nil
	}
	return outlookKeys(prefix)
}

// outlookOpens is whether regedit's export of Software\Clients has Outlook's
// program to open.
func outlookOpens(export string) bool {
	command := "[" + clientsKey + `\Mail\` + outlook + `\shell\open\command]`
	inside := false
	for _, line := range pystr.SplitLines(export) {
		if strings.HasPrefix(line, "[") {
			inside = strings.EqualFold(line, command)
		} else if inside && strings.HasPrefix(line, "@=") {
			return true
		}
	}
	return false
}

var outlookPath = regexp.MustCompile(`(?im)^\[Software\\\\(?:Wow6432Node\\\\)?Microsoft\\\\Windows\\\\CurrentVersion\\\\App Paths\\\\outlook\.exe\][^\[]*?^@="((?:[^"\\]|\\.)*)"`)

// outlookKeys gives an installed Outlook 2002 back what Office's setup wrote
// for it into Software\Clients\Mail (the Registry table of its MSI). Until
// 2026-12-29 every run of this step deleted it. Outlook itself enters only its
// name at a start, without the program to open and without DLLPathEx, by which
// other programs find its MAPI. Nil without Outlook 2002.
func outlookKeys(prefix string) []string {
	data, err := os.ReadFile(filepath.Join(prefix, "system.reg"))
	if err != nil {
		return nil
	}
	found := outlookPath.FindSubmatch(data)
	if found == nil || !strings.Contains(strings.ToLower(string(found[1])), `\\office10\\`) {
		return nil
	}
	exe := string(found[1]) // escaped already
	mapi, _ := filepath.Glob(filepath.Join(winerun.ProgramFiles(prefix)[0], "Common Files/System/M[Aa][Pp][Ii]/*/MSMAPI32.DLL"))
	key := clientsKey + `\Mail\` + outlook
	lines := []string{"[" + key + "]", `@="` + outlook + `"`, `"DLLPath"="mapi32.dll"`,
		`"MSIComponentID"="{FF1D0740-D227-11D1-A4B0-006008AF820E}"`}
	if len(mapi) > 0 {
		folder := winerun.View(prefix, `C:\Program Files (x86)\Common Files\System\MAPI\`) + filepath.Base(filepath.Dir(mapi[0]))
		lines = append(lines, `"DLLPathEx"="`+regString(folder+`\msmapi32.dll`)+`"`)
	}
	return append(lines, "",
		"["+key+`\shell\open\command]`, `@="\"`+exe+`\" Outlook:Inbox /recycle"`, "",
		"["+key+`\Protocols\mailto]`, `@="URL:MailTo Protocol"`, `"EditFlags"=hex:02,00,00,00`, `"URL Protocol"=""`, "",
		"["+key+`\Protocols\mailto\DefaultIcon]`, `@="\"`+exe+`\",7"`, "",
		"["+key+`\Protocols\mailto\shell\open\command]`, `@="\"`+exe+`\" -c IPM.Note /m \"%1\""`, "",
		"["+key+`\Envelope\CLSID]`, `@="{0006F01A-0000-0000-C000-000000000046}"`, "",
		"["+key+`\Envelope\CurVer]`, `@="Outlook.Envelope.10"`, "")
}
