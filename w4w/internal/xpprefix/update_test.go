package xpprefix

import (
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

// install makes a Wine install whose programs write their arguments to a log.
func install(t *testing.T, script string) (wine string, calls func() string) {
	dir := t.TempDir()
	for _, folder := range []string{"bin", "share/wine"} {
		if err := os.MkdirAll(filepath.Join(dir, folder), 0o755); err != nil {
			t.Fatal(err)
		}
	}
	log := filepath.Join(dir, "log")
	write(t, filepath.Join(dir, "bin/wine"), "#!/bin/sh\nprintf '%s\\n' \"$*\" >> '"+log+"'\n"+script+"\n")
	write(t, filepath.Join(dir, "win4wine-patches"), "digest\n")
	inf := filepath.Join(dir, "share/wine/wine.inf")
	write(t, inf, "")
	if err := os.Chtimes(inf, time.Unix(1000, 0), time.Unix(1000, 0)); err != nil {
		t.Fatal(err)
	}
	return filepath.Join(dir, "bin/wine"), func() string {
		data, _ := os.ReadFile(log)
		os.Remove(log)
		return strings.TrimSpace(string(data))
	}
}

func write(t *testing.T, path, text string) {
	if err := os.WriteFile(path, []byte(text), 0o755); err != nil {
		t.Fatal(err)
	}
}

func TestUpdatePrefix(t *testing.T) {
	wine, calls := install(t, "")
	for _, c := range []struct{ name, stamp, build, want string }{
		{"up to date", "1000\n", "digest+media4+inf1000\n", ""},
		{"another wine.inf", "999\n", "digest+media4+inf999\n", "wineboot --init"},
		{"another wine.inf and build", "999\n", "older\n", "wineboot --init"},
		{"another build", "1000\n", "older\n", "wineboot -u"},
		{"built again, and Wine updated the prefix", "1000\n", "digest+media4+inf999\n", "wineboot -u"},
		{"no build known", "1000\n", "", "wineboot -u"},
		{"updates turned off", "disable\n", "digest+media4+inf1000\n", ""},
	} {
		prefix := t.TempDir()
		write(t, filepath.Join(prefix, ".update-timestamp"), c.stamp)
		if c.build != "" {
			write(t, filepath.Join(prefix, ieMarker), c.build)
		}
		done := UpdatePrefix(prefix, wine)
		if got := calls(); got != c.want || done != (c.want != "") {
			t.Errorf("%s: ran %q (%v), want %q", c.name, got, done, c.want)
		}
	}
	// What w4w create does.
	prefix := t.TempDir()
	write(t, filepath.Join(prefix, ".update-timestamp"), "1000\n")
	MarkBuild(prefix, wine)
	if UpdatePrefix(prefix, wine) {
		t.Errorf("a new prefix was updated: %q", calls())
	}
}

func TestHoldShortcuts(t *testing.T) {
	input := filepath.Join(t.TempDir(), "input")
	wine, calls := install(t, "cat >> '"+input+"'")
	save := func(name string) { SaveShortcut(wine, "/prefix", os.Environ(), name, "t", "a", "d", "i", "c") }
	release := HoldShortcuts(wine, "/prefix", os.Environ())
	save("one")
	save("two")
	if got := calls(); got != "" {
		t.Fatalf("ran %q while held", got)
	}
	release()
	if got := calls(); strings.Count(got, "linux-links.exe") != 1 {
		t.Errorf("ran %q", got)
	}
	if data, _ := os.ReadFile(input); string(data) != "one\tt\ta\td\ti\tc\ntwo\tt\ta\td\ti\tc\n" {
		t.Errorf("shortcuts %q", data)
	}
	save("three")
	if got := calls(); strings.Count(got, "linux-links.exe") != 1 {
		t.Errorf("after the release: ran %q", got)
	}
	// Nothing held, nothing run.
	HoldShortcuts(wine, "/prefix", os.Environ())()
	if got := calls(); got != "" {
		t.Errorf("ran %q for no shortcuts", got)
	}
}

// The same patches built again are another build, as they are for Wine, which goes by wine.inf's time.
func TestWineBuild(t *testing.T) {
	wine, _ := install(t, "")
	if build := WineBuild(wine); build != "digest+media4+inf1000" {
		t.Errorf("WineBuild = %q", build)
	}
	inf := filepath.Join(filepath.Dir(filepath.Dir(wine)), "share/wine/wine.inf")
	if err := os.Chtimes(inf, time.Unix(2000, 0), time.Unix(2000, 0)); err != nil {
		t.Fatal(err)
	}
	if build := WineBuild(wine); build != "digest+media4+inf2000" {
		t.Errorf("WineBuild after another build = %q", build)
	}
}
