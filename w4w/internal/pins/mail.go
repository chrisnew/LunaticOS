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
	// Wine's own (wine.inf): winemapi.dll, without a program to open.
	nativeClient = "Native Mail Client"
)

// mailClients is what Software\Clients\Mail holds before this run.
type mailClients struct {
	programs []string // Windows mail programs, with a DLL or a program to open: they stay
	stale    []string // ours from an earlier run, and Wine's: they go
	current  string   // the machine's standard mail program
	opens    bool     // Outlook has its program to open
	repair   []string // .reg lines that give Outlook 2002 its registration back
	keepUser bool     // the user's own choice is one of the programs
}

// standard is the mail program for the Start menu's "E-mail", OURS being the
// Linux one ("" without one). A Windows program that is the standard stays it:
// its setup or the user made it so.
func (m mailClients) standard(ours string) string {
	if containsFold(m.programs, m.current) {
		return m.current
	}
	if ours != "" {
		return ours
	}
	if containsFold(m.programs, outlook) {
		return outlook
	}
	return ""
}

// regString is S inside the quotes of a .reg file.
func regString(s string) string {
	return strings.ReplaceAll(strings.ReplaceAll(s, `\`, `\\`), `"`, `\"`)
}

// readMail reads the registered mail programs of PREFIX.
func readMail(base []string, prefix, wine string) mailClients {
	env := winerun.Env(base, "WINEPREFIX="+prefix, "WINEDEBUG=-all")
	temp, err := os.MkdirTemp("", "tmp")
	must(err)
	defer os.RemoveAll(temp)
	// wine.inf makes the key Clients; regedit would wait for an OK without it.
	export := filepath.Join(temp, "clients-before.reg")
	xputil.Run(env, false, 0, wine, `C:\windows\syswow64\regedit.exe`, "/E", winerun.WindowsPath(export), clientsKey)
	data, _ := os.ReadFile(export)
	m := parseMail(strings.TrimPrefix(textenc.UTF16LEReplace(data), "\ufeff"))
	if !m.opens {
		m.repair = outlookKeys(prefix)
		if m.repair != nil && !containsFold(m.programs, outlook) {
			m.programs = append(m.programs, outlook)
		}
	}
	// reg query writes the console's code page, so its output is only searched.
	var out strings.Builder
	winerun.Run(winerun.Opts{Env: env, Stdout: &out, Stderr: winerun.Discard}, wine, "reg", "query",
		`HKCU\Software\Clients\Mail`, "/ve")
	for _, line := range pystr.SplitLines(out.String()) {
		if _, value, ok := strings.Cut(line, "REG_SZ"); ok && containsFold(m.programs, pystr.Strip(value)) {
			m.keepUser = true
		}
	}
	return m
}

// parseMail sorts the mail programs in regedit's export of Software\Clients.
func parseMail(export string) mailClients {
	var m mailClients
	var names []string
	ours, windows := map[string]bool{}, map[string]bool{}
	root := strings.ToLower(clientsKey + `\Mail`)
	name, sub, inside := "", "", false
	for _, line := range pystr.SplitLines(export) {
		if strings.HasPrefix(line, "[") {
			key := strings.TrimSuffix(strings.TrimPrefix(line, "["), "]")
			inside = strings.EqualFold(key, root) || strings.HasPrefix(strings.ToLower(key), root+`\`)
			if name, sub = "", ""; inside && len(key) > len(root) {
				name, sub, _ = strings.Cut(key[len(root)+1:], `\`)
				sub = strings.ToLower(sub)
				if !containsFold(names, name) {
					names = append(names, name)
				}
			}
			continue
		}
		if inside && name != "" && sub == "" && strings.HasPrefix(line, `"DLLPath`) {
			windows[name] = true
		}
		value, ok := strings.CutPrefix(line, "@=")
		if !inside || !ok {
			continue
		}
		switch {
		case name == "":
			m.current = strings.NewReplacer(`\\`, `\`, `\"`, `"`).Replace(strings.Trim(value, `"`))
		case sub == "defaulticon":
			ours[name] = strings.HasPrefix(strings.ToLower(value), strings.ToLower(`"`+regString(icons)+`\\`))
		case sub == `shell\open\command`:
			windows[name] = true
			m.opens = m.opens || strings.EqualFold(name, outlook)
		}
	}
	for _, n := range names {
		if ours[n] || strings.EqualFold(n, nativeClient) {
			m.stale = append(m.stale, n)
		} else if windows[n] {
			m.programs = append(m.programs, n)
		}
	}
	return m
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
	mapi, _ := filepath.Glob(filepath.Join(prefix, "drive_c/Program Files (x86)/Common Files/System/M[Aa][Pp][Ii]/*/MSMAPI32.DLL"))
	key := clientsKey + `\Mail\` + outlook
	lines := []string{"[" + key + "]", `@="` + outlook + `"`, `"DLLPath"="mapi32.dll"`,
		`"MSIComponentID"="{FF1D0740-D227-11D1-A4B0-006008AF820E}"`}
	if len(mapi) > 0 {
		folder := `C:\Program Files (x86)\Common Files\System\MAPI\` + filepath.Base(filepath.Dir(mapi[0]))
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
