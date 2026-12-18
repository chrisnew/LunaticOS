package stage

import (
	"os"
	"path/filepath"
	"strings"
	"testing"

	"win4wine/w4w/internal/testkit"
	"win4wine/w4w/internal/textenc"
	"win4wine/w4w/internal/winerun"
)

type userDirsCase struct {
	t                     *testing.T
	home, prefix, profile string
	config, bin           string
}

// newUserDirsCase makes a home folder, a prefix with an empty profile and an
// empty PATH; DIRS, if not empty, is written as user-dirs.dirs.
func newUserDirsCase(t *testing.T, dirs string) *userDirsCase {
	root := t.TempDir()
	c := &userDirsCase{t: t, home: filepath.Join(root, "home"), prefix: filepath.Join(root, "home/.local/prefix"),
		bin: filepath.Join(root, "bin")}
	c.profile = filepath.Join(c.prefix, "drive_c/users", winerun.LoginName())
	c.config = filepath.Join(c.home, ".config/user-dirs.dirs")
	for _, dir := range []string{c.profile, c.bin, filepath.Dir(c.config)} {
		c.mkdir(dir)
	}
	t.Setenv("HOME", c.home)
	t.Setenv("XDG_CONFIG_HOME", filepath.Join(c.home, ".config"))
	t.Setenv("PATH", c.bin)
	if dirs != "" {
		c.write(c.config, dirs)
	}
	return c
}

func (c *userDirsCase) mkdir(path string) {
	if err := os.MkdirAll(path, 0o777); err != nil {
		c.t.Fatal(err)
	}
}

func (c *userDirsCase) write(path, text string) {
	c.mkdir(filepath.Dir(path))
	if err := os.WriteFile(path, []byte(text), 0o666); err != nil {
		c.t.Fatal(err)
	}
}

// link is where the profile folder NAME links to, "" if it is no link.
func (c *userDirsCase) link(name string) string {
	target, err := os.Readlink(filepath.Join(c.profile, name))
	if err != nil {
		return ""
	}
	return target
}

func (c *userDirsCase) exists(path string) bool {
	_, err := os.Lstat(path)
	return err == nil
}

const standardDirs = `# written by xdg-user-dirs-update
XDG_DESKTOP_DIR="$HOME/Desktop"
XDG_DOWNLOAD_DIR="$HOME/Downloads"
XDG_TEMPLATES_DIR="$HOME/Templates"
XDG_PUBLICSHARE_DIR="$HOME/Public"
XDG_DOCUMENTS_DIR="$HOME/Documents"
XDG_MUSIC_DIR="$HOME/Music"
XDG_PICTURES_DIR="$HOME/Pictures"
XDG_VIDEOS_DIR="$HOME/Videos"
`

var standardNames = []string{"Desktop", "Downloads", "Templates", "Public", "Documents", "Music", "Pictures", "Videos"}

func (c *userDirsCase) makeStandard() {
	for _, name := range standardNames {
		c.mkdir(filepath.Join(c.home, name))
	}
}

// Without user-dirs.dirs and without xdg-user-dirs-update nothing changes.
func TestUserDirsNothing(t *testing.T) {
	c := newUserDirsCase(t, "")
	c.makeStandard()
	StageUserDirs(c.prefix)
	entries, err := os.ReadDir(c.profile)
	if err != nil || len(entries) != 0 {
		t.Errorf("profile: %v %v, want empty", entries, err)
	}
}

// Without user-dirs.dirs, xdg-user-dirs-update writes it (and the folders).
func TestUserDirsUpdate(t *testing.T) {
	c := newUserDirsCase(t, "")
	marker := filepath.Join(c.home, "ran")
	c.write(filepath.Join(c.bin, "xdg-user-dirs-update"), "#!/bin/sh\necho >> \"$HOME/ran\"\n"+
		"/bin/mkdir -p \"$HOME/Pictures\" \"$XDG_CONFIG_HOME\"\n"+
		"echo 'XDG_PICTURES_DIR=\"$HOME/Pictures\"' > \"$XDG_CONFIG_HOME/user-dirs.dirs\"\n")
	if err := os.Chmod(filepath.Join(c.bin, "xdg-user-dirs-update"), 0o755); err != nil {
		t.Fatal(err)
	}
	StageUserDirs(c.prefix)
	StageUserDirs(c.prefix)
	if got := c.link("Pictures"); got != filepath.Join(c.home, "Pictures") {
		t.Errorf("Pictures links to %q", got)
	}
	if data, _ := os.ReadFile(marker); string(data) != "\n" {
		t.Errorf("xdg-user-dirs-update ran %d times, want once", strings.Count(string(data), "\n"))
	}
}

// Missing profile folders become links; Templates and Public never do.
func TestUserDirsLinks(t *testing.T) {
	c := newUserDirsCase(t, standardDirs)
	c.makeStandard()
	StageUserDirs(c.prefix)
	for _, name := range []string{"Desktop", "Downloads", "Documents", "Music", "Pictures", "Videos"} {
		if got := c.link(name); got != filepath.Join(c.home, name) {
			t.Errorf("%s links to %q", name, got)
		}
	}
	for _, name := range []string{"Templates", "Public"} {
		if c.exists(filepath.Join(c.profile, name)) {
			t.Errorf("%s made in the profile", name)
		}
	}
}

// A real profile folder's files move into the Linux folder; our own
// desktop.ini is dropped, not moved.
func TestUserDirsMove(t *testing.T) {
	c := newUserDirsCase(t, standardDirs)
	c.makeStandard()
	pictures := filepath.Join(c.profile, "Pictures")
	c.write(filepath.Join(pictures, "a.jpg"), "a")
	c.mkdir(filepath.Join(pictures, "Screenshots"))
	var ours string
	for _, f := range specialFolders {
		if f.relative == "users/{user}/Pictures" {
			ours = f.ini(pictures, winerun.LoginName())
		}
	}
	c.write(filepath.Join(pictures, "desktop.ini"), ours)
	StageUserDirs(c.prefix)
	if got := c.link("Pictures"); got != filepath.Join(c.home, "Pictures") {
		t.Fatalf("Pictures links to %q", got)
	}
	for _, name := range []string{"a.jpg", "Screenshots"} {
		if !c.exists(filepath.Join(c.home, "Pictures", name)) {
			t.Errorf("%s not moved", name)
		}
	}
	if c.exists(filepath.Join(c.home, "Pictures/desktop.ini")) {
		t.Errorf("our desktop.ini moved")
	}
}

// A desktop.ini that is not ours is the user's: it moves like any file.
func TestUserDirsOtherIni(t *testing.T) {
	c := newUserDirsCase(t, standardDirs)
	c.makeStandard()
	c.write(filepath.Join(c.profile, "Pictures/desktop.ini"), "[.ShellClassInfo]\r\nIconIndex=3\r\n")
	StageUserDirs(c.prefix)
	if data, err := os.ReadFile(filepath.Join(c.home, "Pictures/desktop.ini")); err != nil || !strings.Contains(string(data), "IconIndex=3") {
		t.Errorf("the user's desktop.ini: %q %v", data, err)
	}
}

// A name in both folders (in any case) leaves that folder as it is, and only that one.
func TestUserDirsBoth(t *testing.T) {
	c := newUserDirsCase(t, standardDirs)
	c.makeStandard()
	c.write(filepath.Join(c.profile, "Pictures/A.jpg"), "profile")
	c.write(filepath.Join(c.profile, "Pictures/b.jpg"), "profile")
	c.write(filepath.Join(c.home, "Pictures/a.jpg"), "home")
	c.write(filepath.Join(c.profile, "Music/c.mp3"), "profile")
	StageUserDirs(c.prefix)
	if got := c.link("Pictures"); got != "" {
		t.Errorf("Pictures links to %q, want a real folder", got)
	}
	for _, name := range []string{"A.jpg", "b.jpg"} {
		if !c.exists(filepath.Join(c.profile, "Pictures", name)) {
			t.Errorf("Pictures/%s moved", name)
		}
	}
	if c.exists(filepath.Join(c.home, "Pictures/b.jpg")) {
		t.Errorf("b.jpg moved")
	}
	if got := c.link("Music"); got != filepath.Join(c.home, "Music") || !c.exists(filepath.Join(c.home, "Music/c.mp3")) {
		t.Errorf("Music links to %q", got)
	}
}

// A profile folder that is a link already stays as it is, wherever it points.
func TestUserDirsLinkKept(t *testing.T) {
	c := newUserDirsCase(t, standardDirs)
	c.makeStandard()
	elsewhere := filepath.Join(c.home, "elsewhere")
	c.mkdir(elsewhere)
	if err := os.Symlink(elsewhere, filepath.Join(c.profile, "Pictures")); err != nil {
		t.Fatal(err)
	}
	if err := os.Symlink(filepath.Join(c.home, "gone"), filepath.Join(c.profile, "Music")); err != nil {
		t.Fatal(err)
	}
	StageUserDirs(c.prefix)
	if got := c.link("Pictures"); got != elsewhere {
		t.Errorf("Pictures links to %q", got)
	}
	if got := c.link("Music"); got != filepath.Join(c.home, "gone") {
		t.Errorf("Music links to %q", got)
	}
}

// Values that are no usable folder are skipped.
func TestUserDirsSkipped(t *testing.T) {
	c := newUserDirsCase(t, `XDG_DESKTOP_DIR="$HOME"
XDG_DOCUMENTS_DIR="$HOME/"
XDG_PICTURES_DIR="$HOME/missing"
XDG_MUSIC_DIR="$HOME/file"
XDG_VIDEOS_DIR="$HOME/.local/prefix/drive_c"
XDG_DOWNLOAD_DIR="Downloads"
`)
	c.makeStandard()
	c.write(filepath.Join(c.home, "file"), "")
	StageUserDirs(c.prefix)
	for _, name := range []string{"Desktop", "Documents", "Pictures", "Music", "Videos", "Downloads"} {
		if c.exists(filepath.Join(c.profile, name)) {
			t.Errorf("%s made in the profile (%q)", name, c.link(name))
		}
	}
}

// A folder that holds the prefix is skipped too (no loop through the link).
func TestUserDirsAncestor(t *testing.T) {
	c := newUserDirsCase(t, `XDG_PICTURES_DIR="$HOME/.local"`+"\n")
	StageUserDirs(c.prefix)
	if c.exists(filepath.Join(c.profile, "Pictures")) {
		t.Errorf("Pictures links to %q", c.link("Pictures"))
	}
}

// The file's quoting: blanks around =, escapes, absolute paths.
func TestUserDirsParse(t *testing.T) {
	c := newUserDirsCase(t, "  XDG_PICTURES_DIR = \"$HOME/My \\\"Pics\\\"\"\nXDG_MUSIC_DIR=\""+
		"/srv/music\"\nXDG_MUSIC_DIRX=\"$HOME/x\"\n")
	text, _ := os.ReadFile(c.config)
	if got, ok := xdgValue(string(text), "XDG_PICTURES_DIR"); !ok || got != filepath.Join(c.home, `My "Pics"`) {
		t.Errorf("XDG_PICTURES_DIR: %q %v", got, ok)
	}
	if got, ok := xdgValue(string(text), "XDG_MUSIC_DIR"); !ok || got != "/srv/music" {
		t.Errorf("XDG_MUSIC_DIR: %q %v", got, ok)
	}
	if got, ok := xdgValue(string(text), "XDG_VIDEOS_DIR"); ok {
		t.Errorf("XDG_VIDEOS_DIR: %q", got)
	}
}

// A second run changes nothing.
func TestUserDirsAgain(t *testing.T) {
	c := newUserDirsCase(t, standardDirs)
	c.makeStandard()
	c.write(filepath.Join(c.profile, "Desktop/x.lnk"), "x")
	StageUserDirs(c.prefix)
	before, _ := os.ReadDir(c.profile)
	StageUserDirs(c.prefix)
	after, _ := os.ReadDir(c.profile)
	if len(before) != len(after) || c.link("Desktop") != filepath.Join(c.home, "Desktop") ||
		!c.exists(filepath.Join(c.home, "Desktop/x.lnk")) {
		t.Errorf("before %v, after %v", before, after)
	}
}

// StageFolders marks My Pictures and My Music linked to their XDG folders,
// through the link, and no other link.
func TestUserDirsMarked(t *testing.T) {
	c := newUserDirsCase(t, standardDirs)
	c.makeStandard()
	wine := testkit.Install(t, filepath.Join(c.home, "..", "runtime"))
	t.Setenv("PATH", c.bin+":/usr/bin:/bin") // the stand-in wine's tools; user-dirs.dirs exists
	c.write(filepath.Join(c.prefix, "drive_c/windows/system32/mydocs.dll"), "")
	StageUserDirs(c.prefix)
	elsewhere := filepath.Join(c.home, "elsewhere")
	c.mkdir(elsewhere)
	if err := os.Remove(filepath.Join(c.profile, "Music")); err != nil {
		t.Fatal(err)
	}
	if err := os.Symlink(elsewhere, filepath.Join(c.profile, "Music")); err != nil {
		t.Fatal(err)
	}
	favorites := filepath.Join(c.profile, "Favorites")
	if err := os.Symlink(filepath.Join(c.home, "Pictures"), favorites); err != nil {
		t.Fatal(err)
	}
	StageFolders(c.prefix, wine.Path)
	if !c.exists(filepath.Join(c.home, "Pictures/desktop.ini")) {
		t.Errorf("no desktop.ini in the linked My Pictures")
	}
	if c.exists(filepath.Join(elsewhere, "desktop.ini")) {
		t.Errorf("desktop.ini written into a link to elsewhere")
	}
	user := winerun.LoginName()
	var folders []string
	for _, call := range wine.Calls(t) {
		if len(call.Args) == 3 && call.Args[0] == "attrib" && call.Args[1] == "+s" && !strings.HasSuffix(call.Args[2], `\desktop.ini`) {
			folders = append(folders, call.Args[2])
		}
	}
	want := `C:\users\` + user + `\Pictures`
	if len(folders) != 1 || folders[0] != want {
		t.Errorf("attrib +s on %q, want only %q", folders, want)
	}
}

// My Pictures, My Music and My Video are under H:\ when the profile folder
// is linked to its XDG folder in the home folder; else Wine's default.
func TestShellFolders(t *testing.T) {
	outside := t.TempDir()
	c := newUserDirsCase(t, `XDG_PICTURES_DIR="$HOME/Bilder"
XDG_MUSIC_DIR="$HOME/Media/Musik"
XDG_VIDEOS_DIR="`+outside+`"
`)
	for _, dir := range []string{"Bilder", "Media/Musik"} {
		c.mkdir(filepath.Join(c.home, dir))
	}
	user := winerun.LoginName()
	check := func(want map[string][2]string) {
		t.Helper()
		got := map[string][2]string{}
		for _, f := range ShellFolders(c.prefix) {
			got[f.name] = [2]string{f.expand, f.plain}
		}
		for name, w := range want {
			if got[name] != w {
				t.Errorf("%s: %q, want %q", name, got[name], w)
			}
		}
	}
	defaults := map[string][2]string{
		"My Pictures": {`%USERPROFILE%\Pictures`, `C:\users\` + user + `\Pictures`},
		"My Music":    {`%USERPROFILE%\Music`, `C:\users\` + user + `\Music`},
		"My Video":    {`%USERPROFILE%\Videos`, `C:\users\` + user + `\Videos`},
		"My Videos":   {`%USERPROFILE%\Videos`, `C:\users\` + user + `\Videos`},
	}
	check(defaults) // nothing linked yet
	StageUserDirs(c.prefix)
	check(map[string][2]string{
		"My Pictures": {`H:\Bilder`, `H:\Bilder`},
		"My Music":    {`H:\Media\Musik`, `H:\Media\Musik`},
		"My Video":    defaults["My Video"], // linked, but not in the home folder
	})
	// A profile folder left real (a name in both) keeps the default.
	if err := os.Remove(filepath.Join(c.profile, "Pictures")); err != nil {
		t.Fatal(err)
	}
	c.mkdir(filepath.Join(c.profile, "Pictures"))
	check(map[string][2]string{"My Pictures": defaults["My Pictures"]})
}

// StageShellFolders imports the values once, and again only when they change.
func TestStageShellFolders(t *testing.T) {
	c := newUserDirsCase(t, standardDirs)
	c.makeStandard()
	wine := testkit.Install(t, filepath.Join(c.home, "..", "runtime"))
	t.Setenv("PATH", c.bin+":/usr/bin:/bin")
	StageUserDirs(c.prefix)
	regedits := func() []testkit.Call {
		var found []testkit.Call
		for _, call := range wine.Calls(t) {
			if call.Program == "wine" && len(call.Args) > 0 && strings.HasSuffix(call.Args[0], "regedit.exe") {
				found = append(found, call)
			}
		}
		return found
	}
	StageShellFolders(c.prefix, wine.Path)
	calls := regedits()
	if len(calls) != 1 {
		t.Fatalf("%d regedit runs, want 1", len(calls))
	}
	text := textenc.UTF16(calls[0].File)
	for _, want := range []string{`[HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Explorer\Shell Folders]`,
		`"My Pictures"="H:\\Pictures"`, `"My Video"="H:\\Videos"`, `"My Music"=hex(2):`} {
		if !strings.Contains(text, want) {
			t.Errorf("no %q in\n%s", want, text)
		}
	}
	wine.Reset(t)
	StageShellFolders(c.prefix, wine.Path)
	if n := len(regedits()); n != 0 {
		t.Errorf("%d regedit runs the second time, want 0", n)
	}
}
