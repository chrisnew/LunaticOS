// Package xputil has what the XP prefix commands (create, stage, extras,
// migrate, xp-prefix, pins) share beyond the phase 1 packages: Python's
// read_text/write_text, running programs as their subprocess.run calls
// did (raising on failure), and regedit imports from a named temporary
// file as their tempfile.TemporaryDirectory() blocks wrote them.
package xputil

import (
	"os"
	"os/exec"
	"path/filepath"
	"strings"
	"time"
	"unicode/utf8"

	"win4wine/w4w/internal/files"
	"win4wine/w4w/internal/textenc"
	"win4wine/w4w/internal/winerun"
)

// Must panics with ERR (an uncaught Python exception).
func Must(err error) {
	if err != nil {
		panic(err)
	}
}

// ReadText is Path.read_text(): UTF-8, strict, universal newlines.
func ReadText(path string) (string, error) {
	data, err := os.ReadFile(path)
	if err != nil {
		return "", err
	}
	if !utf8.Valid(data) {
		return "", &textenc.DecodeError{Codec: "utf-8", Reason: "invalid utf-8 in " + path, End: 1}
	}
	return textenc.Universal(string(data)), nil
}

// ReadTextReplace is Path.read_text(errors='replace').
func ReadTextReplace(path string) (string, error) {
	data, err := os.ReadFile(path)
	if err != nil {
		return "", err
	}
	return textenc.Universal(textenc.UTF8Replace(data)), nil
}

// WriteText is Path.write_text(TEXT): UTF-8, no newline translation on Linux.
func WriteText(path, text string) error {
	return os.WriteFile(path, []byte(text), 0o666)
}

// Run is subprocess.run(CMD, env=ENV, check=CHECK, timeout=TIMEOUT) with
// inherited output; an error that Python raised panics.
func Run(env []string, check bool, timeout time.Duration, cmd ...string) int {
	status, err := winerun.Run(winerun.Opts{Env: env, Check: check, Timeout: timeout}, cmd...)
	Must(err)
	return status
}

// SyncFS writes out what the system still holds back for the file system of PATH,
// so that what is done next cannot reach the disk before it (a power cut). Not
// worth failing for.
func SyncFS(path string) {
	_, _ = winerun.Run(winerun.Opts{Quiet: true}, "sync", "-f", path)
}

// RunQuiet is Run with stdout and stderr to /dev/null.
func RunQuiet(env []string, check bool, timeout time.Duration, cmd ...string) int {
	status, err := winerun.Run(winerun.Opts{Env: env, Check: check, Timeout: timeout, Quiet: true}, cmd...)
	Must(err)
	return status
}

// RunNoStdout is Run with stdout=DEVNULL.
func RunNoStdout(env []string, check bool, timeout time.Duration, cmd ...string) int {
	status, err := winerun.Run(winerun.Opts{Env: env, Check: check, Timeout: timeout, Stdout: winerun.Discard}, cmd...)
	Must(err)
	return status
}

// Capture is subprocess.run(CMD, capture_output=True, text=True, ...):
// stdout and stderr as text (decoded with 'replace' when REPLACE, else
// strictly), and the status. INPUT, when not nil, is the program's stdin.
func Capture(env []string, timeout time.Duration, input *string, replace bool, cmd ...string) (string, string, int) {
	var out, errOut strings.Builder
	o := winerun.Opts{Env: env, Timeout: timeout, Stdout: &out, Stderr: &errOut}
	if input != nil {
		o.Stdin = strings.NewReader(*input)
	}
	status, err := winerun.Run(o, cmd...)
	Must(err)
	return decode(out.String(), replace), decode(errOut.String(), replace), status
}

func decode(s string, replace bool) string {
	if replace {
		s = textenc.UTF8Replace([]byte(s))
	} else if !utf8.ValidString(s) {
		panic(&textenc.DecodeError{Codec: "utf-8", Reason: "invalid utf-8", End: 1})
	}
	return textenc.Universal(s)
}

const regHeader = "Windows Registry Editor Version 5.00"

// JoinReg is .reg TEXTS one after the other in one text.
func JoinReg(texts ...string) string {
	var b strings.Builder
	b.WriteString(regHeader + "\r\n\r\n")
	for _, text := range texts {
		b.WriteString(strings.TrimPrefix(text, regHeader))
		b.WriteString("\r\n\r\n")
	}
	return b.String()
}

// Regedit imports TEXTS in their order, as one UTF-16 file called NAME in a
// new temporary folder, with each of PROGRAMS (`wine PROGRAM /S Z:\...`,
// check=True). No PROGRAMS: the 32-bit regedit. One file, because each start of
// a program takes about half a second on the EeePC.
func Regedit(wine string, env []string, name string, programs []string, texts ...string) {
	if len(programs) == 0 {
		programs = []string{`C:\windows\syswow64\regedit.exe`}
	}
	temp, err := os.MkdirTemp("", "tmp")
	Must(err)
	defer os.RemoveAll(temp)
	reg := filepath.Join(temp, name)
	if len(texts) == 0 {
		return
	}
	text := texts[0]
	if len(texts) > 1 {
		text = JoinReg(texts...)
	}
	prefix := winerun.EnvPrefix(env)
	if winerun.Is32(prefix) {
		programs = programs[:1] // one registry view
	}
	Must(textenc.WriteUTF16(reg, winerun.View(prefix, text)))
	for _, program := range programs {
		Run(env, true, 0, wine, program, "/S", winerun.WindowsPath(reg))
	}
}

// RegisterDLLs has the 32-bit regsvr32 register DLLS (Windows paths) in their
// order, all in one process. If that fails, because one of them does not
// register or ends the process, each gets a process of its own, and FAILED (may
// be nil) is told which did not register, and regsvr32's status.
func RegisterDLLs(env []string, wine string, failed func(dll string, code int), dlls ...string) {
	if len(dlls) == 0 {
		return
	}
	regsvr32 := []string{wine, `C:\windows\syswow64\regsvr32.exe`, "/s"}
	code := Run(env, false, 0, append(regsvr32, dlls...)...)
	if code == 0 {
		return
	}
	for _, dll := range dlls {
		if len(dlls) > 1 {
			code = Run(env, false, 0, append(regsvr32[:3:3], dll)...)
		}
		if code != 0 && failed != nil {
			failed(dll, code)
		}
	}
}

// Which is shutil.which(NAME) or NAME, then Path.resolve() (not strict).
func Which(name string) string {
	path := name
	if !strings.Contains(name, "/") {
		if found, err := exec.LookPath(name); err == nil {
			path = found
		}
	}
	return files.Resolve(path)
}
