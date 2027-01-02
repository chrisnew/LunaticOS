// Package cli parses a command's arguments with the flag package, with the
// options before, between or after the other arguments. Wrong arguments end
// the command with status 2, a line of usage and the error on stderr; -h and
// --help with 0 and the whole help on stdout.
package cli

import (
	"bytes"
	"flag"
	"fmt"
	"io"
	"regexp"
	"slices"
	"strings"

	"win4wine/w4w/internal/exit"
)

// option is where PrintDefaults writes an option's name.
var option = regexp.MustCompile(`(?m)^  -(\w)`)

// New makes the options of the command NAME, whose other arguments are
// ARGUMENTS in its usage.
func New(name, arguments, description string) *flag.FlagSet {
	fs := flag.NewFlagSet(name, flag.ContinueOnError)
	fs.SetOutput(io.Discard) // Parse and Fail print
	fs.Usage = func() {
		usage := strings.TrimSpace("usage: " + name + " [OPTION...] " + arguments)
		fmt.Fprintf(fs.Output(), "%s\n\n%s\n\n", usage, strings.TrimSpace(description))
		fs.PrintDefaults()
	}
	return fs
}

// help is the command's usage line, its description and its options, which
// have two dashes there as in our scripts and docs. One works too.
func help(fs *flag.FlagSet) string {
	var text bytes.Buffer
	fs.SetOutput(&text)
	fs.Usage()
	fs.SetOutput(io.Discard)
	return option.ReplaceAllString(text.String(), "  --$1")
}

// Choice is the option NAME, one of CHOICES or VALUE when not given.
func Choice(fs *flag.FlagSet, name, value, usage string, choices ...string) *string {
	fs.Func(name, usage+" ("+strings.Join(choices, ", ")+")", func(s string) error {
		if !slices.Contains(choices, s) {
			return fmt.Errorf("choose from %s", strings.Join(choices, ", "))
		}
		value = s
		return nil
	})
	return &value
}

// Parse sets the options and returns the other arguments: LEAST to MOST of
// them, or any number from LEAST when MOST is negative.
func Parse(fs *flag.FlagSet, args []string, least, most int) []string {
	var others []string
	for ended := false; !ended && len(args) > 0; {
		if err := fs.Parse(args); err == flag.ErrHelp {
			fmt.Print(help(fs))
			panic(exit.Code(0))
		} else if err != nil {
			Fail(fs, err.Error())
		}
		read := len(args) - fs.NArg()
		ended = read > 0 && args[read-1] == "--"
		args = fs.Args()
		if !ended && len(args) > 0 {
			others, args = append(others, args[0]), args[1:]
		}
	}
	others = append(others, args...)
	if len(others) < least || most >= 0 && len(others) > most {
		Fail(fs, "wrong number of arguments")
	}
	return others
}

// Fail ends the command for wrong arguments.
func Fail(fs *flag.FlagSet, message string) {
	usage, _, _ := strings.Cut(help(fs), "\n")
	panic(&exit.Error{Code: 2, Msg: fmt.Sprintf("%s\n%s: error: %s", usage, fs.Name(), message)})
}
