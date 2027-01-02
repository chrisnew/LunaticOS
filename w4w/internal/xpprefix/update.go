package xpprefix

import (
	"fmt"
	"os"
	"path/filepath"
	"regexp"
	"strings"
	"time"

	"win4wine/w4w/internal/winerun"
	"win4wine/w4w/internal/xputil"
)

// Wine's update of a prefix: its Windows files, its classes and its profile,
// 85 s on the EeePC. Left to itself, Wine does it when the first program of a
// Wine with another wine.inf starts, and writes the time of that wine.inf to
// .update-timestamp before the update. So a `wineboot -u` then did all of it a
// second time, and an update that the power cut off looked finished.
//
// UpdatePrefix is the one place that updates a prefix, once, and says so only
// when it is done.

// Updating is what .update-timestamp says meanwhile. Wine takes each text that
// starts with "disable" for "never update this prefix by yourself", so no
// program starts a second update; and as it is no time, what an update that was
// cut off leaves is seen by the next one. session/shells.c knows it too.
const Updating = "disable:w4w-update"

// updateLimit is for an update that hangs; a slow machine needs minutes.
const updateLimit = 30 * time.Minute

// buildMarker names the Wine build that the prefix was last brought up to date
// with (from before 2027 it has its name from Internet Explorer).
const buildMarker = ".ie-installed"

func timestampFile(prefix string) string { return filepath.Join(prefix, ".update-timestamp") }

// infTime is the time of WINE's wine.inf as Wine writes it, "" without the file.
func infTime(wine string) string {
	info, err := os.Stat(filepath.Join(filepath.Dir(filepath.Dir(xputil.Which(wine))), "share/wine/wine.inf"))
	if err != nil || !info.Mode().IsRegular() {
		return ""
	}
	return fmt.Sprint(info.ModTime().Unix())
}

// Stale tells whether Wine has not updated PREFIX to WINE's wine.inf yet, or an
// UpdatePrefix did not get to its end. A prefix whose updates the user turned
// off ("disable") is not.
func Stale(prefix, wine string) bool {
	stamp, _ := os.ReadFile(timestampFile(prefix))
	last, inf := strings.TrimSpace(string(stamp)), infTime(wine)
	return last == Updating || inf != "" && !strings.HasPrefix(last, "disable") && last != inf
}

// Outdated is Stale, or PREFIX was last brought up to date with another build,
// also when Wine has updated it by itself since.
func Outdated(prefix, wine string) bool {
	if Stale(prefix, wine) {
		return true
	}
	build, err := os.ReadFile(filepath.Join(prefix, buildMarker))
	return err != nil || strings.TrimSpace(string(build)) != WineBuild(wine)
}

// UpdatePrefix brings PREFIX's Windows files and registry up to date with
// WINE, if they are not, and tells whether it did. It registers Wine's own
// classes again, so what replaces those comes after it. It ends the prefix's
// wineserver, which has then written the registry. An update that fails
// panics, and the next UpdatePrefix does it again.
func UpdatePrefix(prefix, wine string) bool {
	if !Outdated(prefix, wine) {
		return false
	}
	env := winerun.Unset(wineEnv(prefix, "WINEDLLOVERRIDES=mscoree,mshtml="), "WINEARCH")
	stamp, _ := os.ReadFile(timestampFile(prefix))
	after := infTime(wine)
	if last := strings.TrimSpace(string(stamp)); strings.HasPrefix(last, "disable") && last != Updating {
		after = last
	}
	replaceText(timestampFile(prefix), Updating+"\n")
	// --init with --update: without it wineboot also starts the user's startup
	// programs, here on a display that nobody sees.
	xputil.Run(env, true, updateLimit, wine, "wineboot", "--init", "--update")
	endServer(env, wine)
	if strings.TrimSpace(string(stamp)) == Updating {
		removeTemporary(filepath.Join(prefix, "drive_c/windows"))
	}
	xputil.SyncFS(prefix)
	MarkBuild(prefix, wine)
	if after == "" { // a Wine without an installed wine.inf: nothing to compare with
		must(os.Remove(timestampFile(prefix)))
	} else {
		replaceText(timestampFile(prefix), after+"\n")
	}
	return true
}

// temporaryDLL is a file of Wine's that gets its name when it is complete.
var temporaryDLL = regexp.MustCompile(`^dll[0-9A-Fa-f]{1,4}\.tmp$`)

// removeTemporary removes what an update that was cut off left in WINDOWS: up
// to 40 MB that nothing else would ever remove.
func removeTemporary(windows string) {
	_ = filepath.WalkDir(windows, func(path string, entry os.DirEntry, err error) error {
		if err == nil && entry.Type().IsRegular() && temporaryDLL.MatchString(entry.Name()) {
			_ = os.Remove(path)
		}
		return nil
	})
}

// NewPrefix has WINE make the prefix that ENV names. The first program in it
// makes Wine do that; "--init" then only looks that it is done, where "-u" did
// the whole installation again.
func NewPrefix(env []string, wine string) {
	xputil.Run(env, true, 0, wine, "wineboot", "--init")
}

func endServer(env []string, wine string) {
	server := filepath.Join(filepath.Dir(xputil.Which(wine)), "wineserver")
	xputil.Run(env, false, 0, server, "-k")
	xputil.Run(env, false, 0, server, "-w")
}

// replaceText replaces PATH in one step: a cut leaves the old text or the new.
func replaceText(path, text string) {
	must(xputil.WriteText(path+".tmp", text))
	must(os.Rename(path+".tmp", path))
}

// MarkBuild says in the marker that PREFIX is up to date with WINE: by
// UpdatePrefix, and by w4w create for a new prefix, which that Wine has just
// made. An update of a new one, without XP's files of the additions in place,
// would leave some of Wine's own classes.
func MarkBuild(prefix, wine string) {
	replaceText(filepath.Join(prefix, buildMarker), WineBuild(wine)+"\n")
}
