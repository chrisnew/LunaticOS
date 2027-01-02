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
	write(t, filepath.Join(dir, "bin/wineserver"), "#!/bin/sh\n")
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

// stamped is a prefix with these two records ("" for none), and a reader of them.
func stamped(t *testing.T, stamp, build string) (prefix string, read func() (string, string)) {
	prefix = t.TempDir()
	if stamp != "" {
		write(t, timestampFile(prefix), stamp)
	}
	if build != "" {
		write(t, filepath.Join(prefix, buildMarker), build)
	}
	return prefix, func() (string, string) {
		one, _ := os.ReadFile(timestampFile(prefix))
		other, _ := os.ReadFile(filepath.Join(prefix, buildMarker))
		return string(one), string(other)
	}
}

func TestUpdatePrefix(t *testing.T) {
	// The stand-in notes what Wine would find while it updates.
	wine, calls := install(t, `cp "$WINEPREFIX/.update-timestamp" "$WINEPREFIX/during"`)
	const build = "digest+media4+inf1000\n"
	for _, c := range []struct {
		name, stamp, build string
		stale, outdated    bool
		after              string
	}{
		{"up to date", "1000\n", build, false, false, "1000\n"},
		{"another wine.inf", "999\n", "digest+media4+inf999\n", true, true, "1000\n"},
		{"another wine.inf and build", "999\n", "older\n", true, true, "1000\n"},
		{"another build", "1000\n", "older\n", false, true, "1000\n"},
		{"built again, and Wine updated the prefix", "1000\n", "digest+media4+inf999\n", false, true, "1000\n"},
		{"no build known", "1000\n", "", false, true, "1000\n"},
		{"no time", "", build, true, true, "1000\n"},
		{"an update that was cut off", Updating + "\n", "digest+media4+inf999\n", true, true, "1000\n"},
		{"cut off before the time was written", Updating + "\n", build, true, true, "1000\n"},
		{"updates turned off", "disable\n", build, false, false, "disable\n"},
		{"updates turned off, another build", "disable\n", "older\n", false, true, "disable\n"},
	} {
		prefix, read := stamped(t, c.stamp, c.build)
		if got := Stale(prefix, wine); got != c.stale {
			t.Errorf("%s: Stale = %v", c.name, got)
		}
		want := ""
		if c.outdated {
			want = "wineboot --init --update"
		}
		done := UpdatePrefix(prefix, wine)
		if got := calls(); got != want || done != c.outdated {
			t.Errorf("%s: ran %q (%v), want %q", c.name, got, done, want)
		}
		if during, _ := os.ReadFile(filepath.Join(prefix, "during")); c.outdated && string(during) != Updating+"\n" {
			t.Errorf("%s: during the update the time was %q", c.name, during)
		}
		if stamp, marker := read(); stamp != c.after || marker != build {
			t.Errorf("%s: left %q and %q", c.name, stamp, marker)
		}
		if UpdatePrefix(prefix, wine) {
			t.Errorf("%s: updated twice: %q", c.name, calls())
		}
	}
	// What w4w create does.
	prefix, _ := stamped(t, "1000\n", "")
	MarkBuild(prefix, wine)
	if UpdatePrefix(prefix, wine) {
		t.Errorf("a new prefix was updated: %q", calls())
	}
}

// An update that does not get to its end counts as none.
func TestUpdatePrefixFails(t *testing.T) {
	wine, _ := install(t, "exit 3")
	prefix, read := stamped(t, "999\n", "older\n")
	func() {
		defer func() {
			if recover() == nil {
				t.Error("no error")
			}
		}()
		UpdatePrefix(prefix, wine)
	}()
	if stamp, marker := read(); stamp != Updating+"\n" || marker != "older\n" {
		t.Errorf("left %q and %q", stamp, marker)
	}
	if !Stale(prefix, wine) {
		t.Error("counts as done")
	}
}

// What an update that was cut off left half-written goes with the next one, and nothing else.
func TestUpdatePrefixRemovesLeftovers(t *testing.T) {
	wine, _ := install(t, "")
	for stamp, kept := range map[string]bool{Updating + "\n": false, "999\n": true} {
		prefix, _ := stamped(t, stamp, "older\n")
		windows := filepath.Join(prefix, "drive_c/windows")
		if err := os.MkdirAll(filepath.Join(windows, "system32/drivers"), 0o755); err != nil {
			t.Fatal(err)
		}
		left := []string{"system32/dll1A.tmp", "system32/drivers/dllEA4E.tmp"}
		others := []string{"system32/dllhost.tmp", "system32/dll1A.dll", "dll12345.tmp", "SET1.tmp"}
		for _, name := range append(left, others...) {
			write(t, filepath.Join(windows, name), "")
		}
		UpdatePrefix(prefix, wine)
		exists := func(name string) bool { _, err := os.Stat(filepath.Join(windows, name)); return err == nil }
		for _, name := range left {
			if exists(name) != kept {
				t.Errorf("after %q: %s there: %v", stamp, name, !kept)
			}
		}
		for _, name := range others {
			if !exists(name) {
				t.Errorf("after %q: %s removed", stamp, name)
			}
		}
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
