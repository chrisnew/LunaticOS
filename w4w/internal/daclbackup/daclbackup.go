// Package daclbackup is `w4w dacl-backup`:
// save and restore Wine's stored access lists (the extended attribute
// user.wine.dacl) under a folder.
package daclbackup

import (
	"bufio"
	"encoding/hex"
	"encoding/json"
	"fmt"
	"io"
	"io/fs"
	"os"
	"path/filepath"
	"regexp"
	"strings"
	"syscall"
	"unicode/utf8"

	"win4wine/w4w/internal/xattr"
)

const usage = `Saves and restores Wine's stored access lists (the extended attribute user.wine.dacl) under a folder.

  w4w dacl-backup save FILE [FOLDER]     every list under FOLDER (default: the home folder) into FILE
  w4w dacl-backup restore FILE           puts the lists of FILE back where their paths still exist

getfacl does not save these lists. FILE is one JSON line per path: {"path": ..., "value": hex}. Only the file
system of FOLDER is walked; symbolic links are not followed. Run it as the user whose files they are.
`

// Attribute is the extended attribute saved.
const Attribute = "user.wine.dacl"

// entry is a line of the file. PATHHEX holds a path that is not UTF-8.
type entry struct {
	Path    path   `json:"path"`
	PathHex string `json:"path_hex,omitempty"`
	Value   string `json:"value"`
}

// path is a path, read also as files from before PATHHEX have one that is not
// UTF-8: each of the odd bytes as a lone surrogate (\udcff), which
// encoding/json does not keep.
type path string

// escape is an escape in a JSON string, a pair of surrogates as one.
var escape = regexp.MustCompile(`(?i)\\(?:ud[89ab][0-9a-f]{2}\\ud[c-f][0-9a-f]{2}|u[0-9a-f]{4}|.)`)

var oddByte = regexp.MustCompile(`(?i)^\\udc([89a-f][0-9a-f])$`)

func (p *path) UnmarshalJSON(literal []byte) error {
	var out string
	if err := json.Unmarshal(literal, &out); err != nil {
		return err // not a string
	}
	start, text := 0, string(literal)
	var parts strings.Builder
	add := func(end int) {
		var s string
		_ = json.Unmarshal([]byte(`"`+strings.TrimPrefix(text[start:end], `"`)+`"`), &s)
		parts.WriteString(s)
	}
	for _, at := range escape.FindAllStringIndex(text, -1) {
		if odd := oddByte.FindStringSubmatch(text[at[0]:at[1]]); odd != nil {
			add(at[0])
			raw, _ := hex.DecodeString(odd[1])
			parts.Write(raw)
			start = at[1]
		}
	}
	if start > 0 {
		add(len(text) - 1)
		out = parts.String()
	}
	*p = path(out)
	return nil
}

func device(info fs.FileInfo) uint64 { return uint64(info.Sys().(*syscall.Stat_t).Dev) }

func save(target, folder string) error {
	out, err := os.Create(target)
	if err != nil {
		return err
	}
	defer out.Close()
	w := bufio.NewWriter(out)
	lines := json.NewEncoder(w)
	top, err := os.Stat(folder)
	if err != nil {
		return err
	}
	count := 0
	// The slash also enters a FOLDER that is a link.
	err = filepath.WalkDir(strings.TrimRight(folder, "/")+"/", func(name string, d fs.DirEntry, err error) error {
		if err != nil {
			return nil // a folder that cannot be read
		}
		if d.IsDir() {
			info, err := d.Info()
			if err != nil {
				return err
			}
			if device(info) != device(top) {
				return fs.SkipDir
			}
		}
		if strings.HasSuffix(name, "/") {
			return nil // FOLDER itself
		}
		value, err := xattr.Get(name, Attribute, false)
		if err != nil {
			return nil
		}
		line := entry{Path: path(name), Value: hex.EncodeToString(value)}
		if !utf8.ValidString(name) {
			line.PathHex = hex.EncodeToString([]byte(name))
		}
		count++
		return lines.Encode(line)
	})
	if err != nil {
		return err
	}
	if err := w.Flush(); err != nil {
		return err
	}
	fmt.Printf("%d lists saved in %s\n", count, target)
	return nil
}

func restore(source string) int {
	in, err := os.Open(source)
	if err != nil {
		panic(err)
	}
	defer in.Close()
	count, missing := 0, 0
	for lines := json.NewDecoder(in); ; {
		var line entry
		if err := lines.Decode(&line); err == io.EOF {
			break
		} else if err != nil {
			panic(fmt.Errorf("%s: %w", source, err))
		}
		value, err := hex.DecodeString(line.Value)
		if err != nil || line.Path == "" {
			panic(fmt.Errorf("%s: not a path and its value: %+v", source, line))
		}
		if raw, _ := hex.DecodeString(line.PathHex); len(raw) > 0 {
			line.Path = path(raw)
		}
		if err := xattr.Set(string(line.Path), Attribute, value, false); err != nil {
			missing++
			fmt.Fprintf(os.Stderr, "%s: %v\n", line.Path, err)
			continue
		}
		count++
	}
	fmt.Printf("%d lists restored, %d not\n", count, missing)
	if missing > 0 {
		return 1
	}
	return 0
}

// Main runs `w4w dacl-backup save FILE [FOLDER]` or `w4w dacl-backup restore FILE`.
func Main(args []string) int {
	if (len(args) == 2 || len(args) == 3) && args[0] == "save" {
		folder := ""
		if len(args) == 3 {
			folder = args[2]
		} else {
			home, err := os.UserHomeDir()
			if err != nil {
				home = "~"
			}
			folder = home
		}
		if err := save(args[1], folder); err != nil {
			panic(err)
		}
		return 0
	}
	if len(args) == 2 && args[0] == "restore" {
		return restore(args[1])
	}
	fmt.Fprint(os.Stderr, usage+"\n")
	return 2
}
