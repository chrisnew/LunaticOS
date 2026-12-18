package xpprefix

import (
	"testing"

	"win4wine/w4w/internal/xpreg"
)

// XP's shdocvw quotes %MSIEXPLORE% itself: the desktop's Internet icon's
// command must come out with one pair of quotes, or it opens Open With.
func TestIECommandQuotedOnce(t *testing.T) {
	clsid := "{871c5380-42a0-1069-a2ea-08002b30309d}"
	text := "[Reg]\r\nHKCR,\"CLSID\\" + clsid + "\\shell\\OpenHomePage\\Command\",,,\"\"\"%MSIEXPLORE%\"\"\"\r\n"
	keys := xpreg.Convert(text, "shdocvw.dll", []string{clsid}, []xpreg.Rename{ieCommand})
	values, ok := keys.Get(`HKEY_CLASSES_ROOT\CLSID\` + clsid + `\shell\OpenHomePage\Command`)
	if !ok {
		t.Fatalf("no command key in %v", keys.Keys())
	}
	want := `@="\"%ProgramFiles%\\Internet Explorer\\iexplore.exe\""`
	if len(*values) != 1 || (*values)[0] != want {
		t.Fatalf("command = %q, want %q", *values, want)
	}
}
