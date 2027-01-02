package daclbackup

import (
	"encoding/json"
	"testing"
)

// Paths as both kinds of file have them.
func TestPath(t *testing.T) {
	for literal, want := range map[string]string{
		`"/a/b"`:                         "/a/b",
		`"/a/\u00fc \ud83d\ude00\"\\\n"`: "/a/ü 😀\"\\\n",
		`"/a/bad\udcff\udcfename"`:       "/a/bad\xff\xfename",
		`"\udc80"`:                       "\x80",
		`"/\udcfc\""`:                    "/\xfc\"",
		`"/a\\udcff/\udcFF"`:             `/a\udcff/` + "\xff",
		`"/\ud83d\udc80/\udc80"`:         "/\U0001f480/\x80",
		`"/ü"`:                           "/ü",
	} {
		var line entry
		if err := json.Unmarshal([]byte(`{"path": `+literal+`, "value": "00"}`), &line); err != nil || string(line.Path) != want {
			t.Errorf("%s: %q %v, want %q", literal, line.Path, err, want)
		}
	}
	var line entry
	if json.Unmarshal([]byte(`{"path": 1}`), &line) == nil {
		t.Error("a number is not a path")
	}
}
