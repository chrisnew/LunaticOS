package extras

import (
	"os"
	"path/filepath"
	"strings"
	"testing"
)

// "My Documents" in Send To has mydocs.dll's class, and none of the DLL's others,
// which change My Documents itself.
func TestSendToRegistry(t *testing.T) {
	text := strings.Join(sendToRegistry(assets(t, "system32/mydocs.dll")), "")
	for _, want := range []string{
		`[HKEY_CLASSES_ROOT\.mydocs]` + "\r\n" + `@="CLSID\\` + documentsClass + `"`,
		`[HKEY_CLASSES_ROOT\CLSID\` + documentsClass + `\shellex\DropHandler]`,
		`[HKEY_CLASSES_ROOT\CLSID\` + documentsClass + `\InProcServer32]`,
		`@="C:\\xp\\xp-explorer.exe,-103"`,
		`[HKEY_CLASSES_ROOT\CLSID\` + mailSendTo + "]\r\n" + `"NeverShowExt"=""`,
		`[HKEY_CLASSES_ROOT\CLSID\` + desktopSendTo + "]\r\n" + `"NeverShowExt"=""`,
	} {
		if !strings.Contains(text, want) {
			t.Errorf("missing %q in:\n%s", want, text)
		}
	}
	for _, other := range []string{"450D8FBA", "ECF03A33", "4a7ded0a"} {
		if strings.Contains(strings.ToLower(text), strings.ToLower(other)) {
			t.Errorf("%s is in:\n%s", other, text)
		}
	}
}

// The entries are made once: one that the user deleted stays away, and what the
// user put there stays.
func TestSendToFiles(t *testing.T) {
	media := assets(t, "system32/mydocs.dll")
	prefix := t.TempDir()
	t.Setenv("USER", "tester")
	folder := filepath.Join(prefix, "drive_c/users/tester/AppData/Roaming/Microsoft/Windows/SendTo")
	if err := os.MkdirAll(folder, 0o777); err != nil {
		t.Fatal(err)
	}
	// XP's sendmail.dll makes its two files when it is registered.
	wine := filepath.Join(t.TempDir(), "wine")
	script := "#!/bin/sh\ncase \"$*\" in *sendmail.dll*) touch '" + folder + "/Desktop.DeskLink' '" + folder + "/Mail.MAPIMail';; esac\n"
	if err := os.WriteFile(wine, []byte(script), 0o777); err != nil {
		t.Fatal(err)
	}
	check := func(want ...string) {
		t.Helper()
		names := fileNames(folder)
		for _, name := range want {
			if !names[name] {
				t.Errorf("no %s in %v", name, names)
			}
		}
		if len(names) != len(want) {
			t.Errorf("%v, want %v", names, want)
		}
	}
	installSendTo(media, prefix, wine, "en")
	check("Desktop.DeskLink", "Mail.MAPIMail", "My Documents.mydocs")
	os.Remove(filepath.Join(folder, "Mail.MAPIMail"))
	os.Remove(filepath.Join(folder, "My Documents.mydocs"))
	os.WriteFile(filepath.Join(folder, "Notepad.lnk"), nil, 0o666)
	installSendTo(media, prefix, wine, "en")
	check("Desktop.DeskLink", "Notepad.lnk")
}
