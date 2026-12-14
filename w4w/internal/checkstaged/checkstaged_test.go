package checkstaged

import "testing"

func TestPatchID(t *testing.T) {
	for _, c := range []struct{ file, id, name string }{
		{"0123-a.patch", "0123", "a"},
		{"L0001-a-b.patch", "L0001", "a-b"},
		{"U0002-winmm-midi.patch", "U0002", "winmm-midi"},
	} {
		if id, name := PatchID(c.file); id != c.id || name != c.name {
			t.Errorf("PatchID(%q) = %q, %q; want %q, %q", c.file, id, name, c.id, c.name)
		}
	}
}

func TestNewNameOK(t *testing.T) {
	for file, want := range map[string]bool{
		"L0001-a.patch":          true,
		"U0012-winmm-midi.patch": true,
		"0251-a.patch":           false,
		"0001.patch":             false,
		"L001-a.patch":           false,
		"L0001-.patch":           false,
		"L0001-Foo.patch":        false,
		"X0001-a.patch":          false,
	} {
		if got := NewNameOK(file); got != want {
			t.Errorf("NewNameOK(%q) = %v, want %v", file, got, want)
		}
	}
}
