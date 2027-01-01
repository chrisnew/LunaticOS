package stage

import (
	"errors"
	"fmt"
	"io/fs"
	"os"
	"os/exec"
	"path/filepath"
	"strings"
	"time"

	"win4wine/w4w/internal/pyshutil"
	"win4wine/w4w/internal/textenc"
	"win4wine/w4w/internal/winerun"
	"win4wine/w4w/internal/xputil"
)

// XP's My Pictures, My Music, the desktop and the other user folders are the
// Linux ones, the XDG user directories (plans/xdg-folders.md): the profile's
// folder is a link to the Linux folder. Wine makes such a link only when it
// creates a profile folder and the Linux folder exists at that moment
// (shell32's _SHCreateSymbolicLink through mountmgr); this links the folders
// made earlier, before each session. Templates and Public are not linked:
// XP's templates are under AppData, and XDG's Public is no XP folder.
var userDirs = []struct{ name, variable string }{
	{"Desktop", "XDG_DESKTOP_DIR"},
	{"Documents", "XDG_DOCUMENTS_DIR"},
	{"Pictures", "XDG_PICTURES_DIR"},
	{"Music", "XDG_MUSIC_DIR"},
	{"Videos", "XDG_VIDEOS_DIR"},
	{"Downloads", "XDG_DOWNLOAD_DIR"},
}

// userDirsConfig is the path of user-dirs.dirs.
func userDirsConfig() string {
	dir := os.Getenv("XDG_CONFIG_HOME")
	if dir == "" {
		dir = filepath.Join(os.Getenv("HOME"), ".config")
	}
	return filepath.Join(dir, "user-dirs.dirs")
}

// xdgValue is VARIABLE's folder in TEXT, a user-dirs.dirs, read the way
// Wine's get_xdg_path reads it: NAME="VALUE", blanks around =, a value that
// starts with / or $HOME/, backslash escapes the next character.
func xdgValue(text, variable string) (string, bool) {
	for _, line := range strings.Split(text, "\n") {
		p := strings.TrimLeft(line, " \t")
		if !strings.HasPrefix(p, variable) {
			continue
		}
		p = strings.TrimLeft(p[len(variable):], " \t")
		if !strings.HasPrefix(p, "=") {
			continue
		}
		p = strings.TrimLeft(p[1:], " \t")
		if !strings.HasPrefix(p, `"`) {
			continue
		}
		p = p[1:]
		if !strings.HasPrefix(p, "/") && !strings.HasPrefix(p, "$HOME/") {
			continue
		}
		var value strings.Builder
		i := 0
		for ; i < len(p) && p[i] != '"'; i++ {
			if p[i] == '\\' && i+1 < len(p) {
				i++
			}
			value.WriteByte(p[i])
		}
		if i >= len(p) {
			return "", false
		}
		v := value.String()
		if strings.HasPrefix(v, "$HOME/") {
			v = os.Getenv("HOME") + v[len("$HOME"):]
		}
		return v, true
	}
	return "", false
}

// within is whether PATH is DIR or inside it (both resolved).
func within(path, dir string) bool {
	return path == dir || strings.HasPrefix(path, dir+string(filepath.Separator))
}

// xdgTarget is the Linux folder for the profile folder NAME (Desktop,
// Pictures ...) of PREFIX: a directory that is not the home folder, not in
// the prefix and does not hold it. TEXT is user-dirs.dirs.
func xdgTarget(prefix, text, name string) (string, bool) {
	variable := ""
	for _, d := range userDirs {
		if d.name == name {
			variable = d.variable
		}
	}
	if variable == "" {
		return "", false
	}
	value, ok := xdgValue(text, variable)
	if !ok {
		return "", false
	}
	value = filepath.Clean(value)
	resolved, err := filepath.EvalSymlinks(value)
	if err != nil || !pyshutil.IsDir(resolved) {
		return "", false
	}
	home, err := filepath.EvalSymlinks(os.Getenv("HOME"))
	if err == nil && resolved == home {
		return "", false
	}
	root, err := filepath.EvalSymlinks(prefix)
	if err != nil || within(resolved, root) || within(root, resolved) {
		return "", false
	}
	return value, true
}

// StageUserDirs links the profile's user folders of PREFIX to the Linux
// ones. Without user-dirs.dirs it runs xdg-user-dirs-update first, which
// writes it and makes the folders; without that command it does nothing.
func StageUserDirs(prefix string) {
	config := userDirsConfig()
	if !pyshutil.Exists(config) {
		command, err := exec.LookPath("xdg-user-dirs-update")
		if err != nil {
			return
		}
		if output, err := exec.Command(command).CombinedOutput(); err != nil {
			fmt.Printf("user folders: %s: %v %s\n", command, err, strings.TrimSpace(string(output)))
			return
		}
	}
	data, err := os.ReadFile(config)
	if err != nil {
		return
	}
	user := winerun.LoginName()
	profile := filepath.Join(prefix, "drive_c/users", user)
	if !pyshutil.IsDir(profile) {
		return
	}
	for _, d := range userDirs {
		if target, ok := xdgTarget(prefix, string(data), d.name); ok {
			linkUserDir(filepath.Join(profile, d.name), target, user)
		}
	}
}

// linkUserDir makes FOLDER, a profile folder of USER, a link to TARGET. A
// link stays as it is. A real folder's entries move into TARGET first, but
// only when no name is in both (compared without case, as Windows does):
// nothing is ever overwritten. Our own desktop.ini is dropped.
func linkUserDir(folder, target, user string) {
	show := `C:\` + strings.ReplaceAll(folder[strings.Index(folder, "drive_c/")+len("drive_c/"):], "/", `\`)
	info, err := os.Lstat(folder)
	if errors.Is(err, fs.ErrNotExist) {
		if err := os.Symlink(target, folder); err != nil {
			fmt.Printf("user folders: %s: %v\n", show, err)
			return
		}
		fmt.Printf("user folders: %s -> %s\n", show, target)
		return
	}
	if err != nil {
		fmt.Printf("user folders: %s: %v\n", show, err)
		return
	}
	if info.Mode()&fs.ModeSymlink != 0 || !info.IsDir() {
		return
	}
	entries, err := os.ReadDir(folder)
	if err != nil {
		fmt.Printf("user folders: %s: %v\n", show, err)
		return
	}
	existing, err := os.ReadDir(target)
	if err != nil {
		fmt.Printf("user folders: %s: %v\n", target, err)
		return
	}
	taken := map[string]bool{}
	for _, e := range existing {
		taken[strings.ToLower(e.Name())] = true
	}
	var move []string
	ini := ""
	for _, e := range entries {
		path := filepath.Join(folder, e.Name())
		if e.Name() == "desktop.ini" && ourIni(path, folder, user) {
			ini = path
			continue
		}
		if taken[strings.ToLower(e.Name())] {
			fmt.Printf("user folders: %s: %s is in both, folder left as it is\n", show, e.Name())
			return
		}
		move = append(move, e.Name())
	}
	for _, name := range move {
		// Never a copy: another file system (EXDEV) stops here, and the next
		// session goes on from what is left.
		if err := os.Rename(filepath.Join(folder, name), filepath.Join(target, name)); err != nil {
			fmt.Printf("user folders: %s: %v\n", show, err)
			return
		}
	}
	if ini != "" {
		if err := os.Remove(ini); err != nil {
			fmt.Printf("user folders: %s: %v\n", show, err)
			return
		}
	}
	if err := os.Remove(folder); err != nil {
		fmt.Printf("user folders: %s: %v\n", show, err)
		return
	}
	if err := os.Symlink(target, folder); err != nil {
		fmt.Printf("user folders: %s: %v\n", show, err)
		return
	}
	fmt.Printf("user folders: %s -> %s (%d moved)\n", show, target, len(move))
}

// linkedUserDir is whether FOLDER, the special folder RELATIVE of
// specialFolders, is My Pictures or My Music linked to its XDG folder:
// StageFolders marks only those of the links.
func linkedUserDir(prefix, relative, folder string) bool {
	name := filepath.Base(relative)
	if relative != "users/{user}/"+name || (name != "Pictures" && name != "Music") {
		return false
	}
	data, err := os.ReadFile(userDirsConfig())
	if err != nil {
		return false
	}
	target, ok := xdgTarget(prefix, string(data), name)
	if !ok {
		return false
	}
	want, err1 := filepath.EvalSymlinks(target)
	got, err2 := filepath.EvalSymlinks(folder)
	return err1 == nil && err2 == nil && want == got
}

// shellFolderValues are the registry names of the folders that XP shows
// inside My Documents (H:\, the home folder): XP's own and Wine's.
var shellFolderValues = []struct {
	name   string
	values []string
}{
	{"Pictures", []string{"My Pictures"}},
	{"Music", []string{"My Music"}},
	{"Videos", []string{"My Video", "My Videos"}},
}

// shellFolder is one value for both Explorer keys: User Shell Folders gets
// expand, Shell Folders plain.
type shellFolder struct{ name, expand, plain string }

// ShellFolders are the values that StageShellFolders writes: a profile
// folder linked to its XDG folder in the home folder is that folder under
// H:\ (My Documents), as XP keeps My Pictures in My Documents, so that XP
// calls it My Pictures there and not "USER's Pictures"; any other is
// Wine's default, the profile folder.
func ShellFolders(prefix string) []shellFolder {
	user := winerun.LoginName()
	profile := filepath.Join(prefix, "drive_c/users", user)
	text, _ := os.ReadFile(userDirsConfig())
	home, _ := filepath.EvalSymlinks(os.Getenv("HOME"))
	var result []shellFolder
	for _, f := range shellFolderValues {
		expand := `%USERPROFILE%\` + f.name
		plain := `C:\users\` + user + `\` + f.name
		folder := filepath.Join(profile, f.name)
		if target, ok := xdgTarget(prefix, string(text), f.name); ok && home != "" && pyshutil.IsSymlink(folder) {
			want, err1 := filepath.EvalSymlinks(target)
			got, err2 := filepath.EvalSymlinks(folder)
			if err1 == nil && err2 == nil && want == got && within(want, home) {
				relative, err := filepath.Rel(home, want)
				if err == nil && relative != "." {
					expand = `H:\` + strings.ReplaceAll(relative, "/", `\`)
					plain = expand
				}
			}
		}
		for _, value := range f.values {
			result = append(result, shellFolder{value, expand, plain})
		}
	}
	return result
}

// StageShellFolders writes ShellFolders into the prefix's registry, when
// they differ from what it wrote last (.xp-shell-folders).
func StageShellFolders(prefix, wine string) {
	folders := ShellFolders(prefix)
	var lines []string
	for _, f := range folders {
		lines = append(lines, f.name+"="+f.expand+"|"+f.plain)
	}
	want := strings.Join(lines, "\n") + "\n"
	marker := filepath.Join(prefix, ".xp-shell-folders")
	if data, err := os.ReadFile(marker); err == nil && string(data) == want {
		return
	}
	env := winerun.Unset(winerun.Env(nil, "WINEPREFIX="+prefix, "WINEDEBUG=-all"), "WINEARCH")
	defer func() {
		server := filepath.Join(filepath.Dir(wine), "wineserver")
		xputil.Run(env, false, 15*time.Second, server, "-k")
		xputil.Run(env, false, 15*time.Second, server, "-w")
	}()
	// One import, not a Wine start per value.
	quote := func(text string) string { return `"` + strings.ReplaceAll(text, `\`, `\\`) + `"` }
	var b strings.Builder
	b.WriteString("Windows Registry Editor Version 5.00\r\n\r\n")
	explorer := `HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Explorer\`
	b.WriteString("[" + explorer + "User Shell Folders]\r\n")
	for _, f := range folders {
		b.WriteString(quote(f.name) + "=hex(2):" + winerun.HexBytes(textenc.UTF16LEBytes(f.expand+"\x00")) + "\r\n")
	}
	b.WriteString("\r\n[" + explorer + "Shell Folders]\r\n")
	for _, f := range folders {
		b.WriteString(quote(f.name) + "=" + quote(f.plain) + "\r\n")
	}
	b.WriteString("\r\n")
	// Not fatal: a failed stage would end the session before it starts.
	temp, err := os.MkdirTemp("", "w4w-shell-folders")
	if err != nil {
		fmt.Printf("user folders: %v\n", err)
		return
	}
	defer os.RemoveAll(temp)
	reg := filepath.Join(temp, "shell-folders.reg")
	if err := textenc.WriteUTF16(reg, winerun.View(prefix, b.String())); err != nil {
		fmt.Printf("user folders: %v\n", err)
		return
	}
	status := xputil.RunQuiet(env, false, 120*time.Second, wine, `C:\windows\syswow64\regedit.exe`, "/S",
		winerun.WindowsPath(reg))
	if status != 0 {
		fmt.Printf("user folders: regedit failed (%d), the shell folders stay as they were\n", status)
		return
	}
	must(xputil.WriteText(marker, want))
	fmt.Printf("user folders: My Pictures is %s\n", folders[0].plain)
}
