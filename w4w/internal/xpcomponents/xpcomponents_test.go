package xpcomponents

import (
	"os"
	"path/filepath"
	"strings"
	"testing"
)

// The tour is copied and linked when it was extracted, and has no dead link when not.
func TestPlanTour(t *testing.T) {
	assets := t.TempDir()
	write := func(name, text string) {
		path := filepath.Join(assets, name)
		if err := os.MkdirAll(filepath.Dir(path), 0o755); err != nil {
			t.Fatal(err)
		}
		if err := os.WriteFile(path, []byte(text), 0o644); err != nil {
			t.Fatal(err)
		}
	}
	write("accessories/syssetup.inf", "[StartMenuGroups]\r\nAccessories = \"Accessories\"\r\n[Accessories]\r\n"+
		"%tour% = tourstart.exe,tourstart.exe,,0,\"tip\"\r\n[Strings]\r\ntour = \"Tour Windows XP\"\r\n")
	plan := func() (string, string) {
		copies, _, items, err := Plan(assets, "/PREFIX", "user")
		if err != nil {
			t.Fatal(err)
		}
		var targets []string
		for _, c := range copies {
			targets = append(targets, c.Targets...)
		}
		return strings.Join(targets, "\n"), LinksInput(items)
	}
	if targets, links := plan(); targets != "" || links != "" {
		t.Errorf("without the tour: %q, %q", targets, links)
	}
	write("tour/tourstart.exe", "")
	write("tour/mmTour/intro.swf", "")
	write("tour/htmlTour/default.htm", "")
	targets, links := plan()
	if want := "/PREFIX/drive_c/windows/syswow64/tourstart.exe\n/PREFIX/drive_c/windows/system32/tourstart.exe\n" +
		"/PREFIX/drive_c/windows/help/Tours/mmTour/intro.swf\n/PREFIX/drive_c/windows/help/Tours/htmlTour/default.htm"; targets != want {
		t.Errorf("targets %q", targets)
	}
	if want := Programs + `\Accessories\Tour Windows XP.lnk` + "\t" + `C:\windows\system32\tourstart.exe` + "\t"; !strings.HasPrefix(links, want) {
		t.Errorf("links %q", links)
	}
}

// Outlook Express goes to the 32-bit folders, with its Start menu item, and leaves out what its
// INF would add to the registry.
func TestPlanX86(t *testing.T) {
	assets := t.TempDir()
	folder := filepath.Join(assets, "accessories")
	if err := os.MkdirAll(folder, 0o755); err != nil {
		t.Fatal(err)
	}
	inf := "[DestinationDirs]\r\nexe = 16422,%DIR%\r\ncommon = 16427,System\r\nsys = 11\r\n" +
		"[DefaultInstall]\r\nCopyFiles = exe,common,sys\r\nAddReg = run\r\n" +
		"[User.Install]\r\nProfileItems = item\r\n" +
		"[exe]\r\nmsimn.exe,,,5\r\n[common]\r\ndirectdb.dll,,,5\r\n[sys]\r\ninetcomm.dll,,,5\r\n" +
		"[run]\r\nHKLM,\"Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce\",\"RunOnceEx\",,\"setup50.exe\"\r\n" +
		"[item]\r\nName = %DIR%, 0x00000001\r\nCmdLine = 16422,%DIR%,msimn.exe\r\n[Strings]\r\nDIR = \"Outlook Express\"\r\n"
	for name, text := range map[string]string{OutlookExpress: inf, "msimn.exe": "", "directdb.dll": "", "inetcomm.dll": ""} {
		if err := os.WriteFile(filepath.Join(folder, name), []byte(text), 0o644); err != nil {
			t.Fatal(err)
		}
	}
	copies, infs, items, err := Plan(assets, "/PREFIX", "user")
	if err != nil {
		t.Fatal(err)
	}
	var targets []string
	for _, c := range copies {
		targets = append(targets, c.Targets...)
	}
	if got, want := strings.Join(targets, "\n"), "/PREFIX/drive_c/Program Files (x86)/Outlook Express/msimn.exe\n"+
		"/PREFIX/drive_c/Program Files (x86)/Common Files/System/directdb.dll\n"+
		"/PREFIX/drive_c/windows/syswow64/inetcomm.dll"; got != want {
		t.Errorf("targets %q", got)
	}
	x86 := `C:\Program Files (x86)\Outlook Express`
	if got, want := LinksInput(items), Programs+`\Outlook Express.lnk`+"\t"+x86+`\msimn.exe`+"\t\t"+x86+"\t\t\n"; got != want {
		t.Errorf("links %q", got)
	}
	if texts := Registry(infs, "user"); len(texts) != 0 {
		t.Errorf("registry %q", texts)
	}
}
