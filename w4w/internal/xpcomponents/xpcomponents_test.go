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
