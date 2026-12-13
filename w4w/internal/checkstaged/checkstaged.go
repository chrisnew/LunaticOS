// Package checkstaged is `w4w check-staged`, the port of
// scripts/check-staged.py: reject executable/font/media/hive material from
// the Git index.
//
// The only binaries allowed are PNG images under docs/images/ and its
// folders (the README's screenshots, and docs/showcase.md's in
// docs/images/showcase/) and our own icons, .ico files under resources/
// (drawn after "XP-Style Icon Guide.md").
//
// A new or changed Wine patch must carry its judgement for Wine upstream
// (docs/patches.md).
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
		number := pypath.Name(name)
		if r := []rune(number); len(r) > 4 {
			number = string(r[:4])
		}
		row := regexp.MustCompile(`(?m)^\| ` + number + ` \|.*\| ([^|]+) \|$`).FindStringSubmatch(table)
		if row == nil || !contains([]string{"good", "maybe", "no"}, pystr.Strip(row[1])) {
			problems = append(problems, name+": its row in docs/patches.md has no Upstream verdict (good, maybe or no)")
		}
	}
	if len(problems) > 0 {
		fmt.Fprintln(os.Stderr, `Wine patches not judged for upstream (docs/patches.md, "Worth sending to Wine upstream?"):`)
		for _, problem := range problems {
			fmt.Fprintln(os.Stderr, "  "+problem)
		}
		return 1
	}
	return 0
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
