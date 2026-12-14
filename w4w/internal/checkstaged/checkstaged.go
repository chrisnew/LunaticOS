// Package checkstaged is `w4w check-staged`: reject executable, font,
// media and hive material from the Git index.
//
// The only binaries allowed are PNG images under docs/images/ and its
// folders (the README's screenshots, and docs/showcase.md's in
// docs/images/showcase/) and our own icons, .ico files under resources/
// (drawn after "XP-Style Icon Guide.md").
//
// A new or changed Wine patch must carry its judgement for Wine upstream
// (docs/patches.md). A new patch is named L0000-name.patch (ours) or
// U0000-name.patch (taken from upstream win4wine), and its name after the ID
// is unique (docs/patches.md, "Patch IDs").
package checkstaged

import (
	"bytes"
	"fmt"
	"os"
	"regexp"
	"strings"
	"unicode/utf8"

	"win4wine/w4w/internal/pypath"
	"win4wine/w4w/internal/pystr"
	"win4wine/w4w/internal/textenc"
	"win4wine/w4w/internal/winerun"
)

func output(cmd ...string) []byte {
	out, _, err := winerun.Output(winerun.Opts{Check: true}, cmd...)
	if err != nil {
		panic(err)
	}
	return out
}

// Main runs `w4w check-staged`.
func Main(args []string) int {
	paths := bytes.Split(output("git", "diff", "--cached", "--name-only", "-z", "--diff-filter=ACMR"), []byte{0})
	for _, raw := range paths {
		if len(raw) == 0 {
			continue
		}
		// raw.decode(): a name that is not UTF-8 stops the script.
		if !utf8.Valid(raw) {
			panic(fmt.Errorf("'utf-8' codec can't decode %s", pystr.Repr(textenc.Latin1(raw))))
		}
		name := string(raw)
		content := output("git", "show", ":"+name)
		parent := pypath.Parent(name)
		image := ((parent == "docs/images" || strings.HasPrefix(parent, "docs/images/")) && bytes.HasPrefix(content, []byte("\x89PNG\r\n\x1a\n"))) ||
			(parent == "resources" && pypath.Suffix(name) == ".ico" && bytes.HasPrefix(content, []byte{0, 0, 1, 0}))
		first := ""
		if parts := pypath.Parts(name); len(parts) > 0 {
			first = parts[0]
		}
		suffix := strings.ToLower(pypath.Suffix(name))
		refused := false
		switch first {
		case "localres", ".local", "runtime", "build", "vendor":
			refused = true
		}
		switch suffix {
		case ".exe", ".dll", ".msstyles", ".ttf", ".ttc", ".fon", ".iso", ".cab", ".hiv":
			refused = true
		}
		if bytes.HasPrefix(content, []byte("MZ")) || bytes.HasPrefix(content, []byte("regf")) ||
			(bytes.IndexByte(content, 0) >= 0 && !image) {
			refused = true
		}
		if refused {
			fmt.Fprintf(os.Stderr, "Refusing local or binary artifact in index: %s\n", name)
			return 1
		}
	}

	// Every new or changed Wine patch is judged for Wine upstream (docs/patches.md, "Worth sending to Wine
	// upstream?"): an `Upstream: good|maybe|no` line in its header, and a verdict in its row of docs/patches.md.
	staged := bytes.Split(output("git", "diff", "--cached", "--name-only", "-z", "--diff-filter=AM", "--",
		"wine/patches/*.patch"), []byte{0})
	var problems []string
	table, haveTable := "", false
	for _, raw := range staged {
		if len(raw) == 0 {
			continue
		}
		if !utf8.Valid(raw) {
			panic(fmt.Errorf("'utf-8' codec can't decode %s", pystr.Repr(textenc.Latin1(raw))))
		}
		name := string(raw)
		header, _, _ := strings.Cut(textenc.UTF8Replace(output("git", "show", ":"+name)), "\n---\n")
		if !verdict.MatchString(header) {
			problems = append(problems, name+`: no "Upstream: good|maybe|no: why" line in its header`)
		}
		if !haveTable {
			out, _, _ := winerun.Output(winerun.Opts{Stderr: winerun.Discard}, "git", "show", ":docs/patches.md")
			table, haveTable = textenc.UTF8Replace(out), true
		}
		number, _ := PatchID(pypath.Name(name))
		row := regexp.MustCompile(`(?m)^\| ` + regexp.QuoteMeta(number) + ` \|.*\| ([^|]+) \|$`).FindStringSubmatch(table)
		if row == nil || !contains([]string{"good", "maybe", "no"}, pystr.Strip(row[1])) {
			problems = append(problems, name+": its row in docs/patches.md has no Upstream verdict (good, maybe or no)")
		}
	}
	problems = append(problems, idProblems()...)
	if len(problems) > 0 {
		fmt.Fprintln(os.Stderr, `Wine patches not judged for upstream (docs/patches.md, "Worth sending to Wine upstream?"):`)
		for _, problem := range problems {
			fmt.Fprintln(os.Stderr, "  "+problem)
		}
		return 1
	}
	return 0
}

// PatchID splits a patch's file name into its ID (up to the first '-') and
// the name after it: "L0001-a-b.patch" gives "L0001", "a-b".
func PatchID(file string) (id, name string) {
	id, name, _ = strings.Cut(strings.TrimSuffix(file, ".patch"), "-")
	return id, name
}

// newName is the file name a patch added from now on must have.
var newName = regexp.MustCompile(`^[LU]\d{4}-[a-z0-9][a-z0-9-]*\.patch$`)

// NewNameOK says whether a patch added now may be called file.
func NewNameOK(file string) bool { return newName.MatchString(file) }

// idProblems checks the IDs of the staged patches: an added patch is named
// L0000-name or U0000-name, no name after the ID is staged twice, and an added
// L patch does not take a name upstream's series has under an ID that is not ours.
func idProblems() []string {
	var problems []string
	ids := map[string][]string{} // name -> IDs among the staged patches
	for _, raw := range bytes.Split(output("git", "ls-files", "-z", "--", "wine/patches/*.patch"), []byte{0}) {
		if len(raw) > 0 {
			id, name := PatchID(pypath.Name(string(raw)))
			ids[name] = append(ids[name], id)
		}
	}
	theirs := map[string]string{} // name -> ID in upstream/master
	if out, status, err := winerun.Output(winerun.Opts{Stderr: winerun.Discard}, "git", "ls-tree", "-z", "--name-only",
		"upstream/master", "wine/patches/"); err == nil && status == 0 {
		for _, raw := range bytes.Split(out, []byte{0}) {
			if f := pypath.Name(string(raw)); strings.HasSuffix(f, ".patch") {
				id, name := PatchID(f)
				theirs[name] = id
			}
		}
	}
	added := output("git", "diff", "--cached", "--name-only", "-z", "--no-renames", "--diff-filter=A", "--",
		"wine/patches/*.patch")
	for _, raw := range bytes.Split(added, []byte{0}) {
		if len(raw) == 0 {
			continue
		}
		file := pypath.Name(string(raw))
		id, name := PatchID(file)
		if !NewNameOK(file) {
			problems = append(problems, string(raw)+`: new patches are named L0000-name.patch (ours) or U0000-name.patch (from upstream), docs/patches.md "Patch IDs"`)
			continue
		}
		if len(ids[name]) > 1 {
			problems = append(problems, fmt.Sprintf("%s: the name %q is already used by %s", string(raw), name,
				strings.Join(others(ids[name], id), ", ")))
		}
		if t, ok := theirs[name]; ok && id[0] == 'L' && t != id {
			problems = append(problems, fmt.Sprintf("%s: upstream's series has the name %q as %s; take it as a U patch (tools/upstream-sync.py take)", string(raw), name, t))
		}
	}
	return problems
}

func others(list []string, s string) []string {
	var out []string
	for _, x := range list {
		if x != s {
			out = append(out, x)
		}
	}
	return out
}

// verdict is VERDICT: the header's `Upstream: good|maybe|no` line.
var verdict = regexp.MustCompile(`(?m)^Upstream: (good|maybe|no)\b`)

func contains(list []string, s string) bool {
	for _, x := range list {
		if x == s {
			return true
		}
	}
	return false
}
