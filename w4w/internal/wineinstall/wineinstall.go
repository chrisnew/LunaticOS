// Package wineinstall is `w4w wine-install`: replacing .local/wine-install
// without pulling it away from a running session, and never by halves.
//
// A new Wine waits beside the old one as DIR.next, complete. scripts/setup.sh
// puts it in DIR's place, or the next logon (session/supervisor.c) when a
// session still runs from the old one.
//
//	w4w wine-install --session PREFIX  status 0 while a session of this checkout
//	                                   runs, or a Wine in PREFIX
//	w4w wine-install --take DIR        put DIR.next in DIR's place (the one before
//	                                   it stays as DIR-old); status 1 when it has to
//	                                   wait, 0 when it is done or none waits
package wineinstall

import (
	"bufio"
	"os"
	"path/filepath"
	"strings"
	"syscall"
	"time"

	"win4wine/w4w/internal/exit"
	"win4wine/w4w/internal/files"
	"win4wine/w4w/internal/winerun"
	"win4wine/w4w/internal/xputil"
)

const usage = "usage: w4w wine-install --session PREFIX | --take DIR"

// Variables for the tests.
var (
	proc     = "/proc"
	patience = 6 * time.Second // the wineserver of a session that just ended stays for some seconds
)

// InUse tells whether a wineserver of the install DIR runs, among the processes
// of this user. Programs alone do not count: one can outlive its wineserver,
// and does nothing any more.
func InUse(dir string) bool {
	real, err := filepath.EvalSymlinks(dir)
	if err != nil {
		return false
	}
	server := filepath.Join(real, "bin", "wineserver")
	for _, maps := range files.Glob(proc, "[0-9]*/maps") {
		if mapped(maps, server) {
			return true
		}
	}
	return false
}

func mapped(maps, file string) bool {
	f, err := os.Open(maps)
	if err != nil {
		return false // it ended, or is another user's
	}
	defer f.Close()
	lines := bufio.NewScanner(f)
	for lines.Scan() {
		// address perms offset device inode path
		if at := strings.IndexByte(lines.Text(), '/'); at >= 0 && strings.TrimSuffix(lines.Text()[at:], " (deleted)") == file {
			return true
		}
	}
	return false
}

// SessionRuns tells whether the supervisor of the checkout ROOT runs, also one
// that a build has replaced since. Between two starts of the shell, and while a
// logon updates the prefix, there is no other sign of a session.
func SessionRuns(root string) bool {
	supervisor := filepath.Join(root, ".local/bridge/supervisor")
	for _, exe := range files.Glob(proc, "[0-9]*/exe") {
		if target, err := os.Readlink(exe); err == nil && strings.TrimSuffix(target, " (deleted)") == supervisor {
			return true
		}
	}
	return false
}

// PrefixInUse tells whether a wineserver serves PREFIX: it holds a lock on a
// file in its directory, which stays when the machine loses its power.
func PrefixInUse(prefix string) bool {
	if !files.IsDir(prefix) {
		return false
	}
	f, err := os.OpenFile(filepath.Join(winerun.ServerDir(prefix), "lock"), os.O_RDWR, 0)
	if err != nil {
		return false
	}
	defer f.Close()
	lock := syscall.Flock_t{Type: syscall.F_WRLCK, Len: 1}
	return syscall.FcntlFlock(f.Fd(), syscall.F_GETLK, &lock) == nil && lock.Type != syscall.F_UNLCK
}

// wait gives what BUSY sees some seconds to end, and tells whether it did.
func wait(busy func() bool) bool {
	for end := time.Now().Add(patience); busy(); time.Sleep(200 * time.Millisecond) {
		if time.Now().After(end) {
			return false
		}
	}
	return true
}

// Take puts DIR.next in DIR's place and tells whether DIR is the newest there
// is. A cut between its two renames leaves no DIR, but DIR.next, which the next
// Take puts there.
func Take(dir string) bool {
	next, old := dir+".next", dir+"-old"
	if !files.IsFile(filepath.Join(next, "bin/wine")) {
		return true
	}
	if !wait(func() bool { return InUse(dir) }) {
		return false
	}
	xputil.SyncFS(next)
	if files.IsFile(filepath.Join(dir, "bin/wine")) {
		xputil.Must(os.RemoveAll(old))
		xputil.Must(os.Rename(dir, old))
	} else {
		xputil.Must(os.RemoveAll(dir))
	}
	xputil.Must(os.Rename(next, dir))
	return true
}

// Main runs `w4w wine-install`.
func Main(args []string) int {
	if len(args) != 2 {
		panic(&exit.Error{Code: 2, Msg: usage})
	}
	path, err := filepath.Abs(args[1])
	xputil.Must(err)
	yes := false
	switch args[0] {
	case "--session":
		yes = SessionRuns(winerun.Root()) || !wait(func() bool { return PrefixInUse(path) })
	case "--take":
		yes = Take(path)
	default:
		panic(&exit.Error{Code: 2, Msg: usage})
	}
	if yes {
		return 0
	}
	return 1
}
