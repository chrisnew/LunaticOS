package winerun

import (
	"os"
	"path/filepath"
	"testing"
)

func testPrefix(t *testing.T, systems ...string) string {
	prefix := t.TempDir()
	for _, system := range systems {
		if err := os.MkdirAll(filepath.Join(prefix, "drive_c/windows", system), 0o777); err != nil {
			t.Fatal(err)
		}
	}
	return prefix
}

func TestView(t *testing.T) {
	wow, plain := testPrefix(t, "system32", "syswow64"), testPrefix(t, "system32")
	for _, c := range [][2]string{
		{`C:\windows\syswow64\regsvr32.exe`, `C:\windows\system32\regsvr32.exe`},
		{`C:\windows\syswow64\regedit.exe`, `C:\windows\regedit.exe`},
		{`"ServiceDll"="C:\\windows\\SysWOW64\\wiaservc.dll"`, `"ServiceDll"="C:\\windows\\system32\\wiaservc.dll"`},
		{`[HKEY_LOCAL_MACHINE\Software\Wow6432Node\Microsoft\WAB]`, `[HKEY_LOCAL_MACHINE\Software\Microsoft\WAB]`},
		{`"C:\\Program Files (x86)\\Outlook Express"`, `"C:\\Program Files\\Outlook Express"`},
		{`D:\syswow64x\Wow6432Nodes`, `D:\syswow64x\Wow6432Nodes`},
	} {
		if got := View(plain, c[0]); got != c[1] {
			t.Errorf("32-bit: %s became %s, not %s", c[0], got, c[1])
		}
		// The 64-bit prefix gets exactly what the code says.
		if got := View(wow, c[0]); got != c[0] {
			t.Errorf("WoW64: %s became %s", c[0], got)
		}
	}
	// A prefix that is still to be made is no 32-bit one.
	if Is32(filepath.Join(plain, "none")) || Is32("") || Is32(wow) || !Is32(plain) {
		t.Error("Is32")
	}
	if got := Systems(plain); len(got) != 1 || got[0] != plain+"/drive_c/windows/system32" {
		t.Error(got)
	}
	if got := Systems(wow); len(got) != 2 || got[0] != wow+"/drive_c/windows/syswow64" {
		t.Error(got)
	}
	if got := ProgramFiles(wow); len(got) != 2 || got[0] != wow+"/drive_c/Program Files (x86)" {
		t.Error(got)
	}
}
