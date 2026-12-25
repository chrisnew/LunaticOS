// Package whistler is `w4w whistler-theme`: the Professional visual style
// ("Watercolor") of Windows Whistler build 2296, from the user's own CD, for
// XP's Display Properties. The style's file is left as it is; a converted copy
// (Convert) goes among the extracted files, which every prefix gets.
package whistler

import (
	"bytes"
	"fmt"
	"io"
	"os"
	"path/filepath"
	"regexp"

	"win4wine/w4w/internal/argparse"
	"win4wine/w4w/internal/exit"
	"win4wine/w4w/internal/extract"
	"win4wine/w4w/internal/winerun"
)

const description = `Convert the Professional visual style of Windows Whistler build 2296 for Display Properties.

SOURCE is the Whistler CD's ISO, a folder with its files, or the style itself
(I386/PRO.MS_, professional.mstheme). The converted copy goes to ASSETS/themes,
from where new prefixes get it, and with --prefix into an existing one too.
Choose it in Display Properties, on the Themes or the Appearance page.`

// media is the style on the CD, which setup installs as professional.mstheme.
const media = "i386/pro.ms_"

// isISO is whether FILE has an ISO 9660 volume descriptor.
func isISO(file string) bool {
	f, err := os.Open(file)
	if err != nil {
		return false
	}
	defer f.Close()
	mark := make([]byte, 5)
	_, err = io.ReadFull(io.NewSectionReader(f, 0x8001, 5), mark)
	return err == nil && string(mark) == "CD001"
}

// load is the visual style in SOURCE, unpacked; TEMPORARY is an empty folder.
func load(source, temporary string) ([]byte, error) {
	file, disc := source, extract.IsDir(source)
	if !disc && isISO(source) {
		disc = true
		// 7z makes no folder when the ISO lacks the file
		extract.ExtractISO(filepath.Join(temporary, "disc"), source, media, media)
		source = filepath.Join(temporary, "disc")
	}
	if disc {
		if file = extract.FindPath(source, media); file == "" {
			return nil, exit.Fail("no I386/PRO.MS_ there: this is not the CD of Whistler build 2296")
		}
	}
	data, err := os.ReadFile(file)
	if err != nil {
		return nil, err
	}
	if !bytes.HasPrefix(data, []byte("MSCF")) && !bytes.HasPrefix(data, []byte("SZDD")) {
		return data, nil
	}
	stage := filepath.Join(temporary, "style")
	extract.Run("cabextract", "-q", "-d", stage, file)
	files := extract.Files(stage)
	if len(files) != 1 {
		return nil, exit.Fail("%s: expected one file in it, found %d", file, len(files))
	}
	return os.ReadFile(files[0])
}

// themeFile is the Themes page's entry, made of XP's own LUNA: the same icons,
// pointers and sounds with this style, on its plain blue desktop.
func themeFile(luna []byte) []byte {
	for _, r := range [][2]string{
		{`DisplayName=[^\r\n]*`, "DisplayName=Whistler Professional"},
		{`Wallpaper=[^\r\n]*`, "Wallpaper="},
		{`Wallpaper\.MUI=[^\r\n]*\r?\n`, ""},
		{`Path=[^\r\n]*`, `Path=%ResourceDir%\Themes\Professional\Professional.msstyles`},
		{`ColorStyle=[^\r\n]*`, "ColorStyle=Default"},
		{`Size=NormalSize[^\r\n]*`, "Size=Default"},
	} {
		luna = regexp.MustCompile(`(?mi)^`+r[0]).ReplaceAllLiteral(luna, []byte(r[1]))
	}
	return luna
}

func install(themes string, style, theme []byte) {
	folder := filepath.Join(themes, "Professional")
	extract.MkdirAll(folder)
	// Beside it and renamed: a running session has the old one open.
	write := func(path string, data []byte) {
		extract.Must(os.WriteFile(path+".new", data, 0o644))
		extract.Must(os.Rename(path+".new", path))
		fmt.Println(path)
	}
	write(filepath.Join(folder, "Professional.msstyles"), style)
	if theme != nil {
		write(filepath.Join(themes, "Whistler Professional.theme"), theme)
	}
}

// Main runs `w4w whistler-theme [--prefix PREFIX] SOURCE [ASSETS]`.
func Main(args []string) int {
	parser := argparse.New("w4w whistler-theme", description)
	parser.Option(argparse.Arg{Help: "also install it into this prefix"}, "--prefix")
	parser.Positional("source", argparse.Arg{})
	parser.Positional("assets", argparse.Arg{Nargs: "?", Help: "w4w extract's output (default: .local/assets)"})
	parsed, failure := parser.Parse(args)
	if failure != nil {
		return failure.Code
	}
	source, assets, prefix := parsed.String("source"), parsed.String("assets"), parsed.String("prefix")
	if assets == "" {
		assets = filepath.Join(winerun.Root(), ".local/assets")
	}
	if !extract.Exists(source) {
		return exit.Report("w4w whistler-theme", exit.Fail("%s does not exist", source))
	}
	if !extract.IsDir(filepath.Join(assets, "themes")) {
		return exit.Report("w4w whistler-theme", exit.Fail("%s has no themes: run w4w extract with your XP media first", assets))
	}
	folders := []string{filepath.Join(assets, "themes")}
	if prefix != "" {
		// Wine's own folder and ours; on a file system without case both
		// names are the same one, which is written twice.
		for _, name := range []string{"Resources/Themes", "resources/themes"} {
			if folder := filepath.Join(prefix, "drive_c/windows", name); extract.IsDir(folder) {
				folders = append(folders, folder)
			}
		}
		if len(folders) == 1 {
			return exit.Report("w4w whistler-theme", exit.Fail("%s is not an XP prefix", prefix))
		}
	}

	temporary, err := os.MkdirTemp("", "w4w-whistler-")
	extract.Must(err)
	defer os.RemoveAll(temporary)
	data, err := load(source, temporary)
	if err == nil {
		data, err = Convert(data)
	}
	if err != nil {
		return exit.Report("w4w whistler-theme", exit.Fail("%v", err))
	}
	var theme []byte
	if luna := filepath.Join(assets, "themes/luna.theme"); extract.IsFile(luna) {
		text, err := os.ReadFile(luna)
		extract.Must(err)
		theme = themeFile(text)
	}
	for _, folder := range folders {
		install(folder, data, theme)
	}
	return 0
}
