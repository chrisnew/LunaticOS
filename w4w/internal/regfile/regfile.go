// Package regfile reads values from a prefix's registry files (system.reg,
// user.reg) without starting Wine.
package regfile

import (
	"os"
	"strings"
)

// Values are the values of KEY (as a section of the file names it, with its
// backslashes doubled) in the registry file at PATH, by name, as they are
// written there (quoted strings, dword:...). Nothing for a missing file.
func Values(path, key string) map[string]string {
	values := map[string]string{}
	data, err := os.ReadFile(path)
	if err != nil {
		return values
	}
	_, section, found := strings.Cut("\n"+string(data), "\n["+key+"]")
	if !found {
		return values
	}
	section, _, _ = strings.Cut(section, "\n[")
	for _, line := range strings.Split(section, "\n") {
		if strings.HasPrefix(line, `"`) {
			if name, value, ok := strings.Cut(line[1:], `"=`); ok {
				values[name] = strings.TrimSuffix(value, "\r")
			}
		}
	}
	return values
}
