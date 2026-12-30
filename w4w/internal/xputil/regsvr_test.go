package xputil

import (
	"os"
	"path/filepath"
	"reflect"
	"strings"
	"testing"
)

// fakeWine is a program that writes its arguments to a log, a line each run,
// and then runs SCRIPT; the function returns the lines so far.
func fakeWine(t *testing.T, script string) (string, func() []string) {
	dir := t.TempDir()
	wine, log := filepath.Join(dir, "wine"), filepath.Join(dir, "log")
	text := "#!/bin/sh\nprintf '%s\\n' \"$*\" >> '" + log + "'\n" + script + "\n"
	if err := os.WriteFile(wine, []byte(text), 0o755); err != nil {
		t.Fatal(err)
	}
	return wine, func() []string {
		data, _ := os.ReadFile(log)
		return strings.Fields(strings.ReplaceAll(strings.ReplaceAll(string(data), " ", "_"), "\n", " "))
	}
}

func TestJoinReg(t *testing.T) {
	a := regHeader + "\r\n\r\n[HKEY_CURRENT_USER\\A]\r\n\"x\"=\"1\""
	b := regHeader + "\r\n\r\n[-HKEY_CURRENT_USER\\B]\r\n"
	got := JoinReg(a, b)
	if strings.Count(got, regHeader) != 1 || !strings.HasPrefix(got, regHeader+"\r\n") {
		t.Errorf("not one header, at the start:\n%q", got)
	}
	// Each text's keys on lines of their own, in the same order.
	var keys []string
	for _, line := range strings.Split(got, "\r\n") {
		if line != "" && line != regHeader {
			keys = append(keys, line)
		}
	}
	if want := []string{`[HKEY_CURRENT_USER\A]`, `"x"="1"`, `[-HKEY_CURRENT_USER\B]`}; !reflect.DeepEqual(keys, want) {
		t.Errorf("lines = %q, want %q", keys, want)
	}
}

func TestRegisterDLLs(t *testing.T) {
	const tool = `C:\windows\syswow64\regsvr32.exe_/s_`
	for _, c := range []struct {
		name, script string
		dlls, calls  []string
		failed       []string
	}{
		{"none", "", nil, []string{}, nil},
		{"all at once", "", []string{"a.dll", "b.dll"}, []string{tool + "a.dll_b.dll"}, nil},
		{"one by one after a failure", `case "$*" in *b.dll*) exit 3;; esac`, []string{"a.dll", "b.dll", "c.dll"},
			[]string{tool + "a.dll_b.dll_c.dll", tool + "a.dll", tool + "b.dll", tool + "c.dll"}, []string{"b.dll"}},
		{"a single one is not tried twice", "exit 3", []string{"a.dll"}, []string{tool + "a.dll"}, []string{"a.dll"}},
	} {
		wine, calls := fakeWine(t, c.script)
		var failed []string
		RegisterDLLs(os.Environ(), wine, func(dll string, code int) {
			if code != 3 {
				t.Errorf("%s: status %d", c.name, code)
			}
			failed = append(failed, dll)
		}, c.dlls...)
		if got := calls(); !reflect.DeepEqual(got, c.calls) {
			t.Errorf("%s: ran %q, want %q", c.name, got, c.calls)
		}
		if !reflect.DeepEqual(failed, c.failed) {
			t.Errorf("%s: failed %q, want %q", c.name, failed, c.failed)
		}
	}
}
