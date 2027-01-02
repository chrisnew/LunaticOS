// Package samefile tells whether a staged file is still the same as its
// source, without reading both.
//
// `w4w stage` checks some 80 files before each session. Reading them all
// was 134 MB at every login: 6 s on the EeePC's hard disk. A pair found equal
// is remembered in PREFIX/.staged.json with both files' size, times and
// inode; while those stay the same, the pair is equal. Anything that writes
// or replaces a file (Wine's prefix update, bridge-wm/build.sh) changes its
// ctime, which programs cannot set, and then the contents are compared again.
// Without Use(), or with the file gone or broken, contents are always
// compared.
//
// Callers of Use must call Save before they end (defer samefile.Save()).
package samefile

import (
	"bytes"
	"encoding/json"
	"io"
	"os"
	"path/filepath"
	"syscall"

	"win4wine/w4w/internal/files"
	"win4wine/w4w/internal/jsonfile"
)

// Name is the file that keeps the pairs, in the prefix.
const Name = ".staged.json"

// stamp is a file's size, times and inode.
type stamp [4]int64

var (
	compare = Equal                 // reads both files; the tests count its calls
	store   string                  // the file that keeps the pairs; "" without Use
	pairs   = map[string][2]stamp{} // by both paths
	changed bool
)

func stampOf(path string) (stamp, error) {
	info, err := os.Stat(path)
	if err != nil {
		return stamp{}, err
	}
	s := info.Sys().(*syscall.Stat_t)
	return stamp{info.Size(), s.Mtim.Nano(), s.Ctim.Nano(), int64(s.Ino)}, nil
}

// Equal compares the contents.
func Equal(source, target string) (bool, error) {
	a, err := os.Stat(source)
	if err != nil {
		return false, err
	}
	b, err := os.Stat(target)
	if err != nil {
		return false, err
	}
	if a.Size() != b.Size() {
		return false, nil
	}
	one, err := os.Open(source)
	if err != nil {
		return false, err
	}
	defer one.Close()
	other, err := os.Open(target)
	if err != nil {
		return false, err
	}
	defer other.Close()
	p, q := make([]byte, 1<<16), make([]byte, 1<<16)
	for {
		n, err1 := io.ReadFull(one, p)
		m, err2 := io.ReadFull(other, q)
		if err1 != nil && err1 != io.EOF && err1 != io.ErrUnexpectedEOF {
			return false, err1
		}
		if err2 != nil && err2 != io.EOF && err2 != io.ErrUnexpectedEOF {
			return false, err2
		}
		if !bytes.Equal(p[:n], q[:m]) {
			return false, nil
		}
		if n == 0 {
			return true, nil
		}
	}
}

// Use remembers the equal pairs in PREFIX from now on. A store that cannot be
// read counts as empty.
func Use(prefix string) {
	store, changed = filepath.Join(prefix, Name), false
	found, err := jsonfile.Load[map[string][2]stamp](store)
	if err != nil || found == nil {
		found = map[string][2]stamp{}
	}
	pairs = found
}

// Save writes the pairs when they changed; a failure only makes the next
// check slower.
func Save() {
	if store == "" || !changed {
		return
	}
	temporary := store + ".tmp"
	text, err := json.Marshal(pairs)
	if err != nil || os.WriteFile(temporary, text, 0o666) != nil || os.Rename(temporary, store) != nil {
		return
	}
	changed = false
}

// Same is whether both are files with the same contents. It panics when they
// cannot be read.
func Same(source, target string) bool {
	one, err1 := stampOf(source)
	other, err2 := stampOf(target)
	if err1 != nil || err2 != nil {
		return false
	}
	key, now := source+"\n"+target, [2]stamp{one, other}
	old, known := pairs[key]
	if store != "" && known && old == now {
		return true
	}
	if files.IsFile(source) && files.IsFile(target) {
		equal, err := compare(source, target)
		if err != nil {
			panic(err)
		}
		if equal {
			if store != "" {
				pairs[key], changed = now, true
			}
			return true
		}
	}
	if known {
		delete(pairs, key)
		changed = true
	}
	return false
}
