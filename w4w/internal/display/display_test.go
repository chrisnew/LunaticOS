package display

import (
	"os"
	"path/filepath"
	"reflect"
	"strings"
	"testing"

	"win4wine/w4w/internal/exit"
	"win4wine/w4w/internal/testkit"
	"win4wine/w4w/internal/xpprefix"
)

// run is `w4w display ARGS` in a prefix with MARKER and a stand-in wine:
// its status and the `reg add` values it wrote (name: data).
func run(t *testing.T, marker string, args ...string) (int, map[string]string, []string) {
	t.Helper()
	prefix := t.TempDir()
	if err := os.WriteFile(filepath.Join(prefix, marker), []byte("{}"), 0o666); err != nil {
		t.Fatal(err)
	}
	wine := testkit.Install(t, t.TempDir())
	xpprefix.MarkBuild(prefix, wine.Path)
	wine.Reset(t)
	t.Setenv("WINEPREFIX", prefix)
	t.Setenv("WINE", wine.Path)
	status := exit.Run("w4w display", func() int { return Main(args) })
	values := map[string]string{}
	var order []string
	for _, call := range wine.Calls(t) {
		if testkit.Value(call.Args, "/v") == "" && len(call.Args) == 1 && call.Args[0] == "--version" {
			continue // which build it is
		}
		name := testkit.Value(call.Args, "/v")
		values[name] = testkit.Value(call.Args, "/d")
		order = append(order, name)
	}
	return status, values, order
}

// --font-rendering is written only when given.
func TestFontRenderingExplicitOnly(t *testing.T) {
	for _, c := range []struct {
		args []string
		want []string
	}{{nil, nil}, {[]string{"--font-rendering", "xp"}, []string{"N"}}, {[]string{"--font-rendering", "wine"}, []string{"Y"}}} {
		status, values, order := run(t, "xp-shell.json", c.args...)
		if status != 0 {
			t.Fatalf("%q: status %d", c.args, status)
		}
		var writes []string
		for _, name := range order {
			if name == "AntialiasFakeBoldOrItalic" {
				writes = append(writes, values[name])
			}
		}
		if !reflect.DeepEqual(writes, c.want) {
			t.Errorf("%q: %q", c.args, writes)
		}
		if _, ok := values["FontSmoothing"]; ok {
			t.Errorf("%q: FontSmoothing written", c.args)
		}
	}
}

// --font-smoothing writes what XP's Display Properties write.
func TestFontSmoothing(t *testing.T) {
	for _, c := range []struct {
		option, kind string
	}{{"", ""}, {"standard", "1"}, {"cleartype", "2"}} {
		var args []string
		if c.option != "" {
			args = []string{"--font-smoothing", c.option}
		}
		status, values, _ := run(t, "xp-shell.json", args...)
		if status != 0 {
			t.Fatalf("%q: status %d", args, status)
		}
		want := map[string]string{}
		if c.option != "" {
			want = map[string]string{"FontSmoothing": "2", "FontSmoothingType": c.kind, "FontSmoothingOrientation": "1"}
		}
		if !reflect.DeepEqual(values, want) {
			t.Errorf("%q: %v", args, values)
		}
	}
}

// Only XP's shell takes --font-smoothing.
func TestFontSmoothingXPOnly(t *testing.T) {
	for _, marker := range []string{"reactos-shell.json", "win7-shell.json", "win2k-shell.json"} {
		status, values, _ := run(t, marker, "--font-smoothing", "cleartype")
		if status == 0 || len(values) != 0 {
			t.Errorf("%s: status %d, %v", marker, status, values)
		}
	}
}

// --wpf-rendering writes WPF's own switch, and only when given.
func TestWPFRendering(t *testing.T) {
	for _, c := range []struct {
		option, value string
	}{{"", ""}, {"software", "1"}, {"hardware", "0"}} {
		var args []string
		want := map[string]string{}
		if c.option != "" {
			args = []string{"--wpf-rendering", c.option}
			want["DisableHWAcceleration"] = c.value
		}
		status, values, _ := run(t, "xp-shell.json", args...)
		if status != 0 || !reflect.DeepEqual(values, want) {
			t.Errorf("%q: status %d, %v", args, status, values)
		}
	}
	if status, values, _ := run(t, "xp-shell.json", "--wpf-rendering", "gpu"); status == 0 || len(values) != 0 {
		t.Errorf("gpu: status %d, %v", status, values)
	}
}

// A prefix of another Wine build is updated, once, before the first setting.
func TestUpdatesFirst(t *testing.T) {
	prefix := t.TempDir()
	if err := os.WriteFile(filepath.Join(prefix, "xp-shell.json"), []byte("{}"), 0o666); err != nil {
		t.Fatal(err)
	}
	wine := testkit.Install(t, t.TempDir())
	t.Setenv("WINEPREFIX", prefix)
	t.Setenv("WINE", wine.Path)
	for _, want := range []string{"wineboot reg reg reg", "reg reg reg"} {
		if status := exit.Run("w4w display", func() int { return Main([]string{"--dpi", "96"}) }); status != 0 {
			t.Fatalf("status %d", status)
		}
		var programs []string
		for _, call := range wine.Calls(t) {
			if call.Program == "wine" && call.Args[0] != "--version" {
				programs = append(programs, call.Args[0])
			}
		}
		if got := strings.Join(programs, " "); got != want {
			t.Errorf("ran %q, want %q", got, want)
		}
		wine.Reset(t)
	}
}

// --theme luna names the theme's own Bliss.bmp: XP overwrites Wallpaper1.bmp with any JPEG chosen later.
func TestLunaWallpaper(t *testing.T) {
	t.Setenv("LC_ALL", "C.UTF-8")
	prefix := t.TempDir()
	web := filepath.Join(prefix, "drive_c/windows/Web/Wallpaper")
	if got := blissPath(prefix); !strings.HasSuffix(got, `\Microsoft\Wallpaper1.bmp`) {
		t.Errorf("without Bliss.bmp: %s", got)
	}
	if err := os.MkdirAll(web, 0o777); err != nil {
		t.Fatal(err)
	}
	if err := os.WriteFile(filepath.Join(web, "Bliss.bmp"), nil, 0o666); err != nil {
		t.Fatal(err)
	}
	if got := blissPath(prefix); got != `C:\windows\Web\Wallpaper\Bliss.bmp` {
		t.Errorf("with Bliss.bmp: %s", got)
	}
}
