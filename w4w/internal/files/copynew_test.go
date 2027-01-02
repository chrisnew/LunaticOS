package files

import (
	"os"
	"path/filepath"
	"testing"
)

func TestCopyNew(t *testing.T) {
	dir := t.TempDir()
	source, target := filepath.Join(dir, "a"), filepath.Join(dir, "b")
	if err := os.WriteFile(source, []byte("text"), 0o600); err != nil {
		t.Fatal(err)
	}
	CopyNew(source, target)
	if data, _ := os.ReadFile(target); string(data) != "text" {
		t.Errorf("%q", data)
	}
	if info, _ := os.Stat(target); info.Mode().Perm() != 0o644 {
		t.Errorf("mode %v", info.Mode())
	}
	if all := List(dir); len(all) != 2 {
		t.Errorf("left %q", all)
	}
}
