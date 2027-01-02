package cli

import (
	"reflect"
	"testing"

	"win4wine/w4w/internal/exit"
)

func TestParse(t *testing.T) {
	for _, c := range []struct {
		args []string
		want []string // nil: status 2
		wine string
		fix  bool
	}{
		{[]string{"a", "--wine", "w", "b", "--fix"}, []string{"a", "b"}, "w", true},
		{[]string{"--wine=w", "--", "--fix", "-x"}, []string{"--fix", "-x"}, "w", false},
		{[]string{"--fix", "a", "--", "--wine"}, []string{"a", "--wine"}, "", true},
		{[]string{"", "-"}, []string{"", "-"}, "", false},
		{[]string{"a", "--unknown"}, nil, "", false},
		{[]string{"--lang", "fr", "a"}, nil, "", false},
		{[]string{"a", "b", "c"}, nil, "", false},
		{nil, nil, "", false},
	} {
		func() {
			fs := New("test", "ONE [TWO]", "")
			wine, fix := fs.String("wine", "", ""), fs.Bool("fix", false, "")
			lang := Choice(fs, "lang", "en", "the language", "en", "ja")
			defer func() {
				if e, ok := recover().(*exit.Error); (ok && e.Code == 2) != (c.want == nil) {
					t.Errorf("%q: %v", c.args, e)
				}
			}()
			got := Parse(fs, c.args, 1, 2)
			if !reflect.DeepEqual(got, c.want) || *wine != c.wine || *fix != c.fix || *lang != "en" {
				t.Errorf("%q: %q, wine %q, fix %v, lang %q", c.args, got, *wine, *fix, *lang)
			}
		}()
	}
}

func TestHelpAndErrors(t *testing.T) {
	fs := New("w4w test", "ONE", "What it does.\n\n  - a list")
	fs.Bool("fix", false, "repair it")
	if got, want := help(fs), "usage: w4w test [OPTION...] ONE\n\nWhat it does.\n\n  - a list\n\n  --fix\n    \trepair it\n"; got != want {
		t.Errorf("help %q, want %q", got, want)
	}
	defer func() {
		e, ok := recover().(*exit.Error)
		if want := "usage: w4w test [OPTION...] ONE\nw4w test: error: wrong number of arguments"; !ok || e.Code != 2 || e.Msg != want {
			t.Errorf("%v, want %q", e, want)
		}
	}()
	Parse(fs, nil, 1, 1)
}
