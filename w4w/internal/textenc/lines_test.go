package textenc

import (
	"math/rand"
	"regexp"
	"slices"
	"testing"
)

// TestLines compares Lines with the regular expression that says what ends a
// line, on texts of line ends, letters and bytes that are not UTF-8.
func TestLines(t *testing.T) {
	end := regexp.MustCompile(`\r\n|[\n\r\v\f\x1c-\x1e\x{85}\x{2028}\x{2029}]`)
	parts := []string{"a", "bc", "é", "\xff", "\x85", "\r", "\n", "\r\n", "\v", "\f", "\x1c", "\x1f",
		"\u0085", "\u2028", "\u2029", "\u2030"}
	random := rand.New(rand.NewSource(1))
	for range 20000 {
		text := ""
		for range random.Intn(8) {
			text += parts[random.Intn(len(parts))]
		}
		want := end.Split(text, -1)
		if want[len(want)-1] == "" {
			want = want[:len(want)-1]
		}
		if got := Lines(text); !slices.Equal(got, want) {
			t.Fatalf("Lines(%q) = %q, want %q", text, got, want)
		}
	}
}
