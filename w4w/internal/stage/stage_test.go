package stage

import (
	"fmt"
	"os"
	"path/filepath"
	"reflect"
	"syscall"
	"testing"
)

// Quick Launch gets Show Desktop under the name of the prefix's language.
func TestQuickLaunchLanguage(t *testing.T) {
	for _, c := range []struct{ config, want string }{
		{`{"language": "de"}`, "Desktop anzeigen.scf"},
		{`{"language": "en"}`, "Show Desktop.scf"},
		{`{}`, "デスクトップの表示.scf"},
		{`{"language": "fr"}`, "Show Desktop.scf"},
	} {
		prefix := t.TempDir()
		if err := os.WriteFile(filepath.Join(prefix, "xp-shell.json"), []byte(c.config), 0o666); err != nil {
			t.Fatal(err)
		}
		StageQuickLaunch(prefix)
		files, err := filepath.Glob(filepath.Join(prefix, "drive_c/users/*/AppData/Roaming/Microsoft/Internet Explorer/Quick Launch/*.scf"))
		if err != nil {
			t.Fatal(err)
		}
		var names []string
		for _, f := range files {
			names = append(names, filepath.Base(f))
		}
		if !reflect.DeepEqual(names, []string{c.want}) {
			t.Errorf("%s: %q, want %q", c.config, names, c.want)
		}
	}
}

// A Quick Launch folder that is there already is the user's: nothing is added.
func TestQuickLaunchKept(t *testing.T) {
	prefix := t.TempDir()
	StageQuickLaunch(prefix)
	files, _ := filepath.Glob(filepath.Join(prefix, "drive_c/users/*/AppData/Roaming/Microsoft/Internet Explorer/Quick Launch/*"))
	if len(files) != 1 {
		t.Fatalf("%q", files)
	}
	if err := os.Remove(files[0]); err != nil {
		t.Fatal(err)
	}
	StageQuickLaunch(prefix)
	if again, _ := filepath.Glob(filepath.Join(filepath.Dir(files[0]), "*")); len(again) != 0 {
		t.Errorf("added to the user's folder: %q", again)
	}
}

// Only our own disabled mscoree goes; what the user set stays.
func TestDisablesMscoree(t *testing.T) {
	for value, want := range map[string]bool{`"mscoree"=""`: true, `"mscoree"="native"`: false, `"mshtml"=""`: false} {
		prefix := t.TempDir()
		text := "WINE REGISTRY Version 2\n\n[Software\\\\Wine\\\\DllOverrides] 1700000000\n#time=1da\n" + value + "\n"
		if err := os.WriteFile(filepath.Join(prefix, "user.reg"), []byte(text), 0o666); err != nil {
			t.Fatal(err)
		}
		if got := disablesMscoree(prefix); got != want {
			t.Errorf("%s: %v, want %v", value, got, want)
		}
	}
}

// The burner of the last session is forgotten, and nothing else of the file.
func TestForgetRecorder(t *testing.T) {
	const key = `[Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\CD Burning`
	before := "WINE REGISTRY Version 2\n\n" + key + "] 1767000000\n#time=1dc\n"
	after := "\"Other\"=\"\xe4\"\n\n" + key + `\\Drives\\Volume{1}] 1767000000` + "\n\"CD Recorder Drive\"=\"kept\"\n\"Drive Type\"=dword:00000002\n"
	value := `"CD Recorder Drive"="\\\\?\\Volume{1}\\"` + "\n"
	prefix := t.TempDir()
	path := filepath.Join(prefix, "user.reg")
	ForgetRecorder(prefix) // no file yet
	if _, err := os.Stat(path); err == nil {
		t.Fatal("user.reg was made")
	}
	for _, text := range []string{before + value + after, before + after} {
		if err := os.WriteFile(path, []byte(text), 0o640); err != nil {
			t.Fatal(err)
		}
		old, err := os.Stat(path)
		if err != nil {
			t.Fatal(err)
		}
		ForgetRecorder(prefix)
		got, err := os.ReadFile(path)
		if err != nil {
			t.Fatal(err)
		}
		if string(got) != before+after {
			t.Errorf("%q, want %q", got, before+after)
		}
		info, err := os.Stat(path)
		if err != nil {
			t.Fatal(err)
		}
		if info.Mode() != old.Mode() {
			t.Errorf("mode %v, want %v", info.Mode(), old.Mode())
		}
		if text == before+after && !os.SameFile(old, info) {
			t.Error("written although there was nothing to forget")
		}
	}
	if files, _ := os.ReadDir(prefix); len(files) != 1 {
		t.Errorf("%d files left, want 1", len(files))
	}
}

// A running wineserver holds the registry: the file is left alone.
func TestForgetRecorderWineRunning(t *testing.T) {
	prefix := t.TempDir()
	info, err := os.Stat(prefix)
	if err != nil {
		t.Fatal(err)
	}
	st := info.Sys().(*syscall.Stat_t)
	server := fmt.Sprintf("/tmp/.wine-%d/server-%x-%x", os.Getuid(), uint64(st.Dev), uint64(st.Ino))
	if err := os.MkdirAll(server, 0o700); err != nil {
		t.Fatal(err)
	}
	defer os.RemoveAll(server)
	if err := os.WriteFile(filepath.Join(server, "socket"), nil, 0o600); err != nil {
		t.Fatal(err)
	}
	text := recorderSection + " 1\n" + recorderValue + "\"x\"\n"
	path := filepath.Join(prefix, "user.reg")
	if err := os.WriteFile(path, []byte(text), 0o600); err != nil {
		t.Fatal(err)
	}
	ForgetRecorder(prefix)
	if got, _ := os.ReadFile(path); string(got) != text {
		t.Errorf("changed to %q", got)
	}
}
