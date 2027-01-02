// Package display is `w4w display`: set
// classic/Luna, the Start menu, the DPI, the font smoothing and WPF's
// rendering of a dedicated prefix; only what is given changes.
package display

import (
	"errors"
	"fmt"
	"os"
	"path/filepath"
	"strconv"

	"win4wine/w4w/internal/cli"
	"win4wine/w4w/internal/exit"
	"win4wine/w4w/internal/files"
	"win4wine/w4w/internal/winerun"
	"win4wine/w4w/internal/xpprefix"
)

const description = `Set classic/Luna, the Start menu, the DPI, the font smoothing and WPF's rendering of a dedicated prefix; only what is given changes.

Restart the session afterwards.`

// Main runs `w4w display [--theme ...] [--menu ...] [--dpi N] [--font-rendering ...] [--font-smoothing ...] [--wpf-rendering ...]`.
func Main(args []string) int {
	fs := cli.New("w4w display", "", description)
	themeOption := cli.Choice(fs, "theme", "", "the desktop's look", "classic", "luna")
	menuOption := cli.Choice(fs, "menu", "", "Start menu layout, independent of theme", "classic", "xp")
	dpi := ""
	fs.Func("dpi", "96, 120, 144, 192 or any value from 19 to 480", func(s string) error {
		// XP offers 96 (normal) and 120 (large); its custom setting takes 20% to 500% of 96.
		n, err := strconv.Atoi(s)
		if err != nil || n < 19 || n > 480 {
			return errors.New("DPI must be between 19 and 480, as XP allows")
		}
		dpi = strconv.Itoa(n)
		return nil
	})
	renderingOption := cli.Choice(fs, "font-rendering", "", "prefix-wide Wine synthetic bold/italic antialiasing policy", "xp", "wine")
	smoothingOption := cli.Choice(fs, "font-smoothing", "",
		"XP's screen font smoothing (Display Properties, Effects): standard, the default, or ClearType", "standard", "cleartype")
	wpfOption := cli.Choice(fs, "wpf-rendering", "",
		"how .NET programs with WPF draw: with Direct3D, the default, or in software, for graphics chips on which they come out garbled",
		"hardware", "software")
	cli.Parse(fs, args, 0, 0)
	theme, menu, rendering, smoothing, wpf := *themeOption, *menuOption, *renderingOption, *smoothingOption, *wpfOption

	if os.Getenv("WINEPREFIX") == "" {
		return exit.Report("", exit.Fail("WINEPREFIX is not set"))
	}
	prefix := files.ResolveExisting(os.Getenv("WINEPREFIX"))
	if !files.IsFile(filepath.Join(prefix, "xp-shell.json")) {
		return exit.Report("", exit.Fail("Not a dedicated XP prefix"))
	}
	if theme == "luna" && !files.IsFile(filepath.Join(prefix, "drive_c/windows/Resources/Themes/Luna/luna.msstyles")) {
		return exit.Report("", exit.Fail("Luna must be extracted from your local XP media first"))
	}
	root := winerun.Root()
	themeHelper := filepath.Join(root, ".local/bridge/theme-settings.exe")
	if theme != "" && !files.IsFile(themeHelper) {
		return exit.Report("", exit.Fail("Build bridge-wm before selecting a theme"))
	}
	wine := os.Getenv("WINE")
	if _, ok := os.LookupEnv("WINE"); !ok {
		wine = "wine"
	}
	env := winerun.Env(nil, "WINEDLLOVERRIDES=explorer,shell32,shdocvw,browseui,shlwapi,uxtheme=b;mscoree,mshtml=")
	run := func(e []string, cmd ...string) {
		if _, err := winerun.Run(winerun.Opts{Env: e, Check: true}, cmd...); err != nil {
			panic(err)
		}
	}
	reg := func(key, name, value, kind string) {
		run(env, wine, "reg", "add", key, "/v", name, "/t", kind, "/d", value, "/f")
	}
	// setup.sh may change the settings before the additions: in a prefix of
	// another Wine build the first program would have Wine update it.
	xpprefix.UpdatePrefix(prefix, wine)
	if rendering != "" {
		value := "Y"
		if rendering == "xp" {
			value = "N"
		}
		reg(`HKCU\Software\Wine\Fonts`, "AntialiasFakeBoldOrItalic", value, "REG_SZ")
	}
	if menu != "" {
		helper := filepath.Join(root, ".local/bridge/menu-settings.exe")
		if !files.IsFile(helper) {
			return exit.Report("", exit.Fail("Build bridge-wm before selecting a Start menu"))
		}
		classic := "0"
		if menu == "classic" {
			classic = "1"
		}
		reg(`HKCU\Software\Microsoft\Windows\CurrentVersion\Policies\Explorer`, "NoSimpleStartMenu", classic, "REG_DWORD")
		// n,b: in a 64-bit prefix Wine starts the 32-bit helper through the 64-bit
		// start.exe, which has no native shell32 and must keep the builtin one.
		menuEnv := winerun.Env(env, "WINEDLLOVERRIDES=shell32,shlwapi=n,b;explorer=b;mscoree,mshtml=")
		run(menuEnv, wine, helper, menu)
	}
	if dpi != "" {
		reg(`HKCU\Control Panel\Desktop`, "LogPixels", dpi, "REG_DWORD")
		// Where XP keeps it, and its Display Properties shows it (Settings, Advanced).
		reg(`HKLM\System\CurrentControlSet\Hardware Profiles\Current\Software\Fonts`, "LogPixels", dpi, "REG_DWORD")
		reg(`HKLM\Software\Microsoft\Windows NT\CurrentVersion\FontDPI`, "LogPixels", dpi, "REG_DWORD")
	}
	if smoothing != "" {
		// What XP's Display Properties write (SPI_SETFONTSMOOTHING and
		// SPI_SETFONTSMOOTHINGTYPE): ClearType with XP's RGB order. The shell's
		// session reads them when it starts (Wine patch 0062, session/dpi.c).
		desktop := `HKCU\Control Panel\Desktop`
		reg(desktop, "FontSmoothing", "2", "REG_SZ")
		kind := "1"
		if smoothing == "cleartype" {
			kind = "2"
		}
		reg(desktop, "FontSmoothingType", kind, "REG_DWORD")
		reg(desktop, "FontSmoothingOrientation", "1", "REG_DWORD")
	}
	if wpf != "" {
		// Microsoft's documented switch, read by every WPF, .NET Framework's and .NET's.
		disable := "0"
		if wpf == "software" {
			disable = "1"
		}
		reg(`HKCU\Software\Microsoft\Avalon.Graphics`, "DisableHWAcceleration", disable, "REG_DWORD")
	}
	if theme != "" {
		run(winerun.Env(env, "WIN4WINE_EXTERNAL_SHELL=1"), wine, themeHelper, theme)
		// The wallpaper of XP's themes: none over the classic theme's blue-grey
		// (Windows Classic.theme), Bliss with Windows XP's (luna.theme), here the
		// bitmap `w4w stage` makes of it as XP does for the default user.
		wallpaper := ""
		if theme != "classic" {
			wallpaper = `C:\users\` + winerun.LoginName() + `\AppData\Local\Microsoft\Wallpaper1.bmp`
		}
		reg(`HKCU\Control Panel\Desktop`, "Wallpaper", wallpaper, "REG_SZ")
		reg(`HKCU\Control Panel\Desktop`, "WallpaperStyle", "2", "REG_SZ")
		reg(`HKCU\Control Panel\Desktop`, "TileWallpaper", "0", "REG_SZ")
	}
	fmt.Println("Display settings saved. Restart the dedicated Wine session to apply.")
	return 0
}
