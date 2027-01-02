package wineinstall

import (
	"os"
	"path/filepath"
	"testing"

	"win4wine/w4w/internal/winerun"
)

func write(t *testing.T, path, text string) {
	t.Helper()
	if err := os.MkdirAll(filepath.Dir(path), 0o777); err != nil {
		t.Fatal(err)
	}
	if err := os.WriteFile(path, []byte(text), 0o666); err != nil {
		t.Fatal(err)
	}
}

func link(t *testing.T, target, path string) {
	t.Helper()
	if err := os.MkdirAll(filepath.Dir(path), 0o777); err != nil {
		t.Fatal(err)
	}
	if err := os.Symlink(target, path); err != nil {
		t.Fatal(err)
	}
}

func read(path string) string {
	data, _ := os.ReadFile(path)
	return string(data)
}

// fakeProc is an empty /proc, and no patience.
func fakeProc(t *testing.T) string {
	oldProc, oldPatience := proc, patience
	proc, patience = t.TempDir(), 0
	t.Cleanup(func() { proc, patience = oldProc, oldPatience })
	return proc
}

func TestTake(t *testing.T) {
	running := fakeProc(t)
	dir := filepath.Join(t.TempDir(), "wine-install")
	if !Take(dir) {
		t.Error("nothing waits, and it is not done")
	}
	write(t, dir+"/bin/wine", "one")
	write(t, dir+"/bin/wineserver", "")
	write(t, dir+"-old/bin/wine", "zero")
	write(t, dir+".next/bin/wine", "two")
	for name, maps := range map[string]string{
		"its wineserver":                 "55e0-55f0 r-xp 00000000 00:2c 77 " + dir + "/bin/wineserver\n",
		"its wineserver, since replaced": "55e0-55f0 r-xp 00000000 00:2c 77 " + dir + "/bin/wineserver (deleted)\n",
	} {
		write(t, running+"/12/maps", "7f00-7f10 rw-p 00000000 00:00 0\n"+maps)
		if Take(dir) || read(dir+"/bin/wine") != "one" || read(dir+".next/bin/wine") != "two" {
			t.Errorf("%s: taken away from it", name)
		}
	}
	// Another install's wineserver, and a program that outlived its own.
	write(t, running+"/12/maps", "55e0-55f0 r-xp 0 00:2c 77 /elsewhere/bin/wineserver\n55e0-55f0 r-xp 0 00:2c 77 "+dir+"/bin/wine\n")
	if !Take(dir) || read(dir+"/bin/wine") != "two" || read(dir+"-old/bin/wine") != "one" {
		t.Error("not taken")
	}
	if _, err := os.Stat(dir + ".next"); err == nil {
		t.Error("it still waits")
	}
	// A cut between the two renames: no install, and the next one waits.
	write(t, dir+".next/bin/wine", "three")
	os.RemoveAll(dir)
	if !Take(dir) || read(dir+"/bin/wine") != "three" || read(dir+"-old/bin/wine") != "one" {
		t.Error("not taken after a cut")
	}
	// One that is not complete does not count (wine/build.sh names it .next last).
	write(t, dir+".next/share/wine/wine.inf", "")
	if !Take(dir) || read(dir+"/bin/wine") != "three" {
		t.Error("took half an install")
	}
}

func TestSessionRuns(t *testing.T) {
	running := fakeProc(t)
	link(t, "/home/x/win4wine/.local/bridge/wm", running+"/10/exe")
	link(t, "/other/.local/bridge/supervisor", running+"/11/exe")
	if SessionRuns("/home/x/win4wine") {
		t.Error("no supervisor of this checkout runs")
	}
	link(t, "/home/x/win4wine/.local/bridge/supervisor (deleted)", running+"/12/exe")
	if !SessionRuns("/home/x/win4wine") {
		t.Error("a supervisor runs whose file was built again")
	}
}

// Without a wineserver's lock a prefix is free, also with a file left from one.
func TestPrefixInUse(t *testing.T) {
	prefix := t.TempDir()
	if PrefixInUse(prefix) || PrefixInUse(prefix+"/none") {
		t.Error("in use")
	}
	dir := winerun.ServerDir(prefix)
	write(t, dir+"/lock", "")
	t.Cleanup(func() { os.RemoveAll(dir) })
	if PrefixInUse(prefix) {
		t.Error("in use, by a file alone")
	}
}
