package extras

import (
	"os"
	"path/filepath"
	"strings"
	"testing"
)

// assets is the checkout's extraction of the user's XP media, or "" (the test
// is skipped) when it has not been made.
func assets(t *testing.T, file string) string {
	dir, err := filepath.Abs("../../../.local/assets")
	if err != nil {
		t.Fatal(err)
	}
	if _, err := os.Stat(filepath.Join(dir, file)); err != nil {
		t.Skipf("no %s in %s", file, dir)
	}
	return dir
}

// XP's file search needs shell32's Search Results folder in the desktop's
// namespace (plans/search-companion.md, task 2).
func TestFindRegistry(t *testing.T) {
	text := findRegistry(assets(t, "system32/shell32.dll"))
	explorer := `[HKEY_LOCAL_MACHINE\Software\Microsoft\Windows\CurrentVersion\Explorer`
	for _, want := range []string{
		explorer + `\Desktop\NameSpace\` + docFindFolder + "]\r\n@=\"Search Results Folder\"",
		explorer + `\Desktop\NameSpace\` + computerFindFolder + "]",
		explorer + `\FindExtensions\Static\ShellSearch\0]`,
		`"RunInProcess"="1"`,
	} {
		if !strings.Contains(text, want) {
			t.Errorf("missing %q in:\n%s", want, text)
		}
	}
	// Only those keys: not My Documents' namespace entry, which XP's shell32
	// registers in the same section.
	if strings.Contains(text, "450D8FBA") {
		t.Errorf("My Documents' entry is in:\n%s", text)
	}
}
