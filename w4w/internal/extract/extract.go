// Package extract is `w4w extract`: extract
// only from a user supplied local XP SP3 ISO or Windows directory.
package extract

import (
	"errors"
	"fmt"
	"os"
	"path/filepath"
	"slices"
	"sort"
	"strings"

	"win4wine/w4w/internal/cli"
	"win4wine/w4w/internal/exit"
	"win4wine/w4w/internal/files"
	"win4wine/w4w/internal/jsonfile"
	"win4wine/w4w/internal/media"
	"win4wine/w4w/internal/omap"
	"win4wine/w4w/internal/pe"
	"win4wine/w4w/internal/textenc"
	"win4wine/w4w/internal/xmltree"
	"win4wine/w4w/internal/xpcomponents"
)

const description = "Extract only from a user supplied local XP SP3 ISO or Windows directory."

type file struct{ name, group string }

func group(g string, names ...string) []file {
	out := make([]file, len(names))
	for i, n := range names {
		out[i] = file{n, g}
	}
	return out
}

func keys(names ...string) []string { return names }

func fromKeys(names []string, g string) []file { return group(g, names...) }

func concat(lists ...[]file) []file {
	var out []file
	for _, l := range lists {
		out = append(out, l...)
	}
	return out
}

func accessories() []string {
	var out []string
	for _, c := range xpcomponents.Components {
		out = append(out, c.INF)
	}
	return append(out, xpcomponents.Syssetup)
}

// shellFiles are the file names and the group (folder) each goes to, in order.
var shellFiles = concat(
	group("windows", "explorer.exe"),
	fromKeys(keys("shell32.dll", "browseui.dll", "shdocvw.dll", "shlwapi.dll",
		"browselc.dll", "shdoclc.dll", "msgina.dll", "comctl32.dll", "linkinfo.dll", "uxtheme.dll", "shellstyle.dll", "explorer.exe.manifest",
		// The icons of My Documents and My Pictures, and Send To's "My Documents".
		"mydocs.dll",
		// The login screen reads images and strings from these (greeter/).
		"logonui.exe", "winlogon.exe",
		// DirectUser: draws the folder task pane (common tasks).
		"duser.dll"), "system32"),
	// XP's Display Properties (Themes, Desktop, Screen Saver, Appearance, Settings) and
	// System Properties with its Remote tab. telephon.cpl is only read for its icon.
	fromKeys(keys("desk.cpl", "themeui.dll", "deskadp.dll", "deskmon.dll", "logon.scr", "sysdm.cpl", "remotepg.dll",
		"telephon.cpl"), "cpl"),
	// XP's other screen savers, listed by the Screen Saver tab (`w4w extras`
	// puts them in syswow64 with logon.scr, "Windows XP").
	fromKeys(keys("scrnsave.scr", "ss3dfo.scr", "ssbezier.scr", "ssflwbox.scr", "ssmarque.scr",
		"ssmypics.scr", "ssmyst.scr", "sspipes.scr", "ssstars.scr", "sstext3d.scr"), "screensavers"),
	// Icons and dialog templates of the notification area's network, battery
	// and volume icons, and the icons and texts of its hotplug balloons
	// (xp-explorer/helpers/xptray.c). And winsrv.dll, for its "End Program"
	// dialog and texts, and win32k.sys, for the "(Not Responding)" of a hung
	// window's title, a message of its message table (bridge-wm/hung.c). And
	// a connection's Properties (xp-explorer/helpers/netprops.c): netcfgx.dll's
	// TCP/IP pages and texts, and the network INFs that name the items. And
	// irprops.cpl, whose icons are the Bluetooth devices' pictures in our
	// Bluetooth Devices (xp-explorer/helpers/lunaticbt.c, which takes its pages
	// and texts from xpsp2res.dll); it stays in C:\xp\tray, beside Wine's own.
	fromKeys(keys("stobject.dll", "powercfg.cpl", "batmeter.dll", "netshell.dll", "sndvol32.exe", "xpsp2res.dll",
		"hotplug.dll", "newdev.dll", "winsrv.dll", "win32k.sys", "netcfgx.dll", "nettcpip.inf",
		"netmscli.inf", "netserv.inf", "netpschd.inf", "irprops.cpl"), "tray"),
	// Internet Explorer 6 for the desktop's Internet icon, installed beside its
	// iexplore.exe (`w4w extras`), never over Wine's system DLLs; and
	// mshta.exe, which shows LunaticOS's Help and Support pages with its engine.
	fromKeys(keys("iexplore.exe", "mshta.exe", "mshtml.dll", "mshtmled.dll", "mshtmler.dll", "mshtml.tlb", "jscript.dll",
		"vbscript.dll", "urlmon.dll", "wininet.dll", "mlang.dll", "msls31.dll", "iepeers.dll",
		"imgutil.dll", "pngfilt.dll", "msrating.dll", "dxtrans.dll", "dxtmsft.dll",
		"iedkcs32.dll"), "ie"),
	// Windows Media Player 9 (and 6.4, mplayer2.exe) with the Windows Media Format
	// runtime and decoders, installed beside wmplayer.exe (`w4w extras`).
	fromKeys(keys("wmplayer.exe", "mplayer2.exe", "wmp.dll", "wmploc.dll", "wmpcore.dll", "wmpui.dll",
		"wmpband.dll", "wmpasf.dll", "wmpdxm.dll", "wmpns.dll", "wmpcd.dll", "wmpshell.dll",
		"mpvis.dll", "wmvcore.dll", "wmasf.dll", "wmnetmgr.dll", "wmidx.dll", "wmerror.dll",
		"wmerrenu.dll", "qasf.dll", "msnetobj.dll", "dxmasf.dll", "wmadmod.dll", "wmvdmod.dll",
		"wmv8dmod.dll", "wmspdmod.dll", "mp43dmod.dll", "msscp.dll", "drmclien.dll",
		"drmstor.dll", "blackbox.dll", "drmv2clt.dll", "setup_wm.exe", "unregmp2.exe",
		"custsat.dll", "wmp.inf"), "wmp"),
	// XP's Regional and Language Options with its Text Services and Input
	// Languages (input.dll) and what they load, and the INFs that list XP's
	// keyboard layouts (`w4w extras`).
	fromKeys(keys("intl.cpl", "input.dll", "syssetup.dll", "sfcfiles.dll", "intl.inf", "hivesys.inf"), "intl"),
	// XP's "Map Network Drive" and "Disconnect Network Drives" dialogs, which
	// Wine's mpr.dll asks mprui.dll for (patch 0172), and what mprui loads that
	// Wine does not have; and XP's Sharing tab, ntshrui.dll (`w4w extras`).
	fromKeys(keys("mprui.dll", "netplwiz.dll", "netui0.dll", "netui1.dll", "netui2.dll", "netrap.dll",
		"ntshrui.dll"), "network"),
	// XP's own settings dialogs for the Control Panel, whose changes reach the
	// Linux system through Wine patch 0220 and session/settings.c (`w4w extras`).
	// Date and Time; Mouse and Keyboard, which load devmgr.dll (Hardware tab,
	// whose devices Wine patch 0242 matches against msmouse.inf and keyboard.inf,
	// under input.inf's USB input device; their class icons are XP's
	// setupapi.dll's, which the prefix keeps apart from Wine's); Sounds and Audio
	// Devices, which reads its devices' list from mmdriver.inf (and opens Volume
	// Control, sndvol32.exe of the tray group); System Properties' Computer Name
	// tab, netid.dll (sysdm.cpl itself is in 'cpl'); and the Command Prompt's
	// Properties and Defaults, console.dll, which Wine's conhost opens (patch U0105).
	fromKeys(keys("timedate.cpl", "main.cpl", "devmgr.dll", "mmsys.cpl", "mmdriver.inf", "netid.dll",
		"msmouse.inf", "keyboard.inf", "input.inf", "setupapi.dll", "console.dll"), "settings"),
	// XP's "Enter Network Password" dialog, whose banner of keys the permission
	// prompt draws (greeter/permission.c).
	group("credui", "credui.dll"),
	// XP's Printers and Faxes: its folder, queue and property windows, which
	// Wine's printui.dll does not have (`w4w extras`, plans/printers.md).
	fromKeys(keys("printui.dll", "compstui.dll"), "print"),
	// XP's registry defaults (sounds, Explorer settings, file types and their
	// icons), read by `w4w extras`.
	fromKeys(keys("hivedef.inf", "hivesft.inf", "hivecls.inf"), "inf"),
	// XP's proxies for the shell's COM interfaces. Taskbar Properties' Customize
	// Notifications reaches the notification area through two that Wine's lacks.
	group("com", "actxprxy.dll"),
	// Image thumbnails and previews in folder windows (and Windows Picture and Fax Viewer).
	group("shell", "shimgvw.dll"),
	// XP's Photo Printing Wizard, Picture Tasks' "Print pictures" (`w4w extras`, plans/mshtml.md).
	group("shell", "photowiz.dll"),
	// shell32 shows no Format dialog without it (`w4w extras`, plans/floppy.md).
	group("shell", "diskcopy.dll"),
	// Send To's "Desktop (create shortcut)" and "Mail Recipient", which is also the
	// task pane's "E-mail this file" (`w4w extras`, plans/send-to.md).
	group("shell", "sendmail.dll"),
	// XP's Windows Classic theme for Display Properties (CLASSIC.THE_ on the CD).
	group("themes", "classic.the"),
	fromKeys(keys("tahoma.ttf", "tahomabd.ttf", "msgothic.ttc", "marlett.ttf",
		"trebuc.ttf", "trebucbd.ttf", "trebucit.ttf", "trebucbi.ttf", "arial.ttf"), "fonts"),
	group("themes/Luna", "luna.msstyles"), group("themes", "luna.theme"),
	// XP's default wallpaper and its 23 default user account pictures (48x48).
	// The other wallpapers are in shl_img.inf (copyWallpapers).
	group("web/wallpaper", "bliss.jpg", "shl_img.inf"),
	// Only the cursors are read from user32.dll (greeter/cursors.c); it is kept out of
	// system32, whose DLLs `w4w create` copies into the prefix.
	group("resources", "user32.dll"),
	fromKeys(keys("airplane.bmp", "astro.bmp", "beach.bmp", "butterfl.bmp", "car.bmp", "cat.bmp",
		"chess.bmp", "dirtbike.bmp", "dog.bmp", "drip.bmp", "duck.bmp", "fish.bmp",
		"frog.bmp", "guitar.bmp", "horses.bmp", "kick.bmp", "liftoff.bmp", "palmtree.bmp",
		"pnkflowr.bmp", "redflowr.bmp", "skater.bmp", "snwflake.bmp", "soccer.bmp"), "pictures"),
	// XP's database components, which many programs of its time expect: ADO and
	// OLE DB (MDAC 2.8, as MDAC.INF lists them), DAO and the Jet 4.0 engine
	// (`w4w extras`, plans/jet.md).
	fromKeys(keys("msado15.dll", "msader15.dll", "msador15.dll", "msadomd.dll", "msadox.dll", "msadrh15.dll",
		"msjro.dll", "msado20.tlb", "msado21.tlb", "msado25.tlb", "msado26.tlb", "msado27.tlb",
		"msadce.dll", "msadcer.dll", "msadcf.dll", "msadcfr.dll", "msadco.dll", "msadcor.dll",
		"oledb32.dll", "oledb32r.dll", "msdadc.dll", "msdaenum.dll", "msdaer.dll", "msdaosp.dll",
		"msdaps.dll", "msdasc.dll", "msdasql.dll", "msdasqlr.dll", "msdatt.dll", "msdaurl.dll",
		"msxactps.dll", "msdatl3.dll", "msdart.dll", "dao360.dll", "msjet40.dll",
		"msjetoledb40.dll", "msjint40.dll", "msjter40.dll", "msjtes40.dll", "mswstr10.dll",
		"mswdat10.dll", "msrd2x40.dll", "msrd3x40.dll", "msrepl40.dll", "msexch40.dll",
		"msexcl40.dll", "msltus40.dll", "mspbde40.dll", "mstext40.dll", "msxbde40.dll",
		"expsrv.dll", "vbajet32.dll"), "data"),
	// XP's DirectPlay, for the network games of its time: Wine's cannot create a
	// session, and does not do IPX (`w4w extras`, plans/ipx.md).
	fromKeys(keys("dplayx.dll", "dpwsockx.dll", "dplaysvr.exe", "dpmodemx.dll", "dpserial.dll"), "directplay"),
	// XP's accessories and games: the INFs of its optional components, from which
	// copy_accessories() takes the files they install (`w4w xp-components`,
	// plans/accessories.md).
	fromKeys(accessories(), "accessories"),
	// XP's General MIDI sound set (Roland GS), for MIDI and DirectMusic.
	group("midi", "gm.dls"),
	// XP's Search Companion (plans/search-companion.md): srchasst.inf and the
	// files it copies, which `w4w extras` puts where it says, and XP's msxml3,
	// for XP Explorer only: the companion's pages are WD-xsl, which Wine's
	// msxml3 cannot transform. Names of an English XP; other languages' differ.
	fromKeys(keys("srchasst.inf", "srchui.dll", "srchctls.dll", "msgr3en.dll", "nls302en.lex",
		"rover.acs", "courtney.acs", "earl.acs",
		"balloon.xsl", "bar.xsl", "charchsr.xml", "charctxt.xml", "error.xml", "finish.xml", "indxsvc.xml",
		"inetfind.xml", "inetopts.xml", "inetpref.xml", "inetsrch.xml", "intents.xml", "intro.xml", "lcladv.xml",
		"lcladvd.xml", "lcladvdf.xml", "lcladvmm.xml", "lclcomp.xml", "lcldate.xml", "lcldocs.xml", "lclkwrds.xml",
		"lcllook.xml", "lclmm.xml", "lclmode.xml", "lclother.xml", "lclprog.xml", "lclrfine.xml", "lclsize.xml",
		"lclsrch.xml", "lcltechy.xml", "msxml3.dll", "msxml3r.dll"), "search"),
	// Microsoft Agent, which draws the Search Companion's Rover (`w4w extras`
	// installs it in %windir%\msagent, as XP's setup does), with its English,
	// German and Japanese resources.
	fromKeys(keys("agentsvr.exe", "agentanm.dll", "agentctl.dll", "agentdp2.dll", "agentdpv.dll", "agentmpx.dll",
		"agentpsh.dll", "agentsr.dll", "agtctl15.tlb", "agtintl.dll", "mslwvtts.dll",
		"agt0409.dll", "agt0407.dll", "agt0411.dll"), "agent"),
	// XP's Management Console, which shows our Linux Services (`w4w extras`,
	// plans/mmc.md), and XP's snap-ins that work here: Services and Shared
	// Folders (filemgmt.dll, with shrpubw.exe, the wizard behind New File Share),
	// Event Viewer (els.dll) and Certificates (certmgr.dll, with certcli.dll, which it
	// links to). aclui.dll is Shared Folders' page
	// of permissions: Wine's shows no check boxes and changes nothing.
	fromKeys(keys("mmc.exe", "mmcbase.dll", "mmcndmgr.dll", "mfc42u.dll", "filemgmt.dll", "els.dll", "aclui.dll",
		"shrpubw.exe", "certmgr.dll", "certcli.dll"), "mmc"),
	// Scheduled Tasks, the folder and its wizard, on Wine's scheduler (`w4w
	// extras`, plans/control-panel.md).
	fromKeys(keys("mstask.dll"), "tasks"),
	// Backup, with the client DLL of Removable Storage that it links to and its
	// help (`w4w extras`, plans/control-panel.md); its mfc42u.dll is "mmc"'s.
	fromKeys(keys("ntbackup.exe", "ntmsapi.dll", "ntbackup.hlp"), "backup"),
	// The icon of System Restore, which our rstrui.exe gets (`w4w extras`,
	// xp-explorer/helpers/restore.c).
	fromKeys(keys("rstrui.exe"), "restore"),
	// Windows Image Acquisition, whose service and folder show the cameras in
	// My Computer (`w4w extras`, plans/webcam.md).
	fromKeys(keys("sti.dll", "wiaservc.dll", "wiavusd.dll", "wiavideo.dll", "wiadefui.dll", "wiashext.dll", "wiaacmgr.exe",
		"camocx.dll", "wiasf.ax"), "camera"),
	// TWAIN's helper programs: Office XP's Photo Editor scans only where they are
	// (`w4w extras`, plans/twain.md).
	fromKeys(keys("twunk_16.exe", "twunk_32.exe"), "scan"),
	// The Windows XP Tour's start window; its movies and pages are tourFiles.
	fromKeys(keys("tourstrt.exe"), "tour"),
	// XP's Security Center window, which our wscui.cpl opens and answers
	// (xp-explorer/helpers/lunaticwsc.c), and Automatic Updates, whose page our wuaucpl.cpl
	// shows (lunaticwu.c).
	fromKeys(keys("wscui.cpl", "wuaucpl.cpl"), "security"),
	group("themes/Luna/Shell/NormalColor", "blue_ss.dll"),
	group("themes/Luna/Shell/Homestead", "home_ss.dll"),
	group("themes/Luna/Shell/Metallic", "metal_ss.dll"),
)

// filesMap is FILES as the dict: a later name replaces an earlier one's group in its place.
func filesMap() *omap.Map[string, string] {
	m := omap.New[string, string]()
	for _, f := range shellFiles {
		m.Set(f.name, f.group)
	}
	return m
}

// westernFonts: Western XP fonts where Japanese XP uses MS UI Gothic: the
// Luna theme's Franklin Gothic Medium (Start panel), the Welcome screen's
// Arial with its bold and italic faces, Microsoft Sans Serif behind MS Shell
// Dlg, and the console's Lucida Console.
var westernFonts = group("fonts", "framd.ttf", "framdit.ttf", "arialbd.ttf", "arialbi.ttf", "ariali.ttf",
	"micross.ttf", "lucon.ttf", "vgaoem.fon")

// The console's raster Terminal fonts of the OEM code page, which Wine does not
// have: font.inf's Font.CP437.Files and Font.CP850.Files, all sizes that the
// Font page of a Command Prompt's Properties lists.
var (
	fonts437 = group("fonts", "dosapp.fon", "cga40woa.fon", "cga80woa.fon", "ega40woa.fon", "ega80woa.fon")
	fonts850 = group("fonts", "vga850.fon", "app850.fon", "cga40850.fon", "cga80850.fon", "ega40850.fon",
		"ega80850.fon")
)

// languageFiles is LANGUAGE_FILES. Japanese XP's MS Mincho (MS 明朝), which
// Japanese programs and documents ask for; without it Wine gave them a font
// without Japanese.
var languageFiles = map[string][]file{
	"en": concat(westernFonts, fonts437),
	"de": concat(westernFonts, fonts850),
	"ja": group("fonts", "msmincho.ttc"),
}

// AddedGroups are ADDED_GROUPS: groups a later version added; setup.sh adds
// them to an earlier extraction (--only).
var AddedGroups = []string{"cpl", "tray", "ie", "wmp", "inf", "shell", "media", "duser", "intl", "themes",
	"screensavers", "com", "network", "credui", "print", "data", "accessories", "midi", "settings", "fonts", "search", "agent",
	"directplay", "mmc", "tasks", "security", "backup", "restore", "tour", "camera", "scan", wallpaperGroup, helpGroup}

// wallpaperGroup holds XP's wallpapers. setup.sh leaves it out when the medium is gone.
const wallpaperGroup = "web/wallpaper"

// helpGroup holds the files of Windows Help (helpFiles).
const helpGroup = "help"

// mediaFiles are XP's sounds: what LAYOUT.INF installs into %windir%\Media
// (directory 26).
func mediaFiles(paths []string) *omap.Map[string, string] {
	return layoutFiles(paths, func(name, directory string) bool {
		return directory == "26" && strings.HasSuffix(name, ".wav")
	})
}

// helpFiles are Windows Help's files, what LAYOUT.INF installs into
// %windir%\Help (directory 21): "What's This?" in the dialogs shows their topics.
func helpFiles(paths []string) *omap.Map[string, string] {
	return layoutFiles(paths, func(name, directory string) bool {
		return directory == "21" && strings.HasSuffix(name, ".hlp")
	})
}

// tourFolders are LAYOUT.INF's directories of the Windows XP Tour, and their
// names in %windir%\Help\Tours: the animated tour and the one of pages.
var tourFolders = []struct{ directory, name string }{{"91", "mmTour"}, {"92", "htmlTour"}}

// tourFiles are the Windows XP Tour's movies and pages, which the CD has under
// other names: {name on the CD: folder/name}. Of two files with one name, the
// later one stays, as when setup copies both.
func tourFiles(paths []string) *omap.Map[string, string] {
	targets := omap.New[string, string]() // {folder/name: name on the CD}
	for _, f := range tourFolders {
		for name, installed := range layoutFiles(paths, func(_, directory string) bool { return directory == f.directory }).All() {
			targets.Set(f.name+"/"+installed, name)
		}
	}
	files := omap.New[string, string]()
	for target, name := range targets.All() {
		files.Set(name, target)
	}
	return files
}

// layoutFiles are the files of LAYOUT.INF that WANTED(name, directory ID)
// takes: {name on the CD: the name setup gives it}, in LAYOUT.INF's order.
func layoutFiles(paths []string, wanted func(name, directory string) bool) *omap.Map[string, string] {
	renamed := omap.New[string, string]()
	var layout string
	for _, p := range paths {
		if strings.ToLower(Name(p)) == "layout.inf" {
			layout = p
			break
		}
	}
	if layout == "" {
		return renamed
	}
	data, err := os.ReadFile(layout)
	Must(err)
	strs := map[string]string{}
	found := omap.New[string, string]()
	section := ""
	for _, raw := range textenc.Lines(textenc.Latin1(data)) {
		line := strings.TrimSpace(strings.SplitN(raw, ";", 2)[0])
		if strings.HasPrefix(line, "[") {
			section = strings.ToLower(strings.Trim(line, "[]"))
		} else if section == "strings" && strings.Contains(line, "=") {
			kv := strings.SplitN(line, "=", 2)
			strs[strings.ToLower(strings.TrimSpace(kv[0]))] = strings.Trim(strings.TrimSpace(kv[1]), `"`)
		} else if strings.HasPrefix(section, "sourcedisksfiles") && strings.Contains(line, "=") {
			kv := strings.SplitN(line, "=", 2)
			name, value := strings.TrimSpace(kv[0]), strings.TrimSpace(kv[1])
			fields := strings.Split(value, ",")
			for i := range fields {
				fields[i] = strings.TrimSpace(fields[i])
			}
			if len(fields) > 7 && wanted(strings.ToLower(name), fields[7]) {
				v := ""
				if len(fields) > 10 {
					v = fields[10]
				}
				found.Set(strings.ToLower(name), v)
			}
		}
	}
	for name, rename := range found.All() {
		key := strings.ToLower(strings.Trim(rename, "%"))
		switch {
		case strings.HasPrefix(rename, "%"):
			if s, ok := strs[key]; ok {
				renamed.Set(name, s)
			} else {
				renamed.Set(name, name)
			}
		case rename != "":
			renamed.Set(name, rename)
		default:
			renamed.Set(name, name)
		}
	}
	return renamed
}

// languageFilesOf is language_files(output): the files of the extraction's
// language, or none when it is not known.
func languageFilesOf(output string) (out []file) {
	defer func() {
		if r := recover(); r != nil {
			out = nil
		}
	}()
	lang, err := media.Language(output)
	if err != nil {
		return nil
	}
	return languageFiles[lang]
}

// missingGroups are the AddedGroups an extraction made before them lacks.
func missingGroups(output string) []string {
	fonts := []string{}
	for _, f := range languageFilesOf(output) {
		fonts = append(fonts, "fonts/"+f.name)
	}
	checks := map[string][]string{
		"cpl": {"cpl/desk.cpl", "cpl/sysdm.cpl", "cpl/remotepg.dll", "cpl/telephon.cpl"},
		"tray": {"tray/hotplug.dll", "tray/winsrv.dll", "tray/win32k.sys", "tray/netcfgx.dll", "tray/nettcpip.inf",
			"tray/irprops.cpl"},
		"ie": {"ie/iexplore.exe", "ie/mshta.exe"}, "wmp": {"wmp/wmplayer.exe"}, "inf": {"inf/hivecls.inf"},
		"shell": {"shell/shimgvw.dll", "shell/photowiz.dll", "shell/diskcopy.dll", "shell/sendmail.dll"},
		"media": {"media"}, "duser": {"system32/duser.dll"}, "intl": {"intl/input.dll"},
		"themes": {"themes/Windows Classic.theme"}, "screensavers": {"screensavers/ssstars.scr"},
		"com": {"com/actxprxy.dll"}, "network": {"network/ntshrui.dll"}, "credui": {"credui/credui.dll"},
		"print": {"print/printui.dll", "print/compstui.dll"},
		"settings": {"settings/timedate.cpl", "settings/main.cpl", "settings/devmgr.dll",
			"settings/mmsys.cpl", "settings/mmdriver.inf", "settings/netid.dll",
			"settings/msmouse.inf", "settings/keyboard.inf", "settings/input.inf", "settings/setupapi.dll",
			"settings/console.dll"},
		"fonts": fonts,
		"data":  {"data/msado15.dll", "data/msjet40.dll", "data/msjetoledb40.dll"},
		"search": {"search/srchasst.inf", "search/srchui.dll", "search/rover.acs", "search/intro.xml",
			"search/msxml3.dll"},
		"agent": {"agent/agentsvr.exe", "agent/agentdpv.dll"},
		"accessories": {"accessories/accessor.inf", "accessories/mspaint.exe", "accessories/appwiz.cpl",
			"accessories/synceng.dll", "accessories/banana.ani", "accessories/cmd.exe",
			"accessories/more.com", "accessories/ulib.dll", "accessories/taskmgr.exe",
			"accessories/msoe50.inf", "accessories/msimn.exe", "accessories/wab.exe", "accessories/msident.dll"},
		"midi":       {"midi/gm.dls"},
		"directplay": {"directplay/dplayx.dll", "directplay/dpwsockx.dll", "directplay/dplaysvr.exe"},
		"mmc": {"mmc/mmc.exe", "mmc/mmcbase.dll", "mmc/mmcndmgr.dll", "mmc/mfc42u.dll",
			"mmc/filemgmt.dll", "mmc/els.dll", "mmc/aclui.dll", "mmc/shrpubw.exe",
			"mmc/certmgr.dll", "mmc/certcli.dll"},
		"tasks":        {"tasks/mstask.dll"},
		"security":     {"security/wscui.cpl", "security/wuaucpl.cpl"},
		"backup":       {"backup/ntbackup.exe", "backup/ntmsapi.dll", "mmc/mfc42u.dll"},
		"restore":      {"restore/rstrui.exe"},
		"camera":       {"camera/wiaservc.dll", "camera/wiashext.dll", "camera/wiasf.ax"},
		"scan":         {"scan/twunk_16.exe", "scan/twunk_32.exe"},
		"tour":         {"tour/tourstart.exe", "tour/mmTour/tour.exe", "tour/mmTour/intro.swf", "tour/htmlTour/default.htm"},
		wallpaperGroup: {"web/wallpaper/shl_img.inf"},
		helpGroup:      {"help/windows.hlp"},
	}
	var out []string
	for _, g := range AddedGroups {
		ok := true
		for _, p := range checks[g] {
			if !files.Exists(filepath.Join(output, p)) {
				ok = false
				break
			}
		}
		if !ok {
			out = append(out, g)
		}
	}
	return out
}

func hasSxSPart(p string) bool {
	for _, s := range strings.Split(p, "/") {
		if l := strings.ToLower(s); l == "winsxs" || l == "asms" {
			return true
		}
	}
	return false
}

type extractor struct {
	root, media, output string
	paths, lower        []string
	manifest            []jsonfile.Object
	sources             map[string]string
	renamed             *omap.Map[string, string] // RENAMED
}

func (x *extractor) copy(list []file) {
	for _, f := range list {
		x.copyOne(f.name, f.group)
	}
}

func (x *extractor) copyMap(m *omap.Map[string, string]) {
	for name, g := range m.All() {
		x.copyOne(name, g)
	}
}

func (x *extractor) copyOne(name, group string) {
	compressed := Compressed(name)
	var matches []string
	for i, p := range x.paths {
		if x.lower[i] == name || x.lower[i] == compressed {
			matches = append(matches, p)
		}
	}
	if len(matches) == 0 {
		if source, ok := x.sources[name]; ok {
			// The medium names it otherwise; it lands under NAME all the same.
			x.renamed.SetDefault(source, name)
			x.copyOne(source, group)
			return
		}
	}
	// System32 controls v5 must not accidentally be replaced with SxS v6.
	sort.SliceStable(matches, func(i, j int) bool {
		si, sj := hasSxSPart(matches[i]), hasSxSPart(matches[j])
		if si != sj {
			return !si
		}
		return len(strings.Split(matches[i], "/")) < len(strings.Split(matches[j], "/"))
	})
	if len(matches) == 0 {
		return
	}
	original := matches[0]
	// The accessories keep their names on the CD, which their INFs name.
	renamed := name
	if group != "accessories" {
		if r, ok := x.renamed.Get(name); ok {
			renamed = r
		}
	}
	if strings.HasSuffix(name, "_ss.dll") {
		renamed = "shellstyle.dll"
	}
	target := filepath.Join(x.output, group, renamed)
	MkdirAll(filepath.Dir(target))
	if strings.ToLower(Name(original)) == compressed {
		stage := filepath.Join(x.root, "expanded")
		if files.Exists(stage) {
			Must(os.RemoveAll(stage))
		}
		Must(os.Mkdir(stage, 0o777))
		Run("cabextract", "-q", "-d", stage, original)
		expanded := files.List(stage)
		if len(expanded) != 1 {
			panic(fmt.Sprintf("Expected one expanded file: %s", original))
		}
		files.Copy(expanded[0], target)
	} else {
		files.Copy(original, target)
	}
	x.manifest = append(x.manifest, Entry(Rel(target, x.output), Rel(original, x.media), FileSHA256(target)))
}

func (x *extractor) copyAccessories() {
	folder := filepath.Join(x.output, "accessories")
	infs := map[string]*xpcomponents.Inf{}
	for _, name := range accessories() {
		p := filepath.Join(folder, name)
		if files.IsFile(p) {
			inf, err := xpcomponents.Read(p)
			Must(err)
			infs[name] = inf
		}
	}
	for _, name := range xpcomponents.SourceFiles(infs) {
		x.copyOne(name, "accessories")
	}
}

// wallpapers are the pictures that INF (shl_img.inf) installs into
// %windir%\Web\Wallpaper, and the names setup gives them, in the medium's
// language ("Moon flower.jpg" for moon.jpg). Without Bliss, which `w4w stage`
// knows by its name on the medium.
func wallpapers(inf *xpcomponents.Inf) *omap.Map[string, string] {
	out := omap.New[string, string]()
	for _, c := range inf.Copies("DefaultInstall") {
		if c.Directory == "10" && strings.ToLower(c.Subfolder) == `web\wallpaper` && c.Source != "bliss.jpg" {
			out.Set(c.Source, c.Target)
		}
	}
	return out
}

func (x *extractor) copyWallpapers() {
	p := filepath.Join(x.output, wallpaperGroup, "shl_img.inf")
	if !files.IsFile(p) {
		return
	}
	inf, err := xpcomponents.Read(p)
	Must(err)
	for name, target := range wallpapers(inf).All() {
		x.renamed.Set(name, target)
		x.copyOne(name, wallpaperGroup)
	}
}

// checkMedia ends the extraction unless the media is Windows XP with SP3, before anything
// is written to the output. SP2 looks the same up to here, but lacks files that the prefix
// needs: it would fail much later, or give a desktop that does not work.
func (x *extractor) checkMedia(source string) {
	probe := *x
	probe.output, probe.manifest = filepath.Join(x.root, "check"), nil
	probe.copyOne("explorer.exe", "windows")
	probe.copyOne("shell32.dll", "system32")
	Must(media.CheckShell(source, filepath.Join(probe.output, "windows/explorer.exe"),
		filepath.Join(probe.output, "system32/shell32.dll")))
}

func run(source, output string, only []string) {
	source = files.ResolveExisting(source)
	output = files.Resolve(output)
	if files.Exists(output) && len(only) == 0 {
		panic(exit.Fail("Refusing existing destination: %s", output))
	}
	root, err := os.MkdirTemp("", "xp-extract-")
	Must(err)
	defer os.RemoveAll(root)
	x := &extractor{root: root, output: output, renamed: omap.New[string, string]()}
	// RENAMED: files that XP's setup installs under another name (LAYOUT.INF).
	x.renamed.Set("classic.the", "Windows Classic.theme")
	x.renamed.Set("tourstrt.exe", "tourstart.exe")
	if files.IsFile(source) {
		x.media = filepath.Join(root, "media")
		ExtractISO(x.media, source, "i386")
	} else {
		x.media = source
	}
	x.paths = Files(x.media)
	x.lower = make([]string, len(x.paths))
	for i, p := range x.paths {
		x.lower[i] = strings.ToLower(Name(p))
	}
	x.sources = SetupSources(x.paths)
	x.checkMedia(source)
	final := output
	if len(only) > 0 {
		MkdirAll(output)
	} else {
		// Under another name until it is complete: an extraction that failed or was
		// interrupted is not in the way of the next one.
		output += ".partial"
		x.output = output
		Must(os.RemoveAll(output))
		MkdirAll(output)
	}
	sounds := mediaFiles(x.paths)
	for k, v := range sounds.All() {
		x.renamed.Set(k, v)
	}
	help := helpFiles(x.paths)
	for k, v := range help.All() {
		x.renamed.Set(k, v)
	}
	tour := tourFiles(x.paths)
	for k, v := range tour.All() {
		x.renamed.Set(k, v)
	}
	if len(only) > 0 {
		// Add groups of files to assets extracted before they existed.
		groups := map[string]bool{}
		for _, g := range only {
			groups[g] = true
		}
		groupFiles := omap.New[string, string]()
		for name, g := range filesMap().All() {
			if groups[g] {
				groupFiles.Set(name, g)
			}
		}
		if groups["duser"] {
			groupFiles.Set("duser.dll", "system32")
		}
		if groups["media"] {
			for name := range sounds.All() {
				groupFiles.Set(name, "media")
			}
		}
		if groups[helpGroup] {
			for name := range help.All() {
				groupFiles.Set(name, helpGroup)
			}
		}
		if groups["tour"] {
			for name := range tour.All() {
				groupFiles.Set(name, "tour")
			}
		}
		if groups["fonts"] {
			for _, f := range languageFilesOf(output) {
				groupFiles.Set(f.name, f.group)
			}
		}
		x.copyMap(groupFiles)
		if groups["accessories"] {
			x.copyAccessories()
		}
		if groups[wallpaperGroup] {
			x.copyWallpapers()
		}
		listed := filepath.Join(output, "manifest.json")
		names := map[string]bool{}
		for _, e := range x.manifest {
			names[jsonfile.String(e, "name")] = true
		}
		var list []jsonfile.Object
		if files.IsFile(listed) {
			var err error
			list, err = jsonfile.Load[[]jsonfile.Object](listed)
			Must(err)
		}
		list = slices.DeleteFunc(list, func(e jsonfile.Object) bool { return names[jsonfile.String(e, "name")] })
		list = append(list, x.manifest...)
		WriteText(listed, Manifest(list))
		fmt.Printf("Extracted %d files (%s) to %s\n", len(x.manifest), strings.Join(only, ", "), output)
		return
	}
	x.copyMap(filesMap())
	x.copyAccessories()
	x.copyWallpapers()
	for name := range sounds.All() {
		x.copyOne(name, "media")
	}
	for name := range help.All() {
		x.copyOne(name, helpGroup)
	}
	for name := range tour.All() {
		x.copyOne(name, "tour")
	}
	for i, original := range x.paths {
		if x.lower[i] != "shellstyle.dll" {
			continue
		}
		parent := strings.ToLower(Name(filepath.Dir(original)))
		if parent != "normalcolor" && parent != "homestead" && parent != "metallic" {
			continue
		}
		target := filepath.Join(output, "themes/Luna/Shell", parent, "shellstyle.dll")
		MkdirAll(filepath.Dir(target))
		files.Copy(original, target)
		x.manifest = append(x.manifest, Entry(Rel(target, output), Rel(original, x.media), FileSHA256(target)))
	}
	// Keep SxS material separate, including its assembly identity manifest.
	for i, p := range x.paths {
		if l := x.lower[i]; l != "comctl32.dll" && l != "comctl32.dl_" && l != "controls.man" {
			continue
		}
		if !hasSxSPart(p) {
			continue
		}
		dest := filepath.Join(output, "sxs", strings.ToLower(Rel(p, x.media)))
		var sourceFile string
		if x.lower[i] == "comctl32.dl_" {
			dest = filepath.Join(filepath.Dir(dest), "comctl32.dll")
			stage := filepath.Join(root, "sxs-expanded")
			if files.Exists(stage) {
				Must(os.RemoveAll(stage))
			}
			Must(os.Mkdir(stage, 0o777))
			Run("cabextract", "-q", "-d", stage, p)
			entries := files.List(stage)
			if len(entries) == 0 {
				panic("cabextract gave no file from " + p)
			}
			sourceFile = entries[0]
		} else {
			sourceFile = p
		}
		MkdirAll(filepath.Dir(dest))
		files.Copy(sourceFile, dest)
		x.manifest = append(x.manifest, Entry(Rel(dest, output), Rel(p, x.media), FileSHA256(dest)))
	}
	// Installed XP keeps manifests in WinSxS/Manifests, separate from DLLs.
	for _, original := range x.paths {
		if strings.ToLower(filepath.Ext(original)) != ".manifest" || strings.ToLower(Name(filepath.Dir(original))) != "manifests" {
			continue
		}
		winsxs := false
		for _, part := range strings.Split(original, "/") {
			if strings.ToLower(part) == "winsxs" {
				winsxs = true
			}
		}
		if !winsxs {
			continue
		}
		root, err := xmltree.Read(original)
		if err != nil {
			// Only ET.ParseError is caught; OSError goes on.
			var pathErr *os.PathError
			if errors.As(err, &pathErr) {
				panic(err)
			}
			continue
		}
		identity := root.Find("{urn:schemas-microsoft-com:asm.v1}assemblyIdentity")
		if identity == nil || strings.ToLower(identity.Get("name")) != "microsoft.windows.common-controls" {
			continue
		}
		// Match the actual sibling assembly folder without inferring its hash.
		name := Name(original)
		assembly := strings.ToLower(strings.TrimSuffix(name, filepath.Ext(name)))
		var siblings []string
		for _, folder := range files.List(filepath.Dir(filepath.Dir(original))) {
			if files.IsDir(folder) && strings.ToLower(Name(folder)) == assembly {
				siblings = append(siblings, folder)
			}
		}
		if len(siblings) == 0 {
			continue
		}
		target := filepath.Join(output, "sxs", strings.ToLower(Rel(siblings[0], x.media)), "controls.man")
		MkdirAll(filepath.Dir(target))
		files.Copy(original, target)
		x.manifest = append(x.manifest, Entry(Rel(target, output), Rel(original, x.media), FileSHA256(target)))
	}
	var missing []string
	for _, n := range []string{"windows/explorer.exe", "system32/shell32.dll", "system32/browseui.dll",
		"system32/shdocvw.dll", "system32/shlwapi.dll"} {
		if !files.IsFile(filepath.Join(output, n)) {
			missing = append(missing, n)
		}
	}
	if len(missing) > 0 {
		panic(exit.Fail("Incomplete XP assets: %s", strings.Join(missing, ", ")))
	}
	Must(media.CheckControls(output))
	language, err := media.Language(output)
	Must(err)
	x.copy(languageFiles[language])
	// Read PE header architecture; no disassembly.
	data, err := os.ReadFile(filepath.Join(output, "windows/explorer.exe"))
	Must(err)
	if !IsX86(data) {
		panic(exit.Fail("Only x86 XP media is supported"))
	}
	WriteText(filepath.Join(output, "manifest.json"), Manifest(x.manifest))
	Must(os.Rename(output, final))
	fmt.Printf("Extracted %d files (%s) to %s\n", len(x.manifest), language, final)
}

// IsX86 is pe[offset:offset+6] == b'PE\0\0\x4c\x01' with offset from
// pe[60:64] (fewer bytes in a short file, as Python slices).
func IsX86(data []byte) bool {
	head := pe.Slice(data, 60, 64)
	offset := int64(0)
	for i := len(head) - 1; i >= 0; i-- {
		offset = offset<<8 | int64(head[i])
	}
	if offset >= int64(len(data)) {
		return false
	}
	end := offset + 6
	if end > int64(len(data)) {
		end = int64(len(data))
	}
	return string(data[offset:end]) == "PE\x00\x00\x4c\x01"
}

// Main runs `w4w extract [SOURCE] OUTPUT [--only GROUP]... [--missing]`.
func Main(args []string) int {
	fs := cli.New("w4w extract", "SOURCE OUTPUT", description)
	var only []string
	fs.Func("only", "add only this `GROUP` of files to an existing extraction (repeatable): "+strings.Join(AddedGroups, ", "),
		func(group string) error {
			if !slices.Contains(AddedGroups, group) {
				return errors.New("no such group")
			}
			only = append(only, group)
			return nil
		})
	missing := fs.Bool("missing", false, "print the groups that the extraction OUTPUT lacks; without SOURCE")
	given := cli.Parse(fs, args, 1, 2)
	if *missing {
		fmt.Println(strings.Join(missingGroups(files.Resolve(given[len(given)-1])), " "))
		return 0
	}
	if len(given) < 2 {
		cli.Fail(fs, "the XP media is needed")
	}
	run(given[0], given[1], only)
	return 0
}
