package extras

import (
	"fmt"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
	"win4wine/w4w/internal/xpprefix"

	"win4wine/w4w/internal/textenc"
	"win4wine/w4w/internal/winerun"
)

// assets is the checkout's extraction of the user's XP media, or "" (the test
// is skipped) when it has not been made.
func assets(t *testing.T, file string) string {
	dir, err := filepath.Abs("../../../.local/assets")
	if err != nil {
		t.Fatal(err)
	}
	if _, err := os.Stat(filepath.Join(dir, file)); err != nil {
		t.Skipf("no %s in %s", file, dir)
	}
	return dir
}

// XP's file search needs shell32's Search Results folder in the desktop's
// namespace (plans/search-companion.md, task 2).
func TestFindRegistry(t *testing.T) {
	text := findRegistry(assets(t, "system32/shell32.dll"))
	explorer := `[HKEY_LOCAL_MACHINE\Software\Microsoft\Windows\CurrentVersion\Explorer`
	for _, want := range []string{
		explorer + `\Desktop\NameSpace\` + docFindFolder + "]\r\n@=\"Search Results Folder\"",
		explorer + `\Desktop\NameSpace\` + computerFindFolder + "]",
		explorer + `\FindExtensions\Static\ShellSearch\0]`,
		`"RunInProcess"="1"`,
	} {
		if !strings.Contains(text, want) {
			t.Errorf("missing %q in:\n%s", want, text)
		}
	}
	// Only those keys: not My Documents' namespace entry, which XP's shell32
	// registers in the same section.
	if strings.Contains(text, "450D8FBA") {
		t.Errorf("My Documents' entry is in:\n%s", text)
	}
}

// Administrative Tools in Control Panel, where XP's consoles are, and none of
// the other folders of its section.
func TestAdminToolsRegistry(t *testing.T) {
	text := strings.Join(adminToolsRegistry(assets(t, "system32/shell32.dll")), "")
	folder := `{D20EA4E1-3957-11d2-A40B-0C5020524153}`
	for _, want := range []string{
		`[HKEY_CLASSES_ROOT\CLSID\` + folder + `\Instance\InitPropertyBag]`, `"TargetSpecialFolder"="0x002f"`,
		`\ControlPanel\NameSpace\` + folder + "]\r\n@=\"Administrative Tools\"",
	} {
		if !strings.Contains(text, want) {
			t.Errorf("missing %q in:\n%s", want, text)
		}
	}
	if strings.Contains(text, "%_SYS_MOD_PATH%") || strings.Contains(text, "%11%") || strings.Contains(text, "0C5020524152") {
		t.Errorf("not only that folder, or a name not filled in:\n%s", text)
	}
}

// scripts/wine-mono.sh installs the version that extras registers, and the
// marker names it, so that a prefix made before it was there gets it.
func TestMono(t *testing.T) {
	script, err := os.ReadFile("../../../scripts/wine-mono.sh")
	if err != nil {
		t.Fatal(err)
	}
	if !strings.Contains(string(script), "\nversion="+monoVersion+"\n") {
		t.Errorf("scripts/wine-mono.sh installs another version than %s", monoVersion)
	}
	// This Wine's own, where its source is.
	if header, err := os.ReadFile("../../../.local/wine-upstream/dlls/mscoree/mscoree_private.h"); err == nil &&
		!strings.Contains(string(header), `#define WINE_MONO_VERSION "`+monoVersion+`"`) {
		t.Errorf("Wine asks for another Wine Mono than %s", monoVersion)
	}
	old := monoDir
	defer func() { monoDir = old }()
	monoDir = t.TempDir()
	if hasMono() {
		t.Error("Wine Mono found in an empty folder")
	}
	support := filepath.Join(monoDir, "wine-mono-"+monoVersion, "support")
	if err := os.MkdirAll(support, 0o777); err != nil {
		t.Fatal(err)
	}
	if err := os.WriteFile(filepath.Join(support, "winemono-support.msi"), nil, 0o666); err != nil {
		t.Fatal(err)
	}
	if !hasMono() {
		t.Error("Wine Mono not found")
	}
}

// A prefix that still disables mscoree in its registry gets it too, and a
// registration that fails is told.
func TestInstallMono(t *testing.T) {
	dir := t.TempDir()
	wine := filepath.Join(dir, "wine")
	for _, c := range []struct {
		code string
		want bool
	}{{"0", true}, {"3", false}} {
		script := "#!/bin/sh\necho \"$WINEDLLOVERRIDES\" >> " + dir + "/env\nexit " + c.code + "\n"
		if err := os.WriteFile(wine, []byte(script), 0o755); err != nil {
			t.Fatal(err)
		}
		if got := installMono(dir, wine); got != c.want {
			t.Errorf("exit %s: %v", c.code, got)
		}
	}
	data, err := os.ReadFile(filepath.Join(dir, "env"))
	if err != nil {
		t.Fatal(err)
	}
	if want := strings.Repeat("mscoree=b;mshtml=\n", 4); string(data) != want {
		t.Errorf("environment %q, not %q", data, want)
	}
}

func TestDirectPlay(t *testing.T) {
	assets := t.TempDir()
	if hasDirectPlay(assets) {
		t.Error("DirectPlay found in an extraction without it")
	}
	if err := os.MkdirAll(filepath.Join(assets, "directplay"), 0o755); err != nil {
		t.Fatal(err)
	}
	for i, name := range directPlay {
		if hasDirectPlay(assets) {
			t.Errorf("DirectPlay taken as complete with %d of %d files", i, len(directPlay))
		}
		if err := os.WriteFile(filepath.Join(assets, "directplay", name), nil, 0o644); err != nil {
			t.Fatal(err)
		}
	}
	if !hasDirectPlay(assets) {
		t.Error("DirectPlay not found")
	}
	text := directPlayRegistry().Text()
	for _, name := range []string{"dplayx", "dpwsockx", "dplaysvr.exe"} {
		if !strings.Contains(text, `"`+name+`"="native,builtin"`) {
			t.Errorf("no override for %s in %s", name, text)
		}
	}
}

// Linux Services: MMC loads our snap-in, and .msc files open in the console
// where it is (plans/mmc.md). The IDs are also in lunaticsvc.c and the console file.
func TestConsole(t *testing.T) {
	text := consoleRegistry().Text()
	for _, want := range []string{
		`[HKEY_CLASSES_ROOT\MSCFile\shell\open\command]` + "\r\n" + `@="\"C:\\xp\\mmc\\mmc.exe\" /32 \"%1\" %*"`,
		`[HKEY_LOCAL_MACHINE\Software\Microsoft\MMC\SnapIns\` + servicesSnapin + `\StandAlone]`,
		`"aclui"="native,builtin"`,
	} {
		if !strings.Contains(text, want) {
			t.Errorf("missing %q in:\n%s", want, text)
		}
	}
	if strings.Contains(text, "CurrentControlSet") {
		t.Errorf("Linux services are not Windows services:\n%s", text)
	}
	console, err := os.ReadFile("../../../xp-explorer/helpers/linux-services.msc")
	if err != nil {
		t.Fatal(err)
	}
	if !strings.Contains(string(console), servicesSnapin) {
		t.Errorf("the console file does not name the snap-in %s", servicesSnapin)
	}
	// A console saved by MMC holds Microsoft's icons as base64 text.
	for _, no := range []string{"<Bitmap", "<Icon"} {
		if strings.Contains(string(console), no) {
			t.Errorf("the console file has %s: write it by hand", no)
		}
	}
	// The other consoles are made from it.
	for _, c := range consoles {
		text := consoleFile(string(console), c.title, c.snapin, c.id, c.state)
		if strings.Contains(text, servicesSnapin) || strings.Contains(text, "Linux") || !strings.Contains(text, ">"+c.title+"<") ||
			strings.Count(text, c.snapin) != 2+min(len(c.state), 1) || !strings.Contains(text, c.state) || strings.Count(text, c.id) != 1 ||
			strings.Count(text, "<Extensions/></Snapin>") != 2 {
			t.Errorf("not a console of its own:\n%s", text)
		}
	}
}

// Certificates: our provider, and the stores that every XP has, for the user and the computer.
func TestRootStoreRegistry(t *testing.T) {
	text := rootStoreRegistry()
	for _, want := range []string{
		`"RootStoreProvider"="C:\\xp\\bin\\lunaticcerts.dll"`,
		`[HKEY_LOCAL_MACHINE\Software\Microsoft\SystemCertificates\Root]`,
		`[HKEY_CURRENT_USER\Software\Microsoft\SystemCertificates\TrustedPublisher]`,
	} {
		if !strings.Contains(text, want) {
			t.Errorf("missing %s in:\n%s", want, text)
		}
	}
}

// Explorer: files can be dropped (180D of the machine's zones 0 to 4, as XP's
// HIVESFT.INF has it), and Send To is in the menus.
func TestDropAndSendTo(t *testing.T) {
	text := registry("en").Text()
	for zone, policy := range []int{0, 0, 0, 1, 1} {
		_, rest, _ := strings.Cut(text, fmt.Sprintf(`Internet Settings\Zones\%d]`, zone))
		section, _, _ := strings.Cut(rest, "[")
		if want := fmt.Sprintf(`"180D"=dword:%08x`, policy); !strings.Contains(section, want) {
			t.Errorf("zone %d: missing %s in:\n%s", zone, want, section)
		}
	}
	if want := `ContextMenuHandlers\Send To]` + "\n" + `@="{7BA4C740`; !strings.Contains(strings.ReplaceAll(text, "\r", ""), want) {
		t.Errorf("missing %s", want)
	}
}

// XP's Event Viewer: our provider, three logs whose sources all have its text,
// and no fourth from the service's Parameters key.
func TestEventLogRegistry(t *testing.T) {
	text := eventLogRegistry()
	for _, want := range []string{
		`"EventLogProvider"="C:\\xp\\bin\\lunaticevents.dll"`,
		`[HKEY_LOCAL_MACHINE\System\CurrentControlSet\Services\Eventlog\Security]`,
		`"ServiceDll"="C:\\windows\\system32\\wevtsvc.dll"`,
		`[-HKEY_LOCAL_MACHINE\System\CurrentControlSet\Services\Eventlog\Parameters]`,
	} {
		if !strings.Contains(text, want) {
			t.Errorf("missing %s in:\n%s", want, text)
		}
	}
}

// Scheduled Tasks: Explorer and Backup get XP's mstask.dll, which lies beside them. The API's
// classes have no path, so that every other program gets Wine's (plans/control-panel.md).
func TestTasks(t *testing.T) {
	text := tasksRegistry().Text()
	for _, want := range []string{
		`[HKEY_CURRENT_USER\Software\Wine\AppDefaults\xp-explorer.exe\DllOverrides]` + "\r\n" + `"mstask"="native,builtin"`,
		`ControlPanel\NameSpace\` + tasksFolder + `]`,
		`"Attributes"=hex:00,00,00,21`,
		`@="C:\\xp\\mstask.dll"`,
	} {
		if !strings.Contains(text, want) {
			t.Errorf("missing %q in:\n%s", want, text)
		}
	}
	for _, api := range []string{`{148BD520`, `{148BD52A`} {
		if want := `CLSID\` + api + `-A2AB-11CE-B11F-00AA00530503}\InprocServer32]` + "\r\n" + `@="mstask.dll"`; !strings.Contains(text, want) {
			t.Errorf("missing %q in:\n%s", want, text)
		}
	}
}

// XP's camera service in place of Wine's of that name, in a 32-bit host, and its folder in
// My Computer (plans/webcam.md).
func TestCamera(t *testing.T) {
	text := cameraRegistry().Text()
	for _, want := range []string{
		`"ImagePath"="C:\\windows\\syswow64\\svchost.exe -k imgsvc"`,
		`Services\StiSvc\Parameters]` + "\r\n" + `"ServiceDll"="C:\\windows\\syswow64\\wiaservc.dll"`,
		`"imgsvc"=hex(7):`, `DelegateFolders\` + camerasFolder + `]`,
	} {
		if !strings.Contains(text, want) {
			t.Errorf("missing %q in:\n%s", want, text)
		}
	}
}

// Backup: what it needs beside it, where the shell finds it, and what it never backs up.
func TestBackup(t *testing.T) {
	t.Setenv("HOME", root())
	text := backupRegistry().Text()
	for _, want := range []string{
		`AppDefaults\ntbackup.exe\DllOverrides]` + "\r\n" + `"comctl32"="native,builtin"` + "\r\n" + `"mstask"="native,builtin"`,
		`Explorer\MyComputer\BackupPath]`,
		`"Linux devices"=hex(7):5a,00,3a,00,5c,00,70,00`,
		// Z: and H: with the checkout's .local
		`"LunaticOS"=hex(7):5a,00,3a,00,5c,00`,
		winerun.HexBytes(textenc.UTF16LEBytes(`H:\.local\* /s`)),
	} {
		if !strings.Contains(strings.ReplaceAll(text, "\\\r\n  ", ""), want) {
			t.Errorf("missing %q in:\n%s", want, text)
		}
	}
}

// Remote Desktop is shown, but its box stays off and grey: nothing answers it.
func TestRemote(t *testing.T) {
	text := remoteRegistry().Text()
	for _, want := range []string{
		`Terminal Server]` + "\r\n" + `"fDenyTSConnections"=dword:00000001`,
		`Policies\Microsoft\Windows NT\Terminal Services]` + "\r\n" + `"fDenyTSConnections"=dword:00000001`,
		`Controls Folder\System\shellex\PropertySheetHandlers\Remote Sessions CPL Extension]`,
	} {
		if !strings.Contains(text, want) {
			t.Errorf("missing %q in:\n%s", want, text)
		}
	}
}

// Web pages get their class where the prefix has none, and keep another program's.
func TestFileTypesWebPages(t *testing.T) {
	const head = "Windows Registry Editor Version 5.00\r\n\r\n"
	got := fileTypesText("", "", head+"[HKEY_CLASSES_ROOT\\.htm]\r\n\"PerceivedType\"=\"text\"\r\n\r\n"+
		"[HKEY_CLASSES_ROOT\\.html]\r\n@=\"FooHTML\"\r\n\r\n[HKEY_CLASSES_ROOT\\htmlfile]\r\n@=\"HTML Document\"\r\n\r\n")
	for _, want := range []string{"[HKEY_CLASSES_ROOT\\.htm]\r\n@=\"htmlfile\"\r\n\"Content Type\"=\"text/html\"\r\n",
		"[HKEY_CLASSES_ROOT\\htmlfile\\DefaultIcon]\r\n@=hex(2):"} {
		if !strings.Contains(got, want) {
			t.Errorf("no %q in %q", want, got)
		}
	}
	for _, not := range []string{`\.html]`, `\htmlfile]`} {
		if strings.Contains(got, not) {
			t.Errorf("%q in %q", not, got)
		}
	}
}

// The marker's lines: the version and Wine build, then our help pages, which
// an older marker has not.
func TestMarkerLines(t *testing.T) {
	checkout, err := filepath.Abs("../../..")
	if err != nil {
		t.Fatal(err)
	}
	t.Setenv("W4W_ROOT", checkout)
	prefix := t.TempDir()
	marker := filepath.Join(prefix, Marker)
	if State(prefix) != "" || pages(prefix) != "" {
		t.Error("a state without a marker")
	}
	for _, c := range [][3]string{{"107 build\n", "107 build", ""}, {"107 build\nhelp 12\n", "107 build", "help 12"}} {
		if err := os.WriteFile(marker, []byte(c[0]), 0o666); err != nil {
			t.Fatal(err)
		}
		if State(prefix) != c[1] || pages(prefix) != c[2] {
			t.Errorf("%q: state %q, pages %q", c[0], State(prefix), pages(prefix))
		}
	}
	if state := pagesState(); !strings.HasPrefix(state, "help ") || strings.Contains(state, "\n") || state != pagesState() {
		t.Errorf("pagesState = %q", state)
	}
}

// Word is switched off as Outlook's editor, unless Outlook's options say something already.
func TestOutlookEditor(t *testing.T) {
	const options = "[Software\\\\Microsoft\\\\Office\\\\10.0\\\\Outlook\\\\Options\\\\"
	for name, userReg := range map[string]string{"no Outlook": "", "no choice": options + "Mail] 1\n#time=1\n\"Other\"=dword:00000001\n\n",
		"another key's": options + "Mail] 1\n\n" + options + "Other] 1\n\"EditorPreference\"=dword:00020001\n"} {
		if text := outlookEditor(userReg); !strings.Contains(text, `"EditorPreference"=dword:00020000`) {
			t.Errorf("%s: %q", name, text)
		}
	}
	if text := outlookEditor(options + "Mail] 1\n#time=1\n\"EditorPreference\"=dword:00020001\n"); text != "" {
		t.Errorf("Word was chosen: %q", text)
	}
}

// The additions count only while Wine has nothing left to update in the prefix.
func TestCurrent(t *testing.T) {
	checkout, err := filepath.Abs("../../..")
	if err != nil {
		t.Fatal(err)
	}
	t.Setenv("W4W_ROOT", checkout)
	install, prefix := t.TempDir(), t.TempDir()
	wine := filepath.Join(install, "bin/wine")
	for path, text := range map[string]string{wine: "", filepath.Join(install, "share/wine/wine.inf"): "",
		filepath.Join(install, "win4wine-patches"): "digest\n"} {
		if err := os.MkdirAll(filepath.Dir(path), 0o755); err != nil {
			t.Fatal(err)
		}
		if err := os.WriteFile(path, []byte(text), 0o755); err != nil {
			t.Fatal(err)
		}
	}
	if err := os.Chtimes(filepath.Join(install, "share/wine/wine.inf"), time.Unix(1000, 0), time.Unix(1000, 0)); err != nil {
		t.Fatal(err)
	}
	for _, c := range []struct {
		marker, stamp string
		want          bool
	}{
		{wanted(wine), "1000", true},
		{wanted(wine), "999", false},
		{wanted(wine), xpprefix.Updating, false},
		{"unfinished", "1000", false},
		{"", "1000", false},
	} {
		for name, text := range map[string]string{Marker: c.marker, ".update-timestamp": c.stamp} {
			if err := os.WriteFile(filepath.Join(prefix, name), []byte(text+"\n"), 0o666); err != nil {
				t.Fatal(err)
			}
		}
		if got := current(prefix, wine); got != c.want {
			t.Errorf("marker %q, time %q: %v", c.marker, c.stamp, got)
		}
	}
}
