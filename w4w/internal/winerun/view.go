package winerun

import (
	"os"
	"path/filepath"
	"regexp"
)

// The XP shell is a 32-bit program. In the 64-bit (WoW64) prefix its system
// directory is syswow64, its programs are in "Program Files (x86)", and its part
// of the registry is under Wow6432Node. The code here names those. A machine
// without 64-bit mode (plans/no-sse2.md) has a plain 32-bit prefix, where the
// three do not exist: system32, "Program Files" and HKLM\Software itself are
// theirs. The commands and the .reg texts for such a prefix are translated on
// their way to Wine (Run, xputil.Regedit); for files there are System, Systems
// and ProgramFiles.

// Is32 is whether PREFIX is a plain 32-bit prefix, which has no syswow64.
func Is32(prefix string) bool {
	return prefix != "" && isDir(filepath.Join(prefix, "drive_c/windows/system32")) &&
		!isDir(filepath.Join(prefix, "drive_c/windows/syswow64"))
}

func isDir(path string) bool {
	info, err := os.Stat(path)
	return err == nil && info.IsDir()
}

// System is the folder of the 32-bit programs' system directory.
func System(prefix string) string { return Systems(prefix)[0] }

// Systems are the system directories' folders: the 32-bit programs' first, then
// the 64-bit one's where there is one.
func Systems(prefix string) []string {
	windows := filepath.Join(prefix, "drive_c/windows")
	if Is32(prefix) {
		return []string{filepath.Join(windows, "system32")}
	}
	return []string{filepath.Join(windows, "syswow64"), filepath.Join(windows, "system32")}
}

// ProgramFiles are the folders of Program Files: the 32-bit programs' first.
func ProgramFiles(prefix string) []string {
	folder := filepath.Join(prefix, "drive_c/Program Files")
	if Is32(prefix) {
		return []string{folder}
	}
	return []string{folder + " (x86)", folder}
}

var (
	// Registry Editor is the one program of Wine's that is only in C:\windows
	wowRegedit = regexp.MustCompile(`(?i)(\\windows\\{1,2})syswow64\\{1,2}(regedit\.exe)\b`)
	// One backslash, or two in a .reg file's strings
	wowSystem   = regexp.MustCompile(`(?i)(\\windows\\{1,2})syswow64\b`)
	wowPrograms = regexp.MustCompile(`(?i)(\\Program Files) \(x86\)`)
	wowSoftware = regexp.MustCompile(`(?i)(\\Software)\\Wow6432Node\b`)
)

// View is TEXT, a command's argument or a .reg file, as PREFIX has the folders
// and keys that it names.
func View(prefix, text string) string {
	if !Is32(prefix) {
		return text
	}
	text = wowRegedit.ReplaceAllString(text, "${1}${2}")
	text = wowSystem.ReplaceAllString(text, "${1}system32")
	text = wowPrograms.ReplaceAllString(text, "$1")
	return wowSoftware.ReplaceAllString(text, "$1")
}

// EnvPrefix is the prefix that ENV (nil: this process's) names.
func EnvPrefix(env []string) string {
	if env == nil {
		env = os.Environ()
	}
	prefix, _ := Getenv(env, "WINEPREFIX")
	return prefix
}
