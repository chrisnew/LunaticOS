// Package extras is `w4w extras`: XP
// Explorer's additions (xp-explorer/) in the XP shell session's prefix.
// stage calls State and Stage.
//
//	w4w extras PREFIX [--wine WINE]   apply (scripts/setup.sh runs it)
//	w4w extras PREFIX --if-needed     the same, but only copy files when nothing
//	                                  but our help pages has changed
//	w4w extras PREFIX --check WINE    exit 1 when they need applying again
//	w4w extras PREFIX --stage         put XP's files back after a Wine update
package extras

import (
	"bytes"
	"crypto/sha256"
	"encoding/binary"
	"encoding/hex"
	"fmt"
	"os"
	osuser "os/user"
	"path/filepath"
	"regexp"
	"slices"
	"sort"
	"strconv"
	"strings"
	"time"
	"unicode"
	"unicode/utf8"

	"win4wine/w4w/internal/cli"
	"win4wine/w4w/internal/exit"
	"win4wine/w4w/internal/files"
	"win4wine/w4w/internal/jsonfile"
	"win4wine/w4w/internal/omap"
	"win4wine/w4w/internal/samefile"
	"win4wine/w4w/internal/textenc"
	"win4wine/w4w/internal/winerun"
	"win4wine/w4w/internal/xpcomponents"
	"win4wine/w4w/internal/xpprefix"
	"win4wine/w4w/internal/xpreg"
	"win4wine/w4w/internal/xpschemes"
	"win4wine/w4w/internal/xputil"
)

const description = `Add XP Explorer's additions (xp-explorer/) to the XP shell session's prefix.

XP Explorer runs the same XP shell in a Wine virtual desktop and added to it:
the notification area's network, battery and volume icons with XP's own
flyouts and its Safely Remove Hardware icon (xptray.exe), AutoPlay (autoplay.exe), Network Connections, the folder task pane (DirectUser),
XP's Display Properties, image thumbnails and the picture viewer, XP's sound
scheme and Explorer defaults, XP's icons for file types, Internet Explorer 6,
Windows Media Player 9, and the Start menu's full left column (Internet, E-mail and the most used
programs); XP's proxies for the shell's COM interfaces, which Taskbar
Properties' Customize Notifications needs; Linux permissions, owner, group and
path as columns and in the task pane's Details section of folder windows, and
"Open in Linux Terminal" on folders, drives and folder windows' backgrounds
(linuxcols.dll, linux-launch.exe); "Mount" on .iso files, which makes a disc
image a CD drive, and on .img, .ima and .vfd files, which makes a floppy disk's
image A: (linux-launch.exe, iso-mount); Send To's Desktop, Mail Recipient and My
Documents, and mail through the Linux mail program (sendmail.dll, lunaticmapi.dll,
compose-mail, plans/send-to.md); network drives over SMB,
WebDAV, NFS, SFTP and FTP, with XP's Map Network Drive and Disconnect dialogs and a
network provider of ours for each (lunaticnp.c, net-connect; plans/network-folders.md); XP's Sharing tab, which shares folders through
Samba (ntshrui.dll, lunaticshare.dll, smb-share); our Compatibility tab in
a program's Properties (lunaticcompat.dll, plans/compatibility-tab.md); Control Panel's User
Accounts, which opens XP's accounts dialog (our nusrmgr.cpl); Control Panel's
Bluetooth Devices in XP's look (our bthprops.cpl, plans/bluetooth.md); and XP's Regional
and Language Options, whose input languages the session's keyboard layout follows
(session/keyboard.c); and XP's database components, ADO and the Jet 4.0 engine,
for programs with an Access database (plans/jet.md); XP's accessories and games
(Paint, Calculator, WordPad, Solitaire, Pinball ...) from the INFs of XP's
optional components, and the New menu's items (w4w xp-components,
plans/accessories.md), with Outlook Express and the Address Book, which Outlook
needs too (plans/outlook.md); XP's Management Console with our Linux Services
(lunaticsvc.dll, linux-services, plans/mmc.md) and XP's Services, Shared Folders and Event
Viewer (lunaticevents.dll, linux-events); XP's Scheduled Tasks and Backup;
our Windows Firewall (firewall.cpl, firewall) and XP's Security Center and
Automatic Updates (our wscui.cpl and wuaucpl.cpl, security; plans/control-panel.md);
XP's Certificates, which changes Linux's too (lunaticcerts.dll, certificates;
plans/certificates.md); XP's CD Writing Wizard on our IMAPI server (imapi.exe,
disc-burn; plans/disc-burning.md); and
lx, which runs Linux programs in the Command Prompt (lx.exe, lx-run; plans/lx.md). This applies them to a prefix made by w4w create, with
w4w xp-prefix's own code, and again when they change.

  w4w extras PREFIX --wine WINE      apply (scripts/setup.sh runs it)
  w4w extras PREFIX --if-needed      the same, but only copy files when nothing
                                     but our help pages has changed
  w4w extras PREFIX --check WINE     exit 1 when they need applying again
  w4w extras PREFIX --stage          put XP's files back after a Wine update
`

func must(err error) { xputil.Must(err) }

func root() string   { return winerun.Root() }
func bridge() string { return filepath.Join(root(), ".local/bridge") }

// Version is bumped when apply() changes; setup.sh applies it again on
// existing prefixes.
const Version = "127"

// monoVersion is the Wine Mono that this Wine's mscoree asks for
// (WINE_MONO_VERSION); scripts/wine-mono.sh installs it.
const monoVersion = "11.3.0"

// monoState is what the marker says once Wine Mono is registered.
const monoState = " mono-" + monoVersion

// monoDir is where scripts/wine-mono.sh puts it, one of the places Wine looks in.
var monoDir = "/usr/share/wine/mono"

// Marker is the file that records the applied version.
const Marker = ".xp-extras"

var (
	// What goes from .local/bridge to C:\xp\bin.
	helpers = []string{"xptray.exe", "autoplay.exe", "startmenu.exe", "iexplore.exe", "linux-links.exe", "linux-launch.exe",
		"linuxcols.dll", "linuxrun.dll", "linuxscroll.dll", "iso-mount", "iso-disc.ico", "floppy-image.ico", "lunaticnp.dll", "lunaticnp-web.dll",
		"lunaticnp-nfs.dll", "lunaticnp-sftp.dll", "lunaticnp-ftp.dll", "net-connect", "lunaticshare.dll",
		"smb-share", "lunaticaccounts.dll", "account", "lunaticsynth.dll", "lunaticcompat.dll", "floppy-format",
		"lunaticsvc.dll", "linux-services", "linux-services.msc", "linux-services.ico", "lunaticevents.dll", "linux-events", "firewall", "security",
		"lunaticcerts.dll", "certificates", "imapi.exe", "imapips.dll", "disc-burn", "lunaticmapi.dll", "compose-mail",
		"system-restore"}
	// The Python helpers that C programs took over, and smb-connect, which became
	// net-connect, taken out of C:\xp\bin.
	oldHelpers = []string{"iso_mount.py", "smb_connect.py", "smb_share.py", "posix_acl.py", "wine_dacl.py",
		"account.py", "smb-connect"}
	// What goes from .local/bridge to the system directory: our nusrmgr.cpl
	// (xp-explorer/helpers/lunaticusers.c), Control Panel's User Accounts, which
	// opens XP's dialog in netplwiz.dll in place of XP's HTML panel; our
	// systray.exe (xp-explorer/helpers/systray.c), which Sounds and Audio Devices
	// runs to show the volume icon; and our helpctr.exe (xp-explorer/helpers/helpctr.c),
	// which the Start menu's Help and Support and F1 run: it opens our help pages;
	// and our bthprops.cpl (xp-explorer/helpers/lunaticbt.c), Control Panel's
	// Bluetooth Devices, over Wine's file of that name, whose Bluetooth API it
	// forwards; our fmifs.dll (xp-explorer/helpers/fmifs.c), which XP's
	// Format dialog formats floppy disks through; and our firewall.cpl
	// (xp-explorer/helpers/lunaticfw.c), Control Panel's Windows Firewall, on UFW;
	// our shrpubw.exe and ntbackup.exe (xp-explorer/helpers/beside.c), which start
	// XP's wizard for a new share and XP's Backup from where they are;
	// and our wscui.cpl (xp-explorer/helpers/lunaticwsc.c), which opens XP's Security Center,
	// and our wuaucpl.cpl (lunaticwu.c), its Automatic Updates;
	// and lx.exe with its Linux half lx-run (session/lx.c, plans/lx.md), which run
	// Linux programs in the Command Prompt: cmd.exe finds lx here by its name.
	systemHelpers = []string{"nusrmgr.cpl", "systray.exe", "helpctr.exe", "bthprops.cpl", "fmifs.dll", "firewall.cpl", "shrpubw.exe",
		"ntbackup.exe", "wscui.cpl", "wuaucpl.cpl", "lx.exe", "lx-run"}
	// Where XP has its helpctr.exe, and where XP's Security Center looks for it.
	helpCenter = "drive_c/windows/pchealth/helpctr/binaries"
	// Stand-ins for XP programs LunaticOS lacks (xp-explorer/helpers/notimpl.c,
	// plans/dead-ends.md): "Not implemented yet", or a Linux program. They go into
	// the system directory only where no other file of the name is, and are
	// updated while the file there is still ours (it holds NOT_IMPLEMENTED).
	// XP's own Power Options (SETTINGS) replaced the powercfg.cpl stand-in.
	standIns = []string{"hnetwiz.dll", "wzcdlg.dll", "netshell.dll", "ncpa.cpl", "telephon.cpl"}
)

// networkProviders are our network providers (xp-explorer/helpers/lunaticnp.c),
// one DLL for each protocol, with the names that XP's shell shows: those of XP's
// ntlanman.dll and WebDAV client and of Services for UNIX, and two of ours.
var networkProviders = []struct{ dll, name string }{
	{"lunaticnp", "Microsoft Windows Network"},
	{"lunaticnp-web", "Web Client Network"},
	{"lunaticnp-nfs", "NFS Network"},
	{"lunaticnp-sftp", "SFTP Network"},
	{"lunaticnp-ftp", "FTP Network"},
}

// help is LunaticOS's Help and Support pages (xp-explorer/help), to C:\xp\help.
func help() string { return filepath.Join(root(), "xp-explorer/help") }

const (
	networkConnections = "{7007ACC7-3202-11D1-AAD2-00805FC1270E}"
	mailRecipient      = "{9E56BE60-C50F-11CF-9A2C-00A0C90A90CE}"
	photoPrinting      = "{60FD46DE-F830-4894-A628-6FA81BC0190D}"
	// XP's Photo Printing Wizard (assets/shell), in syswow64, and the class of
	// netplwiz's Add Network Place Wizard ("Shell Publishing Wizard Object"), which
	// netplwiz registers in its REGINST only (Wine's regsvr32 does not apply it).
	photoWizard      = "photowiz.dll"
	diskCopy         = "diskcopy.dll" // shell32 shows its Format dialog only with it (and our fmifs.dll)
	publishingWizard = "{6B33163C-76A5-4B6C-BF21-45DE9CD503A1}"
	// linuxcols.dll's column handler (xp-explorer/helpers/linuxcols.c), and the
	// property set of its columns.
	linuxColumns    = "{48E91554-B8E3-45CE-A5C9-E7E65E654FF0}"
	linuxProperties = "{9EFE7827-D3D3-4E38-BE40-BBFF8B12F657}"
	// Its context menu handler, "Open in Linux Terminal", and the classes that ask
	// it: folders, drives and the background of a folder window or the desktop.
	linuxTerminal = "{8524E83F-A4B4-4B25-8120-520029CC6172}"
	// linuxscroll.dll's page in Mouse Properties (xp-explorer/helpers/linuxscroll.c).
	linuxScroll = "{7C2E5B90-1D4A-4F63-B807-5AE931C64D72}"
	comProxy    = "{B8DA6310-E19B-11D0-933C-00A0C90DCAA9}"
	// The filter for the desktop's page (XP's shell32) and the HTML engine (mshtml).
	webViewFilter = "{733AC4CB-F1A4-11D0-B951-00A0C90312E1}"
	htmlDocument  = "{25336920-03F9-11CF-8FD0-00AA00686F13}"
	// The class of .iso files, whose "Mount" starts linux-launch.exe --mount-iso.
	isoClass = "win4wine.isoimage"
	// The class of .desktop files, which linux-launch.exe --desktop starts.
	desktopClass = "win4wine.desktopentry"
	// linuxrun.dll's hook (xp-explorer/helpers/linuxrun.c): Linux commands in Run.
	linuxRun = "{3BD1F6A4-52C7-4E0B-8D5E-961A7C40E2B8}"
	// And of floppy disks' images (.img, .ima, .vfd), with the same command.
	floppyClass = "win4wine.floppyimage"
	layoutsKey  = `System\CurrentControlSet\Control\Keyboard Layouts`
	// XP's Sharing tab, "Sharing and Security..." and the hand on a shared folder's
	// icon (assets/network): ntshrui.dll, native in XP Explorer only, and its
	// classes for sharing and for a shared folder that is moved or deleted.
	sharing         = "ntshrui.dll"
	sharingPage     = "{f81e9010-6ea4-11ce-a7ff-00aa003ca9f6}"
	sharingCopyHook = "{40dd6e20-7c17-11ce-a804-00aa003ca9f6}"
	// Our Compatibility tab in the Properties of a program and of a shortcut to one
	// (xp-explorer/helpers/lunaticcompat.c), and XP's, whose place it
	// took: versions 70 and 71 installed that.
	lunaticPage       = "{5A0C6B1E-7D42-4C39-9E11-3B8F6D20C457}"
	compatibility     = "slayerxp.dll"
	compatibilityPage = "{513D916F-2A8E-4F51-AEAB-0CBC76FB1AF8}"
	// shgina.dll's Shell.LocalMachine, which ntshrui asks whether guests may come
	// in: lunaticshare.dll's.
	localMachine = "{60664caf-af0d-0005-a300-5c7d25ff22a0}"
	// XP's SP2 strings (assets/tray), in the system directory where XP's shell32
	// looks for them: a network drive's name, "share on 'server'", among them.
	sp2Strings = "xpsp2res.dll"
	// Where XP has an icon handler that this prefix lacks: shell32's TrueType icon
	// for fontext.dll's, and a screen saver's own icon, as a program's.
	trueTypeIcon = `%SystemRoot%\system32\shell32.dll,-156`
	// The security zones' policies for ShellExecute of high, moderate and low risk
	// items (1806 to 1808), as XP's urlmon.dll registers them.
	zonesKey = `HKLM\Software\Microsoft\Windows\CurrentVersion\Internet Settings\Zones`
	// XP's Search Results and Computer Search Results folders (shell32).
	docFindFolder      = "{e17d4fc0-5564-11d1-83f2-00a0c90dc849}"
	computerFindFolder = "{1f4de370-d627-11d1-ba4f-00a0c91eedba}"
	// srchasst.inf's directory ID for %windir%.
	windowsDirID = "25"
)

var (
	// XP's msxml3 for XP Explorer's Search Companion (assets/search), staged in
	// syswow64 as XP's shell DLLs are; every other program keeps Wine's.
	searchNative = []string{"msxml3.dll", "msxml3r.dll"}
	// XP's DirectPlay (assets/directplay, plans/ipx.md), for 32-bit programs: the
	// library, its TCP/IP and IPX connections, the helper that answers for a
	// session, and the modem and serial connections, which Wine only lists.
	directPlay = []string{"dplayx.dll", "dpwsockx.dll", "dplaysvr.exe", "dpmodemx.dll", "dpserial.dll"}
	// Microsoft Agent's DLLs in the order XP's setup registers them
	// (SYSSETUP.INF), after agentsvr.exe /regserver. Not agentctl.dll, the
	// control for web pages, whose registration fails here and which the
	// Search Companion does not need (plans/search-companion.md, task 3).
	agentRegister = []string{"agentdp2.dll", "agentdpv.dll", "agentmpx.dll", "mslwvtts.dll", "agtintl.dll",
		"agentsr.dll", "agentpsh.dll"}
	// Agent's language resources (agt0409.dll), which go to msagent\intl.
	agentLanguage = regexp.MustCompile(`^agt0[0-9a-f]{3}\.dll$`)
)

var (
	// IE6's engine (assets/ie) for XP's wizards that show HTML (plans/mshtml.md):
	// Add a network place (netplwiz.dll, started through rundll32) and Print
	// pictures (photowiz.dll, in XP Explorer's own process).
	ieEngineHosts = []string{"rundll32.exe", "xp-explorer.exe"}
	ieShared      = []string{"urlmon", "wininet", "mlang"}
	notImpl       = textenc.UTF16LEBytes("Not implemented yet.")
	// The static verbs of version 11, which would show the item a second time.
	terminalClasses = []string{"Directory", "Drive", `Directory\Background`}
	oldVerbs        = []string{"Directory", "Drive"}
	// The task pane's Details section for files and folders: XP's own lines, and
	// between them the handler's hidden columns with a name in their values (IDs 6
	// to 9). XP reads a property ID after a space; after a comma it takes 0.
	linuxDetails = func() string {
		s := "prop:Name;Type;"
		for n := 6; n < 10; n++ {
			s += fmt.Sprintf("%s %d;", linuxProperties, n)
		}
		return s + "Write;Size"
	}()
	// XP's Regional and Language Options and what it loads (assets/intl), native
	// in rundll32 and in XP Explorer, whose Control Panel lists it.
	intl       = []string{"intl.cpl", "input.dll", "syssetup.dll", "sfcfiles.dll"}
	intlNative = []string{"intl.cpl", "input", "syssetup", "sfcfiles"}
	// XP's own settings dialogs (assets/settings), in the 32-bit system directory
	// where XP's Control Panel finds them: Date and Time, Mouse and Keyboard (with
	// the Device Manager pages of their Hardware tabs), Power Options, Sounds and
	// Audio Devices with Volume Control, which Wine patch 0223 gives the system's
	// volume; System Properties' Computer Name tab (netid.dll; sysdm.cpl itself is
	// SYSTEM_PROPERTIES), which Wine patch 0225 lets rename the Linux system. Wine
	// has none of its own.
	settings = []string{"timedate.cpl", "main.cpl", "devmgr.dll", "powercfg.cpl", "batmeter.dll", "mmsys.cpl", "mmdriver.inf",
		"sndvol32.exe", "netid.dll", "console.dll"}
	// The INFs of the mouse and keyboard devices that Wine patch 0242 makes of the
	// Linux ones, out of Wine's own driver search (input.inf is Wine's name too).
	deviceInfs = []string{"msmouse.inf", "keyboard.inf", "input.inf"}
	// XP's actxprxy.dll (assets/com): the proxies with which a COM call crosses
	// apartments, native in XP Explorer only.
	com            = []string{"actxprxy.dll"}
	trayInterfaces = [][2]string{{"{FB852B2C-6BAD-4605-9551-F15F87830935}", "ITrayNotify"},
		{"{D782CCBA-AFB0-43F1-94DB-FDA3779EACCB}", "INotificationCB"}}
	// XP's connect and disconnect dialogs (assets/network).
	network = []string{"mprui.dll", "netplwiz.dll", "netui0.dll", "netui1.dll", "netui2.dll", "netrap.dll"}
	// XP's printer windows (assets/print), native in XP Explorer only.
	printDLLs = []string{"printui.dll", "compstui.dll"}
	// XP's System Properties (assets/cpl): My Computer's Properties run
	// "rundll32 shell32,Control_RunDLL SYSDM.CPL", which looks in the 32-bit system
	// directory (dead-ends.md task 1). remotepg.dll is its Remote tab and the icon
	// of Control Panel's Remote Desktop.
	systemProperties = []string{"sysdm.cpl", "remotepg.dll"}
	// XP's database components (assets/data, plans/jet.md): where XP's MDAC.INF puts them,
	// below Common Files; every other file of the group goes into the system
	// directory.
	dataFolders = []struct {
		path  string
		names []string
	}{
		{"System/ADO", []string{"msado15.dll", "msader15.dll", "msador15.dll", "msadomd.dll", "msadox.dll", "msadrh15.dll",
			"msjro.dll", "msado20.tlb", "msado21.tlb", "msado25.tlb", "msado26.tlb", "msado27.tlb"}},
		{"System/msadc", []string{"msadce.dll", "msadcer.dll", "msadcf.dll", "msadcfr.dll", "msadco.dll", "msadcor.dll"}},
		{"System/OLE DB", []string{"oledb32.dll", "oledb32r.dll", "msdadc.dll", "msdaenum.dll", "msdaer.dll", "msdaosp.dll",
			"msdaps.dll", "msdasc.dll", "msdasql.dll", "msdasqlr.dll", "msdatt.dll", "msdaurl.dll",
			"msxactps.dll", "msdatl3.dll"}},
		{"Microsoft Shared/DAO", []string{"dao360.dll"}},
	}
	// What XP's setup registers (the RegisterDlls of MDAC.INF and SYSSETUP.INF).
	dataRegister = []string{"msado15.dll", "msador15.dll", "msadrh15.dll", "msjro.dll", "msadox.dll", "msadomd.dll",
		"msdadc.dll", "msdaenum.dll", "msdaer.dll", "msdaps.dll", "msdasc.dll", "msdasql.dll",
		"msdatt.dll", "msdaurl.dll", "msxactps.dll", "oledb32.dll", "oledb32r.dll", "msdaosp.dll",
		"msadce.dll", "msadcf.dll", "msadco.dll", "msjet40.dll", "msjtes40.dll", "msrd3x40.dll",
		"msjetoledb40.dll", "msexch40.dll", "msexcl40.dll", "msltus40.dll", "mspbde40.dll",
		"msrd2x40.dll", "mstext40.dll", "msxbde40.dll", "dao360.dll"}
	// Those that Wine has too: XP's, where they are (32-bit).
	dataOverrides = []string{"msado15", "oledb32", "msdaps", "msdasql"}
	// File types that take XP's class, name and icon from its HIVECLS.INF.
	// .bfc, .doc and .wav: the New menu lists Briefcase, WordPad Document and Wave
	// Sound only with a named class (plans/accessories.md).
	fileTypes = []string{".ani", ".avi", ".bat", ".bfc", ".cmd", ".cur", ".dll", ".doc", ".drv", ".fon", ".hlp", ".ico", ".inf", ".ini",
		".log", ".otf", ".pnf", ".reg", ".scr", ".sys", ".ttc", ".ttf", ".txt", ".wav"}
	fileTypeIcons  = map[string]string{"ttffile": trueTypeIcon, "ttcfile": trueTypeIcon, "otffile": trueTypeIcon, "scrfile": "%1"}
	perceivedTypes = []string{"audio", "video", "text"}
	webPageIcon    = `%ProgramFiles%\Internet Explorer\iexplore.exe,1`
	shellZones     = [][4]int{{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {1, 1, 0, 1}, {3, 1, 0, 1}}
	// urlmon.dll's names of the security zones 0 to 4 (its REGINST's strings).
	zoneNames = []string{"local", "intranet", "trusted", "internet", "untrusted"}
	// Wine's languages of the prefix languages, for tz-names.exe.
	locales = map[string]string{"ja": "ja_JP.UTF-8", "de": "de_DE.UTF-8"}
)

// readOnlyShare is the access of a new share (LanmanServer's
// DefaultSecurity), a self-relative security descriptor: Everyone may read.
var readOnlyShare = func() []byte {
	var b bytes.Buffer
	le := binary.LittleEndian
	w := func(v ...any) {
		for _, x := range v {
			must(binary.Write(&b, le, x))
		}
	}
	w(uint8(1), uint8(0), uint16(0x8004), uint32(0), uint32(0), uint32(0), uint32(20)) // the descriptor: a DACL
	w(uint8(2), uint8(0), uint16(28), uint16(1), uint16(0))                            // the list: one entry
	w(uint8(0), uint8(0), uint16(20), uint32(0x001200a9))                              // allow
	w(uint8(1), uint8(1), [6]byte{0, 0, 0, 0, 0, 1}, uint32(0))                        // S-1-1-0, Everyone
	return b.Bytes()
}()

func concat(lists ...[]string) []string {
	var out []string
	for _, l := range lists {
		out = append(out, l...)
	}
	return out
}

// xpExplorer sets up `w4w xp-prefix`'s code with its
// helpers taken from .local/bridge.
func xpExplorer() {
	xpprefix.Bin = bridge()
}

// registeredOwner is the account's name: the first field of its GECOS, or its
// login name (pwd.getpwuid(os.getuid())).
func registeredOwner() string {
	u, err := osuser.LookupId(strconv.Itoa(os.Getuid()))
	must(err)
	if u.Name != "" {
		return u.Name
	}
	return u.Username
}

// win4wine's own words in the registry, which XP has not: the prefix's
// language (xp-shell.json), English when it has none of these.
var words = map[string]map[string]string{
	"ja": {"Open in Linux Terminal": "Linux の端末で開く", "Disc Image File": "ディスク イメージ ファイル",
		"Floppy Disk Image File": "フロッピー ディスク イメージ ファイル",
		"HyperText Template":     "HyperText テンプレート",
		"&Mount":                 "マウント(&M)"},
}

const def = xpprefix.Default

// registry is registry(xpx, language): what XP Explorer's registry profile
// adds to the session's (`w4w/internal/registry`).
func registry(language string) *xpprefix.Reg {
	word := func(text string) string {
		if w, ok := words[language][text]; ok {
			return w
		}
		return text
	}
	r := xpprefix.NewReg()
	// "Registered to" on System Properties' General tab: the account's name.
	owner := registeredOwner()
	for _, key := range []string{`HKLM\Software\Microsoft\Windows NT\CurrentVersion`,
		`HKLM\Software\Wow6432Node\Microsoft\Windows NT\CurrentVersion`} {
		r.Add(key, "RegisteredOwner", owner)
	}
	cu := `HKCU\Software\Microsoft\Windows\CurrentVersion\`
	// "Publish this folder to the Web" and "Order prints online" lead to
	// Microsoft's online services, which are gone (dead-ends.md task 3).
	for _, name := range []string{"NoPublishingWizard", "NoOnlinePrintsWizard"} {
		r.Add(cu+`Policies\Explorer`, name, "1", "REG_DWORD")
	}
	// Links into XP's Help (hcp://...), which XP's dialogs have, open our Help and
	// Support (helpctr.exe).
	r.Add(`HKCR\HCP`, def, "URL:Help Center Pluggable Protocol")
	r.Add(`HKCR\HCP`, "URL Protocol", "")
	r.Add(`HKCR\HCP\shell\open\command`, def, `"C:\windows\system32\helpctr.exe" -url "%1"`)
	advanced := cu + `Explorer\Advanced`
	// XP's Internet Explorer 6 (and the Linux browser stand-in, also named
	// iexplore.exe); IE6's engine is native in it only.
	xpprefix.IERegistry(r)
	// DirectUser (the folder task pane), mydocs and XP's Display Properties,
	// native in XP Explorer and in rundll32, which XP's shell32 starts
	// Control Panel items with.
	cpl := xpprefix.CPLNames()
	for _, dll := range concat([]string{"duser", "mydocs"}, cpl) {
		r.Add(`HKCU\Software\Wine\AppDefaults\xp-explorer.exe\DllOverrides`, dll, "native")
	}
	for _, dll := range concat(xpprefix.Native, cpl, intlNative) {
		r.Add(`HKCU\Software\Wine\AppDefaults\rundll32.exe\DllOverrides`, dll, "native,builtin")
	}
	for _, dll := range intlNative {
		r.Add(`HKCU\Software\Wine\AppDefaults\xp-explorer.exe\DllOverrides`, dll, "native")
	}
	// Everywhere else Wine's own proxies, though XP's file is in syswow64. An
	// extraction without it leaves XP Explorer with Wine's too.
	r.Add(`HKCU\Software\Wine\DllOverrides`, "actxprxy", "builtin")
	// Our Bluetooth Devices over Wine's bthprops.cpl, which has no applet (the
	// key carries the extension: Wine's builtin has the same name).
	r.Add(`HKCU\Software\Wine\DllOverrides`, "bthprops.cpl", "native,builtin")
	// The device classes' icons (their Icon, -id) are XP's setupapi.dll's (Wine
	// patch 0242; copyFiles places it).
	r.Add(`HKLM\Software\Wine\Setupapi`, "ClassIcons", `C:\xp\res\setupapi.dll`)
	r.Add(`HKCU\Software\Wine\AppDefaults\xp-explorer.exe\DllOverrides`, "actxprxy", "native,builtin")
	for _, t := range trayInterfaces {
		r.Add(`HKCR\Interface\`+t[0], def, t[1])
		r.Add(`HKCR\Interface\`+t[0]+`\ProxyStubClsid32`, def, comProxy)
	}
	// Wine's hnetcfg asks our firewall.cpl what the Linux firewall lets in (patch 0177).
	r.Add(`HKLM\Software\win4wine`, "FirewallProvider", `C:\windows\system32\firewall.cpl`)
	// startmenu.exe drives XP's own Start panel settings and pins.
	// network-links.exe writes My Network Places' shortcuts
	// (session/network-shortcuts.c): one to \\HOST opens only if XP's shell32
	// made it.
	for _, program := range []string{"startmenu.exe", "network-links.exe"} {
		for _, dll := range []string{"shell32", "shlwapi", "comctl32", "linkinfo", "shdocvw", "browseui"} {
			r.Add(`HKCU\Software\Wine\AppDefaults\`+program+`\DllOverrides`, dll, "native")
		}
	}
	// Wine's zones lack these, and its urlmon fails the check without them. XP's
	// shell32 asks before it opens a file system item such as the desktop's My
	// Documents, and drops the click and the context menu without a word. 180D
	// (URLACTION_SHELL_SECURE_DRAGSOURCE, HIVESFT.INF) it asks when files are
	// dropped, and drops those the same way: nothing could be dragged. HKCU, where
	// Internet Options writes, still comes first.
	for zone, policies := range shellZones {
		for i, action := range []string{"1806", "1807", "1808", "180D"} {
			r.Add(fmt.Sprintf(`%s\%d`, zonesKey, zone), action, fmt.Sprint(policies[i]), "REG_DWORD")
		}
	}
	// shell32 has Send To, but its own registration puts it in no menu.
	r.Add(`HKCR\AllFilesystemObjects\shellex\ContextMenuHandlers\Send To`, def, "{7BA4C740-9E81-11CF-99D3-00AA004AE837}")
	// XP's task pane on the left of folder windows ("Use common tasks in folders").
	r.Add(advanced, "WebView", "1", "REG_DWORD")
	r.Add(advanced, "Start_ShowRun", "1", "REG_DWORD")
	r.Add(advanced, "Start_ShowNetPlaces", "1", "REG_DWORD")
	// No "Connect To" in the Start menu: building it opens the Network Connections folder,
	// whose server here (ncpa.cpl) starts the Linux connection editor, which then opened at
	// every login (dead-ends.md task 10). XP's Customize Start Menu calls it "Don't display".
	r.Add(advanced, "Start_ShowNetConn", "0", "REG_DWORD")
	// XP's setup writes this (Start menu: track recently opened documents). It did
	// NOT fix My Recent Documents (plans/p2-bugs.md task 4): kept as XP has it.
	r.Add(advanced, "Start_TrackDocs", "1", "REG_DWORD")
	// StartMenuInit: XP's first logon would clear the usage data and the pins.
	r.Add(advanced, "StartMenuInit", "2", "REG_DWORD")
	// The notification area's icons start with the shell, as XP's systray.exe did.
	r.Add(cu+"Run", "XPTray", `C:\xp\bin\xptray.exe`)
	// XP's shell32 registers this key itself (Open With's lists); the Start menu reads it too.
	associations := `HKLM\Software\Microsoft\Windows\CurrentVersion\Explorer\FileAssociation`
	r.Add(associations, "KillList", "%1;explorer.exe;dvdplay.exe;mplay32.exe;msohtmed.exe;quikview.exe;"+
		"rundll.exe;rundll32.exe;taskman.exe;bck32api.dll;")
	r.AddMulti(associations, "CutList", []string{"Application File", "MFC Application"})
	// A Control Panel item opened by its file (Run's desk.cpl, a shortcut) runs
	// where XP's Control Panel and desktop run it: C:\windows\rundll32.exe,
	// beside XP's common controls 6 (Wine patch 0149). system32's had version
	// 5 and gave Display Properties a second, Windows 95-style Settings page.
	r.Add(`HKCR\cplfile\shell\cplopen\command`, def, `C:\windows\rundll32.exe shell32.dll,Control_RunDLL "%1",%*`)
	// XP's .theme files name their visual style with %ResourceDir%.
	r.Add(`HKLM\System\CurrentControlSet\Control\Session Manager\Environment`, "ResourceDir",
		`%SystemRoot%\resources`, "REG_EXPAND_SZ")
	// Where Display Properties' Desktop tab looks for wallpapers, besides the Windows folder.
	r.Add(`HKLM\Software\Microsoft\Windows\CurrentVersion`, "WallPaperDir", `%SystemRoot%\Web\Wallpaper`, "REG_EXPAND_SZ")
	// The folder task pane, Display Properties' pages and the Start menu's
	// other classes (xpprefix.Servers).
	for _, s := range xpprefix.Servers {
		r.Add(`HKCR\CLSID\`+s.CLSID+`\InprocServer32`, def, s.DLL)
		r.Add(`HKCR\CLSID\`+s.CLSID+`\InprocServer32`, "ThreadingModel", "Apartment")
	}
	// The Network Connections folder, which "View network connections" browses to, has no XP
	// server here: ncpa.cpl (xp-explorer/helpers/notimpl.c) starts the Linux connection editor
	// when Explorer asks for it (dead-ends.md task 5).
	netconn := `HKCR\CLSID\` + networkConnections + `\InprocServer32`
	r.Add(netconn, def, `C:\windows\syswow64\ncpa.cpl`)
	r.Add(netconn, "ThreadingModel", "Apartment")
	// "E-mail this file" drops the files on XP's Mail Recipient (sendmail.dll). Without it in
	// the extraction, the same helper answers with "Not implemented yet." (dead-ends.md task 7);
	// sendTo() registers XP's over it.
	mail := `HKCR\CLSID\` + mailRecipient
	r.Add(mail, def, "Mail Recipient")
	r.Add(mail+`\InprocServer32`, def, `C:\windows\syswow64\wzcdlg.dll`)
	r.Add(mail+`\InprocServer32`, "ThreadingModel", "Apartment")
	// "Print pictures" drops the pictures on XP's Photo Printing Wizard (photowiz.dll). Without
	// it in the extraction, the same helper answers with "Not implemented yet." (dead-ends.md
	// task 8); wizards() registers XP's over it.
	photos := `HKCR\CLSID\` + photoPrinting
	r.Add(photos, def, "DropTarget Object for Photo Printing Wizard")
	r.Add(photos+`\InprocServer32`, def, `C:\windows\syswow64\wzcdlg.dll`)
	r.Add(photos+`\InprocServer32`, "ThreadingModel", "Apartment")
	// Linux permissions, owner, group and path in folder windows' Details view.
	columns := `HKCR\CLSID\` + linuxColumns
	r.Add(columns, def, "Linux columns")
	r.Add(columns+`\InprocServer32`, def, `C:\xp\bin\linuxcols.dll`)
	r.Add(columns+`\InprocServer32`, "ThreadingModel", "Apartment")
	r.Add(`HKCR\Folder\shellex\ColumnHandlers\`+linuxColumns, def, "Linux columns")
	// Folder's open verb as XP has it. Wine's lacks the topic and the quotes, so
	// that no folder opened which another program gave to ShellExecute.
	open := `HKCR\Folder\shell\open\ddeexec`
	r.Add(open, def, `[ViewFolder("%l", %I, %S)]`)
	r.Add(open+`\topic`, def, "AppProperties")
	// The page that the desktop shows while its icons are hidden (Active Desktop's
	// Desktop.htt), as XP's shell32 and mshtml register it: the filter that fills in a
	// template, and the engine for its result. Without them the shell said that Internet
	// Explorer cannot find the file.
	r.Add(`HKCR\.htt`, def, "HTTfile")
	r.Add(`HKCR\.htt`, "Content Type", "text/webviewhtml")
	r.Add(`HKCR\HTTfile`, def, word("HyperText Template"))
	r.Add(`HKCR\HTTfile`, "EditFlags", "65536", "REG_DWORD")
	r.Add(`HKCR\PROTOCOLS\Filter\text/webviewhtml`, def, "WebView MIME Filter")
	r.Add(`HKCR\PROTOCOLS\Filter\text/webviewhtml`, "CLSID", webViewFilter)
	for _, t := range [][2]string{{"text/webviewhtml", ".htt"}, {"text/html", ".htm"}} {
		r.Add(`HKCR\MIME\Database\Content Type\`+t[0], "CLSID", htmlDocument)
		r.Add(`HKCR\MIME\Database\Content Type\`+t[0], "Extension", t[1])
	}
	// Where XP lists its own extensions (checked with EnforceShellExtensionSecurity).
	r.Add(`HKLM\Software\Microsoft\Windows\CurrentVersion\Shell Extensions\Approved`, linuxColumns, "Linux columns")
	// XP's setup gives these keys no Details list in this prefix, and a file
	// type's own list comes first.
	for _, key := range []string{"*", "Directory"} {
		r.Add(`HKCR\`+key, "Details", linuxDetails)
	}
	// Our Compatibility tab in the Properties of programs and of shortcuts to them.
	r.Add(`HKCR\CLSID\`+lunaticPage, def, "LunaticOS Compatibility Page")
	r.Add(`HKCR\CLSID\`+lunaticPage+`\InprocServer32`, def, `C:\xp\bin\lunaticcompat.dll`)
	r.Add(`HKCR\CLSID\`+lunaticPage+`\InprocServer32`, "ThreadingModel", "Apartment")
	r.Add(`HKLM\Software\Microsoft\Windows\CurrentVersion\Shell Extensions\Approved`,
		lunaticPage, "LunaticOS Compatibility Page")
	for _, item := range []string{"exefile", "lnkfile"} {
		r.Add(`HKCR\`+item+`\shellex\PropertySheetHandlers\LunaticOS`, def, lunaticPage)
	}
	// "Open in Linux Terminal" (linuxcols.dll's second class), which starts
	// linux-launch.exe (session/linux-launch.c).
	terminal := `HKCR\CLSID\` + linuxTerminal
	r.Add(terminal, def, word("Open in Linux Terminal"))
	r.Add(terminal+`\InprocServer32`, def, `C:\xp\bin\linuxcols.dll`)
	r.Add(terminal+`\InprocServer32`, "ThreadingModel", "Apartment")
	for _, key := range terminalClasses {
		r.Add(`HKCR\`+key+`\shellex\ContextMenuHandlers\LinuxTerminal`, def, linuxTerminal)
	}
	r.Add(`HKLM\Software\Microsoft\Windows\CurrentVersion\Shell Extensions\Approved`, linuxTerminal,
		word("Open in Linux Terminal"))
	// Linux commands in Start, Run: ShellExecute asks the hook for them.
	run := `HKCR\CLSID\` + linuxRun
	r.Add(run, def, "Linux commands")
	r.Add(run+`\InprocServer32`, def, `C:\xp\bin\linuxrun.dll`)
	r.Add(run+`\InprocServer32`, "ThreadingModel", "Apartment")
	r.Add(`HKLM\Software\Microsoft\Windows\CurrentVersion\Explorer\ShellExecuteHooks`, linuxRun, "Linux commands")
	// The Scrolling page, which main.cpl adds to Mouse Properties.
	scroll := `HKCR\CLSID\` + linuxScroll
	r.Add(scroll, def, "Mouse scrolling page")
	r.Add(scroll+`\InprocServer32`, def, `C:\xp\bin\linuxscroll.dll`)
	r.Add(scroll+`\InprocServer32`, "ThreadingModel", "Apartment")
	r.Add(`HKLM\Software\Microsoft\Windows\CurrentVersion\Controls Folder\Mouse\shellex\PropertySheetHandlers\Win4WineScroll`,
		def, linuxScroll)
	r.Add(`HKLM\Software\Microsoft\Windows\CurrentVersion\Shell Extensions\Approved`, linuxScroll, "Mouse scrolling page")
	// linux-apps puts this launcher there, with desktop-entry beside it.
	desktop := `HKCR\` + desktopClass
	r.Add(desktop, def, word("Linux Application"))
	r.Add(desktop+`\DefaultIcon`, def, "shell32.dll,2")
	r.Add(desktop+`\shell\open\command`, def, `"C:\xp\linux-apps\linux-launch.exe" --desktop "%1"`)
	iso := `HKCR\` + isoClass
	r.Add(iso, def, word("Disc Image File"))
	r.Add(iso+`\DefaultIcon`, def, `C:\xp\bin\iso-disc.ico`)
	r.Add(iso+`\shell`, def, "mount")
	r.Add(iso+`\shell\mount`, def, word("&Mount"))
	r.Add(iso+`\shell\mount\command`, def, `"C:\xp\bin\linux-launch.exe" --mount-iso "%1"`)
	floppy := `HKCR\` + floppyClass
	r.Add(floppy, def, word("Floppy Disk Image File"))
	r.Add(floppy+`\DefaultIcon`, def, `C:\xp\bin\floppy-image.ico`)
	r.Add(floppy+`\shell`, def, "mount")
	r.Add(floppy+`\shell\mount`, def, word("&Mount"))
	r.Add(floppy+`\shell\mount\command`, def, `"C:\xp\bin\linux-launch.exe" --mount-iso "%1"`)
	// Network drives: Wine's mpr.dll loads the providers of this list.
	var order []string
	for _, provider := range networkProviders {
		service := `HKLM\System\CurrentControlSet\Services\` + provider.dll + `\NetworkProvider`
		r.Add(service, "Name", provider.name)
		r.Add(service, "ProviderPath", `C:\xp\bin\`+provider.dll+".dll")
		order = append(order, provider.dll)
	}
	r.Add(`HKLM\System\CurrentControlSet\Control\NetworkProvider\Order`, "ProviderOrder", strings.Join(order, ","))
	// Their addresses, typed in Run or the address bar or clicked as a link.
	// http and https stay the browser's, WebDAV or not.
	for _, protocol := range []string{"sftp", "ftp", "nfs", "dav", "davs"} {
		key := `HKCR\` + protocol
		r.Add(key, def, "URL:"+strings.ToUpper(protocol)+" Protocol")
		r.Add(key, "URL Protocol", "")
		r.Add(key+`\DefaultIcon`, def, `C:\xp\native\shell32.dll,85`)
		r.Add(key+`\shell\open\command`, def, `"C:\xp\bin\linux-launch.exe" --open-folder "%1"`)
	}
	if language == "ja" {
		// Japanese text in a font without it (Notepad's FixedSys): Windows
		// takes the characters from MS Gothic; Wine's Uniscribe, which edit
		// controls draw with, from SimSun, which the prefix lacks (Wine 0229
		// puts the text on the line's baseline). The scripts' tags: hani, kana.
		for _, tag := range []string{"696e6168", "616e616b"} {
			r.Add(`HKCU\Software\Wine\Uniscribe\Fallback`, tag, "MS Gothic")
		}
	}
	return r
}

// env is dict(os.environ, WINEPREFIX=prefix, WINEDEBUG='-all', MORE...)
// without WINEARCH.
func env(prefix string, more ...string) []string {
	return winerun.Unset(winerun.Env(nil, append([]string{"WINEPREFIX=" + prefix, "WINEDEBUG=-all"}, more...)...), "WINEARCH")
}

func module(dll string) map[string]string {
	path := `%SystemRoot%\system32\` + dll
	return map[string]string{"_SYS_MOD_PATH": path, "_MOD_PATH": path}
}

func reginst(path, encoding string) string {
	text, err := xpreg.Reginst(path, encoding)
	must(err)
	return text
}

func readINF(path string) string {
	text, err := xpreg.ReadINF(path)
	must(err)
	return text
}

// wizards is IE6's engine in rundll32 and XP Explorer, and the classes of
// XP's wizards that use it (IE_ENGINE_HOSTS), as .reg texts.
func wizards(assets string) []string {
	r := xpprefix.NewReg()
	for _, program := range ieEngineHosts {
		for _, dll := range xpprefix.IENative {
			value := "native"
			if slices.Contains(ieShared, dll) {
				value = "builtin"
			}
			r.Add(`HKCU\Software\Wine\AppDefaults\`+program+`\DllOverrides`, dll, value)
		}
	}
	texts := []string{r.Text()}
	netplwiz := filepath.Join(assets, "network/netplwiz.dll")
	if files.IsFile(netplwiz) {
		texts = append(texts, xpreg.HiveEntries(reginst(netplwiz, ""), "HKCR", []string{`CLSID\` + publishingWizard},
			xpreg.Options{Extra: module("netplwiz.dll")}))
	}
	photowiz := filepath.Join(assets, "shell", photoWizard)
	if files.IsFile(photowiz) {
		text := reginst(photowiz, "")
		for _, root := range []string{"HKCR", "HKLM"} {
			texts = append(texts, xpreg.HiveEntries(text, root, []string{""}, xpreg.Options{Extra: module(photoWizard)}))
		}
	}
	return texts
}

// hasPrint is whether both of XP's printer DLLs were extracted: one alone
// is of no use.
func hasPrint(assets string) bool {
	for _, name := range printDLLs {
		if !files.IsFile(filepath.Join(assets, "print", name)) {
			return false
		}
	}
	return true
}

// printRegistry is XP's printer windows in XP Explorer. Its Add Printer
// wizard installs Windows drivers, which cannot print here, so the policy
// turns it off.
func printRegistry() *xpprefix.Reg {
	r := xpprefix.NewReg()
	for _, name := range printDLLs {
		dll := strings.TrimSuffix(name, ".dll")
		r.Add(`HKCU\Software\Wine\DllOverrides`, dll, "builtin")
		r.Add(`HKCU\Software\Wine\AppDefaults\xp-explorer.exe\DllOverrides`, dll, "native")
	}
	r.Add(`HKCU\Software\Microsoft\Windows\CurrentVersion\Policies\Explorer`, "NoAddPrinter", "1", "REG_DWORD")
	return r
}

// sharingRegistry is what XP's setup registers for ntshrui.dll (HIVECLS.INF,
// HIVESFT.INF), and what it needs to show anything.
func sharingRegistry() *xpprefix.Reg {
	r := xpprefix.NewReg()
	r.Add(`HKCU\Software\Wine\DllOverrides`, "ntshrui", "builtin")
	r.Add(`HKCU\Software\Wine\AppDefaults\xp-explorer.exe\DllOverrides`, "ntshrui", "native")
	approved := `HKLM\Software\Microsoft\Windows\CurrentVersion\Shell Extensions\Approved`
	for _, clsid := range []string{sharingPage, sharingCopyHook} {
		key := `HKCR\CLSID\` + clsid
		r.Add(key, def, "Shell extensions for sharing")
		r.Add(key+`\InprocServer32`, def, sharing)
		r.Add(key+`\InprocServer32`, "ThreadingModel", "Apartment")
		r.Add(approved, clsid, "Shell extensions for sharing")
	}
	for _, item := range []string{"Directory", "Drive"} {
		for _, handlers := range []string{"ContextMenuHandlers", "PropertySheetHandlers"} {
			r.Add(`HKCR\`+item+`\shellex\`+handlers+`\Sharing`, def, sharingPage)
		}
	}
	r.Add(`HKCR\Directory\shellex\CopyHookHandlers\Sharing`, def, sharingCopyHook)
	key := `HKCR\CLSID\` + localMachine
	r.Add(key, def, "Shell Local Machine")
	r.Add(key+`\InprocServer32`, def, `C:\xp\bin\lunaticshare.dll`)
	r.Add(key+`\InprocServer32`, "ThreadingModel", "Apartment")
	// The shell asks it whether a folder is shared.
	r.Add(`HKCR\Network\SharingHandler`, def, sharing)
	// Simple File Sharing is XP's own way on a computer outside a domain:
	// "Share this folder on the network". The Server service (Wine's
	// LanmanServer) need not run for it.
	r.Add(`HKLM\System\CurrentControlSet\Control\Lsa`, "ForceGuest", "1", "REG_DWORD")
	r.Add(`HKLM\System\CurrentControlSet\Services\LanmanServer\DefaultSecurity`, "SrvsvcDefaultShareInfo",
		hex.EncodeToString(readOnlyShare), "REG_BINARY")
	// Wine's netapi32 passes the shares to ours (patch 0176).
	r.Add(`HKLM\Software\win4wine`, "ShareProvider", `C:\xp\bin\lunaticshare.dll`)
	return r
}

// accountsRegistry: Wine's netapi32 passes XP's User Accounts over the Linux
// users to ours (patch 0179): lunaticaccounts.dll, which the account helper
// of session/account.c serves.
func accountsRegistry() *xpprefix.Reg {
	r := xpprefix.NewReg()
	r.Add(`HKLM\Software\win4wine`, "AccountProvider", `C:\xp\bin\lunaticaccounts.dll`)
	return r
}

// securityRegistry: the categories of XP's hivesft.inf by which Security Center finds
// what it lists under "Manage security settings for:" (10), and itself in none.
func securityRegistry() *xpprefix.Reg {
	const key = `HKLM\Software\Microsoft\Windows\CurrentVersion\Control Panel\Extended Properties\{305CA226-D286-468e-B848-2B2E8E697B74} 2`
	r := xpprefix.NewReg()
	r.Add(key, `%SystemRoot%\system32\firewall.cpl`, "3,10")
	r.Add(key, `%SystemRoot%\system32\inetcpl.cpl`, "3,10")
	r.Add(key, `%SystemRoot%\system32\wuaucpl.cpl`, "10")
	r.Add(key, `%SystemRoot%\system32\wscui.cpl`, "4294967295", "REG_DWORD")
	return r
}

// XP's CD burning (shell32): the class of its burning object, with the items in a CD
// drive's menu, folder and Properties, and that of the folder where files wait.
const (
	cdBurn    = "{fbeb8a05-beee-4442-804e-409d6c4515e9}"
	cdStaging = "{00da2f99-f2a6-40c2-b770-a920f8e44abc}"
	// MSDiscMasterObj, which our IMAPI server serves (xp-explorer/helpers/imapi.c).
	discMaster = "{520cca63-51a5-11d3-9144-00104ba11c5e}"
	// The proxies that carry its calls between two programs.
	discProxies = `C:\xp\bin\imapips.dll`
)

// burningRegistry is what XP's setup writes for burning CDs (HIVECLS.INF and HIVESFT.INF) and
// shell32's own registration does not, and our IMAPI server (plans/disc-burning.md). All of it is
// for 32-bit programs. Which drive is the recorder the shell finds out by itself.
func burningRegistry() *xpprefix.Reg {
	r := xpprefix.NewReg()
	classes, software := `HKLM\Software\Wow6432Node\Classes\CLSID\`, `HKLM\Software\Wow6432Node\Microsoft\Windows\CurrentVersion\`
	r.Add(classes+cdStaging+`\InprocServer32`, def, `C:\windows\system32\shell32.dll`)
	r.Add(classes+cdStaging+`\InprocServer32`, "ThreadingModel", "Apartment")
	for _, handlers := range []string{"ContextMenuHandlers", "PropertySheetHandlers", "FolderExtensions"} {
		r.Add(`HKCR\Drive\shellex\`+handlers+`\`+cdBurn, def, "")
	}
	r.Add(`HKCR\Drive\shellex\FolderExtensions\`+cdBurn, "DriveMask", "32", "REG_DWORD") // 1 << DRIVE_CDROM
	for _, system := range []string{"UDF", "CDUDF", "CDUDFRW", "UDFREADR", "UDF1.50"} {
		r.Add(software+`Explorer\CD Burning\ExcludedFS`, system, "")
	}
	r.Add(software+"ShellServiceObjectDelayLoad", "CDBurn", cdBurn)
	r.Add(classes+discMaster, def, "Microsoft IMAPI CD Burning")
	r.Add(classes+discMaster+`\LocalServer32`, def, `C:\xp\bin\imapi.exe`)
	return r
}

// hasDirectPlay is whether XP's DirectPlay was extracted.
func hasDirectPlay(assets string) bool {
	for _, name := range directPlay {
		if !files.IsFile(filepath.Join(assets, "directplay", name)) {
			return false
		}
	}
	return true
}

// directPlayRegistry gives every program XP's DirectPlay instead of Wine's,
// which cannot create a session. 64-bit programs keep Wine's: XP's is 32-bit.
func directPlayRegistry() *xpprefix.Reg {
	r := xpprefix.NewReg()
	for _, name := range []string{"dplayx", "dpwsockx", "dplaysvr.exe"} {
		r.Add(`HKCU\Software\Wine\DllOverrides`, name, "native,builtin")
	}
	return r
}

// consoleFiles are XP's Management Console (assets/mmc, plans/mmc.md). With duser.dll they go to C:\xp\mmc, never over Wine's
// system DLLs: Wine has an mmcndmgr.dll of its own, which only tells a version.
var consoleFiles = []string{"mmc.exe", "mmcbase.dll", "mmcndmgr.dll", "mfc42u.dll"}

const (
	// Our snap-in Linux Services (xp-explorer/helpers/lunaticsvc.c), its node
	// and its "about" class.
	servicesSnapin = "{6D2A7F10-3C0E-4B7E-9D55-1F0E528A7701}"
	servicesNode   = "{6D2A7F11-3C0E-4B7E-9D55-1F0E528A7701}"
	servicesAbout  = "{6D2A7F13-3C0E-4B7E-9D55-1F0E528A7701}"
)

// consoles are XP's consoles that work here, with the snap-in DLLs (assets/mmc)
// that they need, as XP names and describes them. XP's own console files hold
// image lists that Wine's comctl32 cannot read, so ours are made from Linux
// Services' (consoleFile). They go into both system directories: the shell
// finds them in the 32-bit one, and MMC, which knows 64-bit Windows, opens that
// path in the other. A state is what the snap-in keeps in its file, in base64. One
// without a description has no link in Administrative Tools, only its name for Run, as on XP.
var consoles = []struct{ title, dll, snapin, id, file, icon, state, description string }{
	{"Services", "filemgmt.dll", "{58221C66-EA27-11CF-ADCF-00AA00A80033}", "{6D2A7F14-3C0E-4B7E-9D55-1F0E528A7701}",
		"services.msc", `C:\xp\mmc\filemgmt.dll|0`, "", "Start, stop, and configure Windows services."},
	{"Shared Folders", "filemgmt.dll", "{58221C65-EA27-11CF-ADCF-00AA00A80033}", "{6D2A7F15-3C0E-4B7E-9D55-1F0E528A7701}",
		"fsmgmt.msc", `C:\xp\mmc\filemgmt.dll|1`, "", "See who uses this computer's shared folders and their open files."},
	{"Event Viewer", "els.dll", "{975797FC-4E2A-11D0-B702-00C04FD8DBF7}", "{6D2A7F16-3C0E-4B7E-9D55-1F0E528A7701}",
		"eventvwr.msc", `C:\xp\mmc\els.dll|0`, "", "Display the messages of the Linux system and its programs."},
	// Without a state the certificates are the current user's, which count for Windows
	// programs only; the computer's are those of Linux (plans/certificates.md).
	{"Certificates", "certmgr.dll", certificatesSnapin, "{6D2A7F17-3C0E-4B7E-9D55-1F0E528A7701}",
		"certmgr.msc", "", "", ""},
	{"Certificates", "certmgr.dll", certificatesSnapin, "{6D2A7F18-3C0E-4B7E-9D55-1F0E528A7701}",
		"certlm.msc", `C:\xp\mmc\certmgr.dll|0`, localComputer, "See and change which certificates this computer trusts."},
}

const (
	certificatesSnapin = "{53D6AB1D-2488-11D1-A28C-00C04FB94F17}"
	// "Computer account", "Local computer", as the snap-in's own wizard saves them.
	localComputer = "EScAAGUAAAAAAAIAAAAAAAAAAAAAAAAAAgAAAAAAAgAAAAAA"
)

// The IDs in linux-services.msc that another console has others for: the
// file's own, and the snap-in's.
const servicesConsole = "{6D2A7F12-3C0E-4B7E-9D55-1F0E528A7701}"

// consoleFile makes a console of the text of linux-services.msc: another
// snap-in under another title. Without the Extended view, a web page beside
// the list, which stays empty here.
func consoleFile(text, title, snapin, id, state string) string {
	if state != "" {
		text = strings.Replace(text, "            <ComponentDatas/>\n", "            <ComponentDatas>\n              <ComponentData>\n"+
			`                <GUID Name="Snapin">`+snapin+"</GUID>\n"+`                <Stream BinaryRefIndex="1"/>`+
			"\n              </ComponentData>\n            </ComponentDatas>\n", 1)
		text = strings.Replace(text, "  </BinaryStorage>", "    <Binary>\n"+state+"\n    </Binary>\n  </BinaryStorage>", 1)
	}
	return strings.NewReplacer(servicesConsole, id, servicesSnapin, snapin, "Linux Services", title,
		`AllExtensionsEnabled="true"/>`, `AllExtensionsEnabled="false"><Extensions/></Snapin>`).Replace(text)
}

// eventLogRegistry names our event log provider and the logs that XP's Event
// Viewer lists (xp-explorer/helpers/lunaticevents.c, which adds their sources
// while it reads them). The Eventlog service's own Parameters key would be listed too (Wine patch L0036).
func eventLogRegistry() string {
	r := xpprefix.NewReg()
	r.Add(`HKLM\Software\win4wine`, "EventLogProvider", `C:\xp\bin\lunaticevents.dll`)
	service := `HKLM\System\CurrentControlSet\Services\Eventlog`
	r.Add(service, "ServiceDll", `C:\windows\system32\wevtsvc.dll`)
	for _, log := range []string{"Application", "Security", "System"} {
		r.AddMulti(service+`\`+log, "Sources", nil)
	}
	return r.Text() + "[-HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\Eventlog\\Parameters]\r\n\r\n"
}

// rootStoreRegistry names our provider of the computer's trusted certificates
// (xp-explorer/helpers/lunaticcerts.c, Wine patch L0082), and makes the
// certificate stores that every XP has: Certificates lists those that have a key.
func rootStoreRegistry() string {
	r := xpprefix.NewReg()
	r.Add(`HKLM\Software\win4wine`, "RootStoreProvider", `C:\xp\bin\lunaticcerts.dll`)
	for _, store := range []string{"MY", "Root", "Trust", "CA", "TrustedPublisher", "Disallowed", "AuthRoot", "TrustedPeople"} {
		for _, hive := range []string{"HKCU", "HKLM"} {
			r.AddKey(hive + `\Software\Microsoft\SystemCertificates\` + store)
		}
	}
	return r.Text()
}

// hasConsole is whether XP's Management Console was extracted.
func hasConsole(assets string) bool {
	for _, name := range consoleFiles {
		if !files.IsFile(filepath.Join(assets, "mmc", name)) {
			return false
		}
	}
	return files.IsFile(filepath.Join(assets, "system32/duser.dll"))
}

// consoleRegistry opens .msc files in the console and tells it about our
// snap-in. The console registers the same class for a mmc.exe in system32, which
// is not there. "/32": without it the 32-bit console first says that it cannot start
// a 64-bit one.
func consoleRegistry() *xpprefix.Reg {
	r := xpprefix.NewReg()
	r.Add(`HKCU\Software\Wine\AppDefaults\mmc.exe\DllOverrides`, "mmcndmgr", "native")
	// Shared Folders' Share Permissions: Wine's page shows no check boxes and changes nothing.
	for _, program := range []string{"mmc.exe", "shrpubw.exe"} {
		r.Add(`HKCU\Software\Wine\AppDefaults\`+program+`\DllOverrides`, "aclui", "native,builtin")
	}
	r.Add(`HKCR\.msc`, def, "MSCFile")
	class := `HKCR\MSCFile`
	r.Add(class, def, "Microsoft Common Console Document")
	r.Add(class, "FriendlyTypeName", `@C:\xp\mmc\mmcbase.dll,-130`)
	r.Add(class+`\DefaultIcon`, def, `C:\xp\mmc\mmc.exe,1`)
	r.Add(class+`\shell`, def, "open")
	r.Add(class+`\shell\open`, "MUIVerb", `@C:\xp\mmc\mmcbase.dll,-13349`)
	r.Add(class+`\shell\open\command`, def, `"C:\xp\mmc\mmc.exe" /32 "%1" %*`)
	r.Add(class+`\shell\Author`, "MUIVerb", `@C:\xp\mmc\mmcbase.dll,-13351`)
	r.Add(class+`\shell\Author\command`, def, `"C:\xp\mmc\mmc.exe" /32 /a "%1" %*`)
	r.Add(`HKLM\Software\Microsoft\Windows\CurrentVersion\App Paths\mmc.exe`, def, `C:\xp\mmc\mmc.exe`)
	for _, class := range [][2]string{{servicesSnapin, "Linux Services"}, {servicesAbout, "Linux Services About"}} {
		r.Add(`HKCR\CLSID\`+class[0], def, class[1])
		r.Add(`HKCR\CLSID\`+class[0]+`\InprocServer32`, def, `C:\xp\bin\lunaticsvc.dll`)
		r.Add(`HKCR\CLSID\`+class[0]+`\InprocServer32`, "ThreadingModel", "Apartment")
	}
	mmc := `HKLM\Software\Microsoft\MMC`
	snapin := mmc + `\SnapIns\` + servicesSnapin
	r.Add(snapin, "NameString", "Linux Services")
	r.Add(snapin, "Provider", "LunaticOS")
	r.Add(snapin, "Version", "1.0")
	r.Add(snapin, "About", servicesAbout)
	r.AddKey(snapin + `\StandAlone`)
	r.AddKey(snapin + `\NodeTypes\` + servicesNode)
	r.AddKey(mmc + `\NodeTypes\` + servicesNode)
	return r
}

// installConsole registers the console, as XP's setup has it register itself,
// and puts Linux Services into the Start menu's System Tools: XP leaves
// Administrative Tools out of All Programs.
func installConsole(assets, prefix, wine string) {
	e := env(prefix, "WINEDLLOVERRIDES=mscoree,mshtml=;mmcndmgr=n")
	if code := xputil.Run(e, false, 0, wine, `C:\windows\syswow64\regsvr32.exe`, "/s", `C:\xp\mmc\mmcndmgr.dll`); code != 0 {
		fmt.Printf("* mmcndmgr.dll did not register (regsvr32 returned %d)\n", code)
	}
	// The DLL starts "mmc.exe -32 -RegServer" and does not wait for it: that one
	// would write its .msc class over ours.
	if !waitFor(60*time.Second, func(command string) bool {
		return strings.Contains(command, "mmc.exe") && strings.Contains(command, "-RegServer")
	}) {
		fmt.Println("* mmc.exe did not finish registering")
	}
	// "Run as...", which it adds, has nobody to run it as.
	texts := []string{"Windows Registry Editor Version 5.00\r\n\r\n[-HKEY_CLASSES_ROOT\\MSCFile\\shell\\RunAs]\r\n\r\n",
		consoleRegistry().Text(), eventLogRegistry(), rootStoreRegistry()}
	regedits(wine, prefix, append(texts, adminToolsRegistry(assets)...)...)
	xpprefix.SaveShortcut(wine, prefix, env(prefix), xpprefix.AccessoryLink(assets, prefix, "system", "Linux Services.lnk"),
		`C:\xp\mmc\mmc.exe`, `/32 "C:\xp\bin\linux-services.msc"`, `C:\xp\mmc`, `C:\xp\bin\linux-services.ico`,
		"Starts and stops the services of the Linux system")
	text, err := os.ReadFile(filepath.Join(bridge(), "linux-services.msc"))
	must(err)
	var dlls []string
	for _, c := range consoles {
		if !files.IsFile(filepath.Join(assets, "mmc", c.dll)) {
			fmt.Printf("* Left out: %s, which was not extracted\n", c.title)
			continue
		}
		title := c.title
		if c.state == localComputer {
			title += " (Local Computer)" // as the snap-in calls it when it is added by hand
		}
		if dll := `C:\xp\mmc\` + c.dll; !slices.Contains(dlls, dll) {
			dlls = append(dlls, dll)
		}
		// Where XP has them, so that Run finds them by name.
		for _, system := range winerun.Systems(prefix) {
			must(xputil.WriteText(filepath.Join(system, c.file),
				consoleFile(string(text), title, c.snapin, c.id, c.state)))
		}
		if c.description == "" {
			continue
		}
		xpprefix.SaveShortcut(wine, prefix, env(prefix), xpprefix.AdministrativeLink(c.title+".lnk"),
			`C:\xp\mmc\mmc.exe`, `/32 "C:\windows\system32\`+c.file+`"`, `C:\xp\mmc`, c.icon, c.description)
	}
	xputil.RegisterDLLs(e, wine, notRegistered, dlls...)
}

// notRegistered tells which DLL regsvr32 could not register.
func notRegistered(dll string, code int) {
	fmt.Printf("* %s did not register (regsvr32 returned %d)\n", dll[strings.LastIndex(dll, `\`)+1:], code)
}

// waitFor waits until none of this user's programs has a command line that
// MATCHES, and tells whether that was before TIMEOUT.
func waitFor(timeout time.Duration, matches func(command string) bool) bool {
	for end := time.Now().Add(timeout); ; time.Sleep(50 * time.Millisecond) {
		running := false
		for _, path := range files.Glob("/proc", "[0-9]*") {
			// Another user's, or one that has just ended, is empty
			if command, err := os.ReadFile(filepath.Join(path, "cmdline")); err == nil && matches(string(command)) {
				running = true
				break
			}
		}
		if !running {
			return true
		}
		if time.Now().After(end) {
			return false
		}
	}
}

// Scheduled Tasks: the folder, and what the shell asks about a .job file.
const (
	tasksFolder     = "{D6277990-4C6A-11CF-8D87-00AA0060F5BF}"
	tasksIcons      = "{DD2110F0-9EEF-11CF-8D8E-00AA0060F5BF}"
	tasksProperties = "{797F1E90-9EDD-11CF-8D8E-00AA0060F5BF}"
	tasksDLL        = `C:\xp\mstask.dll`
)

func hasTasks(assets string) bool {
	return files.IsFile(filepath.Join(assets, "tasks/mstask.dll"))
}

// tasksRegistry is what the CD's MSTASK.INF registers for the shell, with the
// DLL beside Explorer: the one in the system directory stays Wine's, with the
// API that other programs use. Beside it, because Control Panel's categories ask for the
// icon as "mstask.dll,-100", without a path.
func tasksRegistry() *xpprefix.Reg {
	r := xpprefix.NewReg()
	r.Add(`HKCU\Software\Wine\AppDefaults\xp-explorer.exe\DllOverrides`, "mstask", "native,builtin")
	for _, c := range [][2]string{{tasksFolder, "Scheduled Tasks"}, {tasksIcons, "Scheduling UI icon handler"},
		{tasksProperties, "Scheduling UI property sheet handler"}} {
		class := `HKCR\CLSID\` + c[0]
		r.Add(class, def, c[1])
		r.Add(class+`\InProcServer32`, def, tasksDLL)
		r.Add(class+`\InProcServer32`, "ThreadingModel", "Both")
		r.Add(`HKLM\Software\Microsoft\Windows\CurrentVersion\Shell Extensions\Approved`, c[0], c[1])
	}
	folder := `HKCR\CLSID\` + tasksFolder
	r.Add(folder, "LocalizedString", "@"+tasksDLL+",-3408")
	r.Add(folder+`\DefaultIcon`, def, tasksDLL+",-100")
	r.Add(folder+`\ShellFolder`, "Attributes", "00000021", "REG_BINARY")
	r.Add(`HKLM\Software\Microsoft\Windows\CurrentVersion\Explorer\ControlPanel\NameSpace\`+tasksFolder, def, "Scheduled Tasks")
	r.Add(`HKCR\.job`, def, "JobObject")
	r.Add(`HKCR\JobObject`, def, "Task Scheduler Task Object")
	r.Add(`HKCR\JobObject\CLSID`, def, "{148BD520-A2AB-11CE-B11F-00AA00530503}")
	r.AddKey(`HKCR\JobObject\shell`)
	r.AddKey(`HKCR\JobObject\shellex\PropertySheetHandlers\` + tasksProperties)
	r.Add(`HKCR\JobObject\shellex\IconHandler`, def, tasksIcons)
	// The API's classes, without a path: Explorer and Backup have XP's DLL beside
	// them, whose tasks bring the Schedule page that Backup asks for; every
	// other program finds Wine's in the system directory.
	for _, class := range []string{"{148BD520-A2AB-11CE-B11F-00AA00530503}", "{148BD52A-A2AB-11CE-B11F-00AA00530503}"} {
		r.Add(`HKCR\CLSID\`+class+`\InprocServer32`, def, "mstask.dll")
	}
	r.Add(`HKLM\Software\Microsoft\SchedulingAgent`, "TasksFolder", `C:\windows\Tasks`)
	r.Add(`HKLM\Software\Microsoft\SchedulingAgent`, "LogPath", `C:\windows\SchedLgU.Txt`)
	return r
}

// installTasks registers the folder, and links it in System Tools as XP does.
func installTasks(assets, prefix, wine string) {
	regedit(wine, prefix, tasksRegistry().Text())
	xpprefix.SaveShortcut(wine, prefix, env(prefix), xpprefix.AccessoryLink(assets, prefix, "system", "Scheduled Tasks.lnk"),
		`C:\xp\xp-explorer.exe`, `::{20D04FE0-3AEA-1069-A2D8-08002B30309D}\::{21EC2020-3AEA-1069-A2DD-08002B30309D}\::`+tasksFolder,
		"", tasksDLL+"|-100", "Schedules programs to run at a time you choose")
}

// Windows Image Acquisition: XP's service for cameras, its folder in My Computer
// and its wizard (plans/webcam.md). Wine's setupapi names the Linux cameras to it
// (Wine patch L0068), and xptray.exe tells it when one comes or goes.
const camerasFolder = "{E211B736-43FD-11D1-9EFB-0000F8757FCD}"

// cameraFiles go to the 32-bit system directory: the service and the folder load
// each other by name, and the service's DLLs are where XP's sti.dll looks.
var cameraFiles = []string{"sti.dll", "wiaservc.dll", "wiavusd.dll", "wiavideo.dll", "wiadefui.dll", "wiashext.dll",
	"camocx.dll", "wiasf.ax", "wiaacmgr.exe"}

func hasCamera(assets string) bool {
	for _, name := range cameraFiles {
		if !files.IsFile(filepath.Join(assets, "camera", name)) {
			return false
		}
	}
	return true
}

// cameraRegistry is what the CD's STI.INF writes. The service is Wine's of the
// same name, with XP's DLL in a 32-bit host; a new Wine sets it back, and extras,
// which run again then, give it back to XP's.
func cameraRegistry() *xpprefix.Reg {
	r := xpprefix.NewReg()
	service := `HKLM\System\CurrentControlSet\Services\StiSvc`
	r.Add(service, "DisplayName", "Windows Image Acquisition (WIA)")
	r.Add(service, "Description", "Provides image acquisition services for scanners and cameras.")
	r.Add(service, "ImagePath", `C:\windows\syswow64\svchost.exe -k imgsvc`)
	r.Add(service, "ObjectName", "LocalSystem")
	r.Add(service, "Type", "32", "REG_DWORD") // SERVICE_WIN32_SHARE_PROCESS
	r.Add(service, "Start", "3", "REG_DWORD") // when My Computer is opened
	r.Add(service, "ErrorControl", "1", "REG_DWORD")
	r.Add(service+`\Parameters`, "ServiceDll", `C:\windows\syswow64\wiaservc.dll`)
	r.AddMulti(`HKLM\Software\Microsoft\Windows NT\CurrentVersion\SvcHost`, "imgsvc", []string{"StiSvc"})
	for _, event := range [][2]string{{"Connected", "{A28BBADE-64B6-11D2-A231-00C04FA31809}"},
		{"Disconnected", "{143E4E83-6497-11D2-A231-00C04FA31809}"}, {"STIProxyEvent", "{D711F81F-1F0D-422D-8641-927D1B93E5E5}"}} {
		key := `HKLM\System\CurrentControlSet\Control\StillImage\Events\` + event[0]
		r.Add(key, "GUID", event[1])
		r.Add(key, "LaunchApplications", "*")
	}
	class := `HKLM\System\CurrentControlSet\Control\Class\{6BDD1FC6-810F-11D0-BEC7-08002BE2092F}`
	r.Add(class, def, "Imaging devices")
	r.Add(class, "Class", "Image")
	r.Add(`HKLM\Software\Microsoft\Windows\CurrentVersion\Explorer\MyComputer\NameSpace\DelegateFolders\`+camerasFolder, def,
		"Scanners & Cameras")
	return r
}

func stageCamera(prefix string) {
	system := winerun.System(prefix)
	for _, name := range cameraFiles {
		source, target := filepath.Join(prefix, "drive_c/xp/camera", name), filepath.Join(system, name)
		if files.IsFile(source) && !samefile.Same(source, target) {
			temporary := filepath.Join(system, "."+name+".xp")
			files.Copy(source, temporary)
			must(os.Rename(temporary, target))
		}
	}
}

// installCamera has XP's files register themselves, as XP's setup does.
func installCamera(prefix, wine string) {
	regedit(wine, prefix, cameraRegistry().Text())
	e := env(prefix, "WINEDLLOVERRIDES=mscoree,mshtml=")
	var dlls, programs []string
	for _, name := range cameraFiles {
		if path := `C:\windows\syswow64\` + name; strings.HasSuffix(name, ".exe") {
			programs = append(programs, path)
		} else {
			dlls = append(dlls, path)
		}
	}
	xputil.RegisterDLLs(e, wine, notRegistered, dlls...)
	for _, program := range programs {
		if code := xputil.Run(e, false, 0, wine, program, "/RegServer"); code != 0 {
			fmt.Printf("* %s did not register (%d)\n", program, code)
		}
	}
}

// XP's Backup, in C:\xp\backup.
const backupProgram = `C:\xp\backup\ntbackup.exe`

func hasBackup(assets string) bool {
	for _, name := range []string{"backup/ntbackup.exe", "backup/ntmsapi.dll", "mmc/mfc42u.dll"} {
		if !files.IsFile(filepath.Join(assets, name)) {
			return false
		}
	}
	return true
}

// backupRegistry tells the shell about Backup, as XP's setup does: Backup Now
// in a drive's Properties (HIVESFT.INF), and the .bkf files.
func backupRegistry() *xpprefix.Reg {
	r := xpprefix.NewReg()
	// Its trees of files need XP's common controls, which are beside it.
	r.Add(`HKCU\Software\Wine\AppDefaults\ntbackup.exe\DllOverrides`, "comctl32", "native,builtin")
	// The Schedule page of its jobs (tasksRegistry).
	r.Add(`HKCU\Software\Wine\AppDefaults\ntbackup.exe\DllOverrides`, "mstask", "native,builtin")
	// Without this it says at every start that Removable Storage, the service for
	// tape drives, is not running.
	r.Add(`HKCU\Software\Microsoft\Ntbackup`, "Dont Show MS Warning", "1", "REG_DWORD")
	const starter = `%SystemRoot%\system32\ntbackup.exe`
	r.Add(`HKLM\Software\Microsoft\Windows\CurrentVersion\Explorer\MyComputer\BackupPath`, def, starter, "REG_EXPAND_SZ")
	r.Add(`HKCR\.bkf`, def, "msbackupfile")
	r.Add(`HKCR\msbackupfile`, def, "Windows Backup File")
	r.Add(`HKCR\msbackupfile\DefaultIcon`, def, backupProgram+",0")
	r.Add(`HKCR\msbackupfile\shell\open\command`, def, starter, "REG_EXPAND_SZ")
	// What Backup leaves out, whatever is ticked: XP's own entries that apply
	// here, then what has no end or no content on Linux (Z: is the whole system),
	// and LunaticOS itself with this prefix, which holds Z: again.
	left := `HKLM\System\CurrentControlSet\Control\BackupRestore\FilesNotToBackup`
	r.AddMulti(left, "Internet Explorer", []string{`%UserProfile%\index.dat /s`})
	r.AddMulti(left, "Temporary Files", []string{`%TEMP%\* /s`})
	var linux []string
	for _, dir := range []string{"proc", "sys", "dev", "run"} {
		linux = append(linux, `Z:\`+dir+`\* /s`)
	}
	r.AddMulti(left, "Linux devices", linux)
	local := filepath.Join(root(), ".local")
	own := []string{"Z:" + strings.ReplaceAll(local, "/", `\`) + `\* /s`}
	if home, err := os.UserHomeDir(); err == nil {
		if rest, ok := strings.CutPrefix(local, home+"/"); ok {
			own = append(own, `H:\`+strings.ReplaceAll(rest, "/", `\`)+`\* /s`)
		}
	}
	r.AddMulti(left, "LunaticOS", own)
	return r
}

// installBackup registers Backup, and links it in System Tools as XP does.
func installBackup(assets, prefix, wine string) {
	regedit(wine, prefix, backupRegistry().Text())
	xpprefix.SaveShortcut(wine, prefix, env(prefix), xpprefix.AccessoryLink(assets, prefix, "system", "Backup.lnk"),
		backupProgram, "", `C:\xp\backup`, backupProgram,
		"Archives data to protect it from accidental loss")
}

// installRestore puts our rstrui.exe (xp-explorer/helpers/restore.c), which opens
// Timeshift, where Control Panel looks for XP's System Restore, with XP's icon
// if that was extracted, and links it in System Tools as XP does.
func installRestore(assets, prefix, wine string) {
	source, icon := filepath.Join(bridge(), "rstrui.exe"), filepath.Join(assets, "restore/rstrui.exe")
	for _, system := range winerun.Systems(prefix) {
		folder := filepath.Join(system, "restore")
		must(os.MkdirAll(folder, 0o777))
		target := filepath.Join(folder, "rstrui.exe")
		files.Copy(source, target)
		if files.IsFile(icon) {
			xputil.Run(env(prefix), false, 0, wine, source, "/icon", winerun.WindowsPath(icon), winerun.WindowsPath(target))
		}
	}
	xpprefix.SaveShortcut(wine, prefix, env(prefix), xpprefix.AccessoryLink(assets, prefix, "system", "System Restore.lnk"),
		restoreProgram, "", "", restoreProgram, "Restores the system to a selected restore point")
}

const restoreProgram = `C:\windows\system32\restore\rstrui.exe`

// remoteRegistry adds System Properties' Remote tab, as remotepg.dll registers
// itself. Nothing here answers a Remote Desktop connection: the policy keeps its
// box off and grey (plans/control-panel.md, D4). Remote Assistance has no such
// box, but forgets a tick, as its class (racpldlg.dll) is not installed.
func remoteRegistry() *xpprefix.Reg {
	const class, name = "{F0152790-D56E-4445-850E-4F3117DB740C}", "Remote Sessions CPL Extension"
	r := xpprefix.NewReg()
	r.Add(`HKCR\CLSID\`+class, def, name)
	r.Add(`HKCR\CLSID\`+class+`\InProcServer32`, def, `C:\windows\system32\remotepg.dll`)
	r.Add(`HKCR\CLSID\`+class+`\InProcServer32`, "ThreadingModel", "Apartment")
	r.Add(`HKLM\Software\Microsoft\Windows\CurrentVersion\Shell Extensions\Approved`, class, name)
	r.Add(`HKLM\Software\Microsoft\Windows\CurrentVersion\Controls Folder\System\shellex\PropertySheetHandlers\`+name, def, class)
	r.Add(`HKLM\System\CurrentControlSet\Control\Terminal Server`, "fDenyTSConnections", "1", "REG_DWORD")
	r.Add(`HKLM\Software\Policies\Microsoft\Windows NT\Terminal Services`, "fDenyTSConnections", "1", "REG_DWORD")
	return r
}

// hasData is whether XP's database components were extracted.
func hasData(assets string) bool {
	for _, name := range []string{"msado15.dll", "oledb32.dll", "msjet40.dll"} {
		if !files.IsFile(filepath.Join(assets, "data", name)) {
			return false
		}
	}
	return true
}

func dataRegistry() *xpprefix.Reg {
	r := xpprefix.NewReg()
	for _, dll := range dataOverrides {
		r.Add(`HKCU\Software\Wine\DllOverrides`, dll, "native,builtin")
	}
	// The version of the data access components, as programs check for it (HIVESFT.INF).
	for _, name := range []string{"Version", "FullInstallVer"} {
		r.Add(`HKLM\Software\Microsoft\DataAccess`, name, "2.81.1132.0")
	}
	return r
}

type dataTarget struct{ source, target string }

// dataTargets are (file of the data group, where it goes in the prefix).
func dataTargets(prefix string) []dataTarget {
	common := filepath.Join(winerun.ProgramFiles(prefix)[0], "Common Files")
	placed := map[string]string{}
	for _, f := range dataFolders {
		for _, name := range f.names {
			// Wine's folders may differ in case from XP's; Linux tells them apart.
			placed[name] = files.Find(common, f.path)
		}
	}
	system := winerun.System(prefix)
	var out []dataTarget
	for _, source := range files.Glob(filepath.Join(prefix, "drive_c/xp/data"), "*") {
		dir, ok := placed[filepath.Base(source)]
		if !ok {
			dir = system
		}
		out = append(out, dataTarget{source, filepath.Join(dir, filepath.Base(source))})
	}
	return out
}

func stageData(prefix string) {
	for _, t := range dataTargets(prefix) {
		if !samefile.Same(t.source, t.target) {
			must(os.MkdirAll(filepath.Dir(t.target), 0o777))
			temporary := filepath.Join(filepath.Dir(t.target), "."+filepath.Base(t.target)+".xp")
			files.Copy(t.source, temporary)
			must(os.Rename(temporary, t.target))
		}
	}
}

// installData: XP's database components register themselves, as XP's
// setup has them do. After wineboot, which registers Wine's own ADO and
// OLE DB over them.
func installData(prefix, wine string) {
	e := env(prefix, "WINEDLLOVERRIDES=mscoree,mshtml=")
	targets := map[string]string{}
	for _, t := range dataTargets(prefix) {
		targets[filepath.Base(t.source)] = t.target
	}
	var dlls []string
	for _, name := range dataRegister {
		target, ok := targets[name]
		if !ok {
			continue
		}
		// By its path on C:, which the library writes into the registry.
		rel, err := filepath.Rel(filepath.Join(prefix, "drive_c"), target)
		must(err)
		dlls = append(dlls, `C:\`+strings.ReplaceAll(rel, "/", `\`))
	}
	xputil.RegisterDLLs(e, wine, notRegistered, dlls...)
}

var regSZ = regexp.MustCompile(`REG_(?:EXPAND_)?SZ[ \t]+(.*)`)

// imageClasses are the disc images' file types and their classes.
var imageClasses = [][2]string{{".iso", isoClass}, {".img", floppyClass}, {".ima", floppyClass}, {".vfd", floppyClass}}

// setClass makes TYPE's files CLASS's, unless a program has given them a
// class of its own.
func setClass(wine, prefix, extension, class string) {
	e := env(prefix, "WINEDLLOVERRIDES=mscoree,mshtml=")
	out, _, status := xputil.Capture(e, 0, nil, true, wine, "reg", "query", `HKCR\`+extension, "/ve")
	var value []string
	if status == 0 {
		value = regSZ.FindStringSubmatch(out)
	}
	// "(value not set)": a key without a default value.
	if value == nil || slices.Contains([]string{"", "(value not set)", class}, strings.TrimSpace(value[1])) {
		regedit(wine, prefix, "Windows Registry Editor Version 5.00\r\n\r\n"+
			"[HKEY_CLASSES_ROOT\\"+extension+"]\r\n@=\""+class+"\"\r\n")
	}
}

// regKeys are reg_values' result: {key in lower case: (key, {value name in
// lower case, noneName the default: its line})}, in order.
type regKey struct {
	key    string
	values map[string]string
}

const noneName = "\x00none"

var valueName = regexp.MustCompile(`^(@|"(?:[^"\\\n]|\\[^\n])*")=`)

// regValues is reg_values(text): continuation lines are left out.
func regValues(text string) *omap.Map[string, *regKey] {
	keys := omap.New[string, *regKey]()
	var values map[string]string
	for _, line := range textenc.Lines(text) {
		if strings.HasPrefix(line, "[") && !strings.HasPrefix(line, "[-") {
			end := strings.LastIndex(line, "]")
			if end < 0 {
				panic(fmt.Errorf("ValueError: substring not found"))
			}
			key := line[1:end]
			k, ok := keys.Get(strings.ToLower(key))
			if !ok {
				k = &regKey{key, map[string]string{}}
				keys.Set(strings.ToLower(key), k)
			}
			values = k.values
		} else if values != nil {
			if m := valueName.FindStringSubmatch(line); m != nil {
				name := noneName
				if m[1] != "@" {
					name = strings.ToLower(m[1][1 : len(m[1])-1])
				}
				values[name] = line
			}
		}
	}
	return keys
}

func lookup(keys *omap.Map[string, *regKey], key, name string) (string, bool) {
	k, ok := keys.Get(strings.ToLower(key))
	if !ok {
		return "", false
	}
	line, ok := k.values[name]
	return line, ok
}

func lowerName(name string) string {
	if name == noneName || name == "" {
		return name
	}
	return strings.ToLower(name)
}

// wineNames are the names that Wine gives classes of files, in English in every
// language: XP's own replace them.
var wineNames = map[string]string{"chm.file": "Compiled HTML Help File", "cplfile": "Control Panel Item",
	"exefile": "Application", "hlpfile": "Help File", "htmlfile": "HTML Document", "inffile": "Setup Information",
	"inifile": "Configuration Settings", "lnkfile": "Shortcut", "rtffile": "Rich Text Document",
	"txtfile": "Text Document"}

// fileTypesText is file_types(hivecls, shell32, present): the .reg text
// that gives FILE_TYPES what XP's setup registers for them (HIVECLS, its
// INF's text): the extension's class, the class's name, AlwaysShowExt and
// icon, and what runs a batch file; the names of the classes that Wine names
// in English; and the extensions of PERCEIVED_TYPES their kind (SHELL32, its
// REGINST's text). Only values missing from PRESENT (an export of HKCR)
// are added, and an extension that has another class keeps it.
func fileTypesText(hivecls, shell32, presentText string) string {
	present := regValues(presentText)
	const root = `HKEY_CLASSES_ROOT\`
	added := omap.New[string, *omap.Map[string, string]]()
	defaultOf := func(keys *omap.Map[string, *regKey], key string) string {
		line, _ := lookup(keys, root+key, noneName)
		if strings.HasPrefix(line, `@="`) && len(line) >= 4 {
			_, size := utf8.DecodeLastRuneInString(line)
			return line[3 : len(line)-size]
		}
		return ""
	}
	add := func(key, name, line string) {
		old, ok := lookup(present, root+key, lowerName(name))
		if !ok || old == `@=""` {
			values, ok := added.Get(root + key)
			if !ok {
				values = omap.New[string, string]()
				added.Set(root+key, values)
			}
			values.Set(name, line)
		}
	}
	// The names that Wine gives in English, where XP has its own.
	var english []string
	for class, name := range wineNames {
		if defaultOf(present, class) == name {
			english = append(english, class)
		}
	}
	sort.Strings(english)
	for _, class := range english {
		own := regValues(xpreg.HiveEntries(hivecls, "HKCR", []string{class}, xpreg.Options{}))
		if line, _ := lookup(own, root+class, noneName); line != "" {
			values := omap.New[string, string]()
			values.Set(noneName, line)
			added.Set(root+class, values)
		}
	}
	extensions := regValues(xpreg.HiveEntries(hivecls, "HKCR", fileTypes, xpreg.Options{}))
	classes := omap.New[string, string]()
	set := map[string]bool{}
	for _, extension := range fileTypes {
		name := defaultOf(extensions, extension)
		classes.Set(extension, name)
		if name != "" {
			set[name] = true
		}
	}
	var names []string
	for name := range set {
		names = append(names, name)
	}
	sort.Strings(names)
	xp := regValues(xpreg.HiveEntries(hivecls, "HKCR", names, xpreg.Options{}))
	for extension, name := range classes.All() {
		if name == "" {
			continue
		}
		if d := defaultOf(present, extension); d != "" && d != name {
			continue
		}
		add(extension, noneName, `@="`+name+`"`)
		for _, kv := range [][2]string{{name, noneName}, {name, "AlwaysShowExt"}, {name + `\DefaultIcon`, noneName}} {
			if line, _ := lookup(xp, root+kv[0], lowerName(kv[1])); line != "" {
				add(kv[0], kv[1], line)
			}
		}
		// What runs or edits a batch file; Wine has no commands for its class.
		if name == "batfile" || name == "cmdfile" {
			for _, verb := range []string{"open", "edit"} {
				key := name + `\shell\` + verb + `\command`
				if line, _ := lookup(xp, root+key, noneName); line != "" {
					add(key, noneName, line)
				}
			}
		}
		if icon, ok := fileTypeIcons[name]; ok {
			add(name+`\DefaultIcon`, noneName, "@=hex(2):"+winerun.HexBytes(textenc.UTF16LEBytes(icon+"\x00")))
		}
	}
	for _, k := range regValues(xpreg.HiveEntries(shell32, "HKCR", []string{""}, xpreg.Options{})).All() {
		extension := ""
		if len(k.key) >= len(root) {
			extension = k.key[len(root):]
		}
		line := k.values["perceivedtype"]
		_, after, _ := strings.Cut(line, "=")
		if strings.HasPrefix(extension, ".") && !strings.Contains(extension, `\`) &&
			slices.Contains(perceivedTypes, strings.Trim(after, `"`)) {
			add(extension, "PerceivedType", line)
		}
	}
	// XP's setup gives text files' icon; wmp.inf has given audio's and video's.
	text := `SystemFileAssociations\text\DefaultIcon`
	if line, ok := lookup(regValues(xpreg.HiveEntries(hivecls, "HKCR", []string{text}, xpreg.Options{})), root+text, noneName); ok && line != "" {
		add(text, noneName, line)
	}
	// Web pages: IE's setup gives them their class on XP, and Wine's mshtml, which
	// does it here, is off in this prefix. Without it nothing opens them, the
	// tour's pages included. The class opens the Linux browser.
	for _, extension := range []string{".htm", ".html"} {
		if d := defaultOf(present, extension); d == "" || d == "htmlfile" {
			add(extension, noneName, `@="htmlfile"`)
			add(extension, "Content Type", `"Content Type"="text/html"`)
			add("htmlfile", noneName, `@="HTML Document"`)
			add(`htmlfile\DefaultIcon`, noneName, "@=hex(2):"+winerun.HexBytes(textenc.UTF16LEBytes(webPageIcon+"\x00")))
		}
	}
	lines := []string{"Windows Registry Editor Version 5.00", ""}
	for key, values := range added.All() {
		lines = append(lines, "["+key+"]")
		for _, line := range values.All() {
			lines = append(lines, line)
		}
		lines = append(lines, "")
	}
	return strings.Join(lines, "\r\n") + "\r\n"
}

// addFileTypes is XP's icons for file types, as far as the prefix has none
// (file_types).
func addFileTypes(assets, prefix, wine string) {
	inf := filepath.Join(assets, "inf/hivecls.inf")
	if !files.IsFile(inf) {
		return
	}
	e := env(prefix)
	temp, err := os.MkdirTemp("", "tmp")
	must(err)
	present := func() string {
		defer os.RemoveAll(temp)
		export := filepath.Join(temp, "classes.reg")
		xputil.Run(e, true, 0, wine, `C:\windows\syswow64\regedit.exe`, "/E", winerun.WindowsPath(export), "HKEY_CLASSES_ROOT")
		return readINF(export)
	}()
	shell32 := reginst(filepath.Join(assets, "system32/shell32.dll"), "")
	regedit(wine, prefix, fileTypesText(readINF(inf), shell32, present))
	regedit(wine, prefix, mediaTypesText(present))
}

// mediaTypes are Windows Media Player's classes, which XP's unregmp2.exe
// registers in code: those of a file's kind (audio, video) are for Explorer
// alone, and ShellExecute found no program for the others' files. TITLE is the
// number of the name in unregmp2.exe. (.avi, .mid and .wav have
// HIVECLS.INF's.)
var mediaTypes = []struct {
	class, name string
	title       int
	extensions  []string
}{
	{"mp3file", "MP3 Format Sound", 9925, []string{".mp3"}},
	{"m3ufile", "M3U file", 9926, []string{".m3u"}},
	{"mpegfile", "Movie Clip", 9902, []string{".m1v", ".mp2", ".mp2v", ".mpa", ".mpe", ".mpeg", ".mpg", ".mpv2"}},
	{"WMAFile", "Windows Media Audio file", 9912, []string{".wma"}},
	{"WMVFile", "Windows Media Audio/Video file", 9914, []string{".wmv"}},
	{"ASFFile", "Windows Media Audio/Video file", 9909, []string{".asf", ".wm"}},
	{"ASXFile", "Windows Media Audio/Video playlist", 9910, []string{".asx", ".wmx"}},
	{"WAXFile", "Windows Media Audio shortcut", 9911, []string{".wax"}},
	{"WVXFile", "Windows Media Audio/Video playlist", 9913, []string{".wvx"}},
	{"WPLFile", "Windows Media playlist", 9923, []string{".wpl"}},
	{"AUFile", "AU Format Sound", 9904, []string{".au", ".snd"}},
	{"AIFFFile", "AIFF Format Sound", 9903, []string{".aif", ".aifc", ".aiff"}},
	{"CDAFile", "CD Audio Track", 9918, []string{".cda"}},
}

// mediaTypesText is the .reg text of mediaTypes. An extension that has a class
// in PRESENT, an export of HKEY_CLASSES_ROOT, keeps it.
func mediaTypesText(present string) string {
	const root, folder = `HKEY_CLASSES_ROOT\`, `C:\Program Files\Windows Media Player\`
	values := regValues(present)
	r := xpprefix.NewReg()
	for _, t := range mediaTypes {
		for _, extension := range t.extensions {
			line, _ := lookup(values, root+extension, noneName)
			if class := strings.Trim(strings.TrimPrefix(line, "@="), `"`); class == "" {
				r.Add(`HKCR\`+extension, def, t.class)
			}
		}
		class := `HKCR\` + t.class
		if _, ok := lookup(values, root+t.class+`\shell\play\command`, noneName); ok {
			continue
		}
		r.Add(class, def, t.name)
		r.Add(class, "FriendlyTypeName", fmt.Sprintf("@%sunregmp2.exe,-%d", folder, t.title))
		r.Add(class+`\DefaultIcon`, def, folder+"wmplayer.exe,-120")
		r.Add(class+`\shell`, def, "play")
		for _, vo := range [][2]string{{"open", "/Open"}, {"play", "/Play"}} {
			r.Add(class+`\shell\`+vo[0]+`\command`, def, `"`+folder+`wmplayer.exe" `+vo[1]+` "%L"`)
		}
	}
	return r.Text()
}

func upperPrefix(line string, n int) string {
	var b strings.Builder
	for i, r := range line {
		if i >= n {
			break
		}
		b.WriteRune(unicode.ToUpper(r))
	}
	return b.String()
}

// shellNew is the New menu's items that XP's HIVECLS.INF registers (Text
// Document, Rich Text Document, Wave Sound, Shortcut, Briefcase): its
// ShellNew keys, as .reg text. The components' AddReg then changes some of
// them, as on XP.
func shellNew(assets string) string {
	text := readINF(filepath.Join(assets, "inf/hivecls.inf"))
	set := map[string]bool{}
	for _, line := range textenc.Lines(text) {
		if strings.HasPrefix(upperPrefix(line, 5), "HKCR,") && strings.Contains(strings.ToLower(line), "shellnew") {
			fields := xpreg.Fields(line)
			if len(fields) < 2 {
				panic(fmt.Errorf("IndexError: list index out of range"))
			}
			set[fields[1]] = true
		}
	}
	var keys []string
	for k := range set {
		keys = append(keys, k)
	}
	sort.Strings(keys)
	var selected []string
	for _, k := range keys {
		if strings.HasSuffix(strings.ToLower(k), "shellnew") {
			selected = append(selected, k)
		}
	}
	return xpreg.HiveEntries(text, "HKCR", selected, xpreg.Options{})
}

func lastRunes(s string, n int) string {
	r := []rune(s)
	if len(r) > n {
		r = r[len(r)-n:]
	}
	return string(r)
}

// advancedOptions is Folder Options » View » Advanced settings: the rows XP's
// shell32.dll registers itself (its REGINST's [RegAdvancedOptions]), as .reg text.
func advancedOptions(assets string) string {
	shell32 := reginst(filepath.Join(assets, "system32/shell32.dll"), "")
	return xpreg.HiveEntries(shell32, "HKLM", []string{`Software\Microsoft\Windows\CurrentVersion\Explorer\Advanced\Folder`},
		xpreg.Options{Extra: map[string]string{"_SYS_MOD_PATH": `%SystemRoot%\system32\shell32.dll`}})
}

// findRegistry is XP's file search: the Search Results folders in the
// desktop's namespace and the Find extensions, as XP's shell32.dll registers
// them (its REGINST); `w4w create` takes only its classes. Without the
// namespace entry XP's shell32 cannot open "::{Search Results}", and neither
// its search pane nor the Search Companion finds anything
// (plans/search-companion.md). The shell is 32-bit: regedit() writes the
// 32-bit view (Wow6432Node), where it reads them.
func findRegistry(assets string) string {
	shell32 := reginst(filepath.Join(assets, "system32/shell32.dll"), "")
	explorer := `Software\Microsoft\Windows\CurrentVersion\Explorer`
	return xpreg.HiveEntries(shell32, "HKLM", []string{explorer + `\Desktop\NameSpace\` + docFindFolder,
		explorer + `\Desktop\NameSpace\` + computerFindFolder, explorer + `\FindExtensions`},
		xpreg.Options{Extra: map[string]string{"_SYS_MOD_PATH": `%SystemRoot%\system32\shell32.dll`}})
}

// adminToolsRegistry is Control Panel's Administrative Tools (in the category
// Performance and Maintenance): a folder that stands for the Start menu's
// folder of that name, as XP's shell32.dll registers it (its REGINST's section
// for NT). XP's consoles are in it (plans/mmc.md).
func adminToolsRegistry(assets string) []string {
	shell32 := reginst(filepath.Join(assets, "system32/shell32.dll"), "")
	const folder = `{D20EA4E1-3957-11d2-A40B-0C5020524153}`
	options := xpreg.Options{Install: []string{"RegDllNT"}, Extra: map[string]string{"11": `%SystemRoot%\system32`}}
	return []string{xpreg.HiveEntries(shell32, "HKCR", []string{`CLSID\` + folder}, options),
		xpreg.HiveEntries(shell32, "HKLM",
			[]string{`Software\Microsoft\Windows\CurrentVersion\Explorer\ControlPanel\NameSpace\` + folder}, options)}
}

// hasSearch is whether XP's Search Companion was extracted: srchasst.inf, which
// lists its files, srchui.dll and XP's msxml3, without which its pages stay
// empty.
func hasSearch(assets string) bool {
	for _, name := range []string{"srchasst.inf", "srchui.dll", "msxml3.dll"} {
		if !files.IsFile(filepath.Join(assets, "search", name)) {
			return false
		}
	}
	return true
}

// searchRegistry gives XP Explorer XP's msxml3 (staged in syswow64) and every
// other program Wine's.
func searchRegistry() *xpprefix.Reg {
	r := xpprefix.NewReg()
	r.Add(`HKCU\Software\Wine\DllOverrides`, "msxml3", "builtin")
	r.Add(`HKCU\Software\Wine\AppDefaults\xp-explorer.exe\DllOverrides`, "msxml3", "native")
	return r
}

// installSearch is XP's Search Companion with Rover (plans/search-companion.md):
// srchasst.inf's files where it puts them (%windir%\srchasst, its chars and
// mui\LCID folders), Microsoft Agent in %windir%\msagent as XP's setup lays it
// out, and their registration as XP's setup does it (SYSSETUP.INF): srchui's
// DllInstall, which turns the Search Companion on for the user, Agent's server
// and its DLLs.
func installSearch(assets, prefix, wine string) {
	source := filepath.Join(assets, "search")
	windows := filepath.Join(prefix, "drive_c/windows")
	inf, err := xpcomponents.Read(filepath.Join(source, "srchasst.inf"))
	must(err)
	for _, c := range inf.Copies("DefaultInstall") {
		from := filepath.Join(source, c.Source)
		if c.Directory != windowsDirID || !files.IsFile(from) {
			fmt.Printf("* Left out: %s of the Search Companion\n", c.Source)
			continue
		}
		folder := filepath.Join(windows, filepath.FromSlash(strings.ReplaceAll(c.Subfolder, `\`, "/")))
		must(os.MkdirAll(folder, 0o777))
		files.Copy(from, filepath.Join(folder, c.Target))
	}
	e := env(prefix, "WINEDLLOVERRIDES=mscoree,mshtml=")
	regsvr32 := `C:\windows\syswow64\regsvr32.exe`
	agent := filepath.Join(assets, "agent")
	if files.IsFile(filepath.Join(agent, "agentsvr.exe")) {
		msagent := filepath.Join(windows, "msagent")
		for _, folder := range []string{"intl", "chars"} {
			must(os.MkdirAll(filepath.Join(msagent, folder), 0o777))
		}
		for _, path := range files.List(agent) {
			name := filepath.Base(path)
			target := filepath.Join(msagent, name)
			// The language resources (agt0409.dll) go to msagent\intl.
			if agentLanguage.MatchString(name) {
				target = filepath.Join(msagent, "intl", name)
			}
			files.Copy(path, target)
		}
		xputil.Run(e, true, 0, wine, `C:\windows\msagent\agentsvr.exe`, "/regserver")
		var dlls []string
		for _, dll := range agentRegister {
			dlls = append(dlls, `C:\windows\msagent\`+dll)
		}
		xputil.RegisterDLLs(e, wine, func(dll string, code int) {
			panic(fmt.Errorf("%s did not register (regsvr32 returned %d)", dll, code))
		}, dlls...)
	} else {
		fmt.Println("* Left out: Microsoft Agent (Rover), which was not extracted")
	}
	xputil.Run(e, true, 0, wine, regsvr32, "/s", "/n", "/i", `C:\windows\srchasst\srchui.dll`)
}

// videoClip gives Video Clip (AVIFile, .avi) Play and Open with PLAYER, Windows
// Media Player, as it does itself on XP.
func videoClip(player string) string {
	avi := xpprefix.NewReg()
	avi.Add(`HKCR\AVIFile\DefaultIcon`, def, `%ProgramFiles%\Windows Media Player\wmplayer.exe,-120`, "REG_EXPAND_SZ")
	avi.Add(`HKCR\AVIFile\shell`, def, "play")
	for _, vo := range [][2]string{{"open", "/Open"}, {"play", "/Play"}} {
		avi.Add(`HKCR\AVIFile\shell\`+vo[0]+`\command`, def, player+" "+vo[1]+` "%1"`, "REG_EXPAND_SZ")
	}
	return avi.Text()
}

// installComponents is XP's accessories and games, and the New menu (xp_components).
func installComponents(assets, prefix, wine string) {
	e := env(prefix)
	var texts, dlls []string // xpcomponents.Install's, which come in this order
	if hivecls := filepath.Join(assets, "inf/hivecls.inf"); files.IsFile(hivecls) {
		texts = append(texts, shellNew(assets), xpreg.HiveEntries(readINF(hivecls), "HKCR", xpcomponents.Classes, xpreg.Options{}))
	}
	player := `"%ProgramFiles%\Windows Media Player\wmplayer.exe"`
	links := func(text string) error {
		// Last: the components' own class of .avi has Media Player 5.1's icon.
		regedits(wine, prefix, append(texts, videoClip(player))...)
		xputil.RegisterDLLs(e, wine, nil, dlls...)
		linkEnv := winerun.Env(e, "WINEDLLOVERRIDES=winemenubuilder.exe=d")
		out, errOut, status := xputil.Capture(linkEnv, 120*time.Second, &text, false, wine,
			filepath.Join(prefix, "drive_c/xp/bin/linux-links.exe"))
		var failed []string
		for _, line := range textenc.Lines(out) {
			if !strings.HasPrefix(line, "ok ") {
				failed = append(failed, line)
			}
		}
		if status != 0 || failed != nil {
			what := fmt.Sprintf("%q", failed)
			if failed == nil {
				what = lastRunes(errOut, 500)
			}
			fmt.Printf("* Start menu items failed: %s\n", what)
		}
		return nil
	}
	register := func(path string) error {
		dlls = append(dlls, path)
		return nil
	}
	// XP's Wave Sound class (SoundRec, for .wav) has only Record; on XP, Windows
	// Media Player's unregmp2.exe adds Play and Open in code. The same verbs as
	// xp-explorer's install_wmp gives the other media types.
	xpExplorer()
	verbs := xpprefix.NewReg()
	verbs.Add(`HKCR\SoundRec\shell`, def, "play")
	for _, vo := range [][2]string{{"open", "/Open"}, {"play", "/Play"}} {
		verbs.Add(`HKCR\SoundRec\shell\`+vo[0]+`\command`, def, player+" "+vo[1]+` "%1"`, "REG_EXPAND_SZ")
	}
	// The same for MIDI Sequence (MIDFile, .mid and .rmi), but with Media Player
	// 5.1's command (HIVECLS.INF's for MPlayer): Windows Media Player 9 does
	// not start here (BUGS.md), and Media Player 5.1 plays MIDI through the
	// synth (lunaticsynth.dll) and closes at the end.
	verbs.Add(`HKCR\MIDFile\shell`, def, "play")
	verbs.Add(`HKCR\MIDFile\shell\play`, def, "&Play")
	verbs.Add(`HKCR\MIDFile\shell\play\command`, def, `mplay32.exe /play /close "%L"`)
	verbs.Add(`HKCR\MIDFile\shell\open`, def, "&Open")
	verbs.Add(`HKCR\MIDFile\shell\open\command`, def, `mplay32.exe "%L"`)
	texts = append(texts, verbs.Text())
	copies, items, err := xpcomponents.Install(assets, prefix, user(prefix),
		func(text string) error { texts = append(texts, text); return nil }, links, register)
	must(err)
	n := 0
	for _, i := range items {
		if i.File != "" {
			n++
		}
	}
	fmt.Printf("* %d files, %d Start menu items\n", len(copies), n)
	// XP's shell keeps the New menu's list here and would not show the new items.
	regedit(wine, prefix, "Windows Registry Editor Version 5.00\r\n\r\n[-HKEY_CURRENT_USER\\Software\\Microsoft"+
		"\\Windows\\CurrentVersion\\Explorer\\Discardable\\PostSetup\\ShellNew]\r\n\r\n")
}

// Outlook Express and the Address Book (plans/outlook.md): Outlook XP does not start
// without them. xpcomponents.Install copies and links them; here are their registry
// and what Outlook needs of XP's HTML engine.
const (
	mailFolder = `C:\Program Files (x86)\Outlook Express`
	mailCommon = `C:\Program Files (x86)\Common Files\System`
)

var (
	// What MSOE50.INF and WAB50.INF have XP's setup register.
	mailRegister = []string{`C:\windows\system32\inetcomm.dll`, `C:\windows\system32\msoeacct.dll`,
		`C:\windows\system32\msident.dll`, mailCommon + `\directdb.dll`, mailCommon + `\wab32.dll`,
		mailFolder + `\oeimport.dll`, mailFolder + `\oemiglib.dll`, mailFolder + `\msoe.dll`,
		mailFolder + `\wabimp.dll`, mailFolder + `\wabfind.dll`}
	// Those that Wine has too, most of their functions as stubs.
	mailOverrides = []string{"inetcomm", "msident"}
	// XP's engine for their HTML messages, which is off for other programs. Not all of
	// xpprefix.IENative: with XP's wininet Outlook's OUTLCM.DLL does not load.
	mailEngine = []string{"mshtml", "mshtmled", "msls31", "jscript", "vbscript", "imgutil", "pngfilt", "iepeers",
		"msrating", "shdocvw", "shdoclc"}
	// Outlook Express's menu bar is XP's shell32's, its start page uses the picture filters.
	mailShell = []string{"shell32", "shlwapi", "comctl32", "browseui", "linkinfo", "dxtrans", "dxtmsft"}
	// What Outlook Express offers first as stationery (Machine.Add.Reg).
	mailStationery = []string{"Clear Day", "Nature", "Maize", "Sunflower", "Citrus Punch", "Blank", "Leaves"}
)

// hasMail is whether Outlook Express was extracted.
func hasMail(assets string) bool {
	for _, name := range []string{xpcomponents.OutlookExpress, "msimn.exe", "inetcomm.dll", "msoeacct.dll", "msident.dll", "wab32.dll"} {
		if !files.IsFile(filepath.Join(assets, "accessories", name)) {
			return false
		}
	}
	return true
}

// mailRegistry is what the INFs' AddReg says, without the setup programs that it runs at a
// logon, in the 32-bit view. VERSION is Outlook Express's, as MSOE50.INF has it.
func mailRegistry(version string) *xpprefix.Reg {
	r := xpprefix.NewReg()
	for _, dll := range mailOverrides {
		r.Add(`HKCU\Software\Wine\DllOverrides`, dll, "native,builtin")
	}
	for _, program := range []string{"outlook.exe", "msimn.exe"} {
		for _, dll := range mailEngine {
			r.Add(`HKCU\Software\Wine\AppDefaults\`+program+`\DllOverrides`, dll, "native,builtin")
		}
	}
	for _, dll := range mailShell {
		r.Add(`HKCU\Software\Wine\AppDefaults\msimn.exe\DllOverrides`, dll, "native,builtin")
	}
	// Office's own, beside its programs: with Wine's the Rules Wizard crashes.
	r.Add(`HKCU\Software\Wine\AppDefaults\outlook.exe\DllOverrides`, "riched20", "native,builtin")
	// XP's HTML engine registers its type with its setup, which nothing here runs. Without it the
	// browser in Outlook Today hands outlook:today to the shell, which starts Outlook, and so on:
	// a new window every tenth of a second.
	html := `HKCR\MIME\Database\Content Type\text/html`
	r.Add(html, "CLSID", "{25336920-03F9-11cf-8FD0-00AA00686F13}")
	r.Add(html, "Extension", ".htm")
	r.Add(html, "Encoding", "08000000", "REG_BINARY")
	const microsoft = `HKLM\Software\Wow6432Node\Microsoft`
	// Outlook looks here for Outlook Express at every start.
	component := microsoft + `\Active Setup\Installed Components\{44BBA840-CC51-11CF-AAFA-00AA00B6015C}`
	r.Add(component, def, "Microsoft Outlook Express 6")
	r.Add(component, "ComponentID", "MailNews")
	r.Add(component, "IsInstalled", "1", "REG_DWORD")
	r.Add(component, "Version", version)
	r.Add(microsoft+`\Outlook Express`, "MediaVer", version)
	r.Add(microsoft+`\Outlook Express`, "InstallRoot", mailFolder)
	r.Add(microsoft+`\Outlook Express\Inetcomm`, "DllPath", `C:\windows\system32\inetcomm.dll`)
	stationery := `C:\Program Files (x86)\Common Files\Microsoft Shared\Stationery`
	r.Add(microsoft+`\Shared Tools\Stationery`, "Stationery Folder", stationery)
	r.Add(microsoft+`\Shared Tools\Stationery`, "Backgrounds Folder", stationery)
	required := microsoft + `\Outlook Express\5.0\Required Settings`
	r.Add(required, "VerStamp", "03000000", "REG_BINARY")
	r.Add(required, "SpellDontIgnoreDBCS", "01000000", "REG_BINARY")
	r.Add(required+`\Mail`, "Welcome Message", "01000000", "REG_BINARY")
	r.Add(required+`\Mail`, "Accounts Checked", "00000000", "REG_BINARY")
	r.Add(required+`\News`, "Accounts Checked", "00000000", "REG_BINARY")
	// What a new user of Outlook Express starts with; the first is XP's, the others are ours.
	// Its start page stays white here, so it opens the Inbox (Tools, Options, General). Mail
	// links go to Linux's mail program, so it does not ask to be the default one. And its window
	// starts far enough up for the account wizard, placed from it, to fit into 600 lines.
	defaults := microsoft + `\Outlook Express\5.0\Default Settings`
	for i, name := range mailStationery {
		r.Add(defaults+`\Recent Stationery List`, fmt.Sprintf("File%d", i), name+".htm")
	}
	r.Add(defaults, "Launch Inbox", "1", "REG_DWORD")
	r.Add(defaults+`\Mail`, "No Check Default", "1", "REG_DWORD")
	// A WINDOWPLACEMENT: normal, (40,20)-(808,408).
	r.Add(defaults, "BrowserPos", "2c0000000000000001000000"+strings.Repeat("ff", 16)+"28000000140000002803000098010000", "REG_BINARY")
	r.Add(microsoft+`\WAB\DLLPath`, def, mailCommon+`\wab32.dll`)
	// wab32.dll does not register without its program's; both are for Start, Run too.
	for _, program := range []string{"wab.exe", "msimn.exe"} {
		for _, view := range []string{microsoft, `HKLM\Software\Microsoft`} {
			r.Add(view+`\Windows\CurrentVersion\App Paths\`+program, def, mailFolder+`\`+program)
			r.Add(view+`\Windows\CurrentVersion\App Paths\`+program, "Path", mailFolder)
		}
	}
	return r
}

var editorPreference = regexp.MustCompile(`(?m)^\[Software\\\\Microsoft\\\\Office\\\\10\.0\\\\Outlook\\\\Options\\\\Mail\][^\[]*?^"EditorPreference"=`)

// outlookEditor has Outlook XP write mail in its own editor (HTML), not in Word, which it starts
// but cannot reach (plans/outlook.md). USERREG is the text of user.reg: a choice made in
// Outlook's options stays ("" then).
func outlookEditor(userReg string) string {
	if editorPreference.MatchString(userReg) {
		return ""
	}
	r := xpprefix.NewReg()
	r.Add(`HKCU\Software\Microsoft\Office\10.0\Outlook\Options\Mail`, "EditorPreference", "131072", "REG_DWORD")
	return r.Text()
}

// installMail registers Outlook Express and the Address Book, whose files are in place.
func installMail(assets, prefix, wine string) {
	inf, err := xpcomponents.Read(filepath.Join(assets, "accessories", xpcomponents.OutlookExpress))
	must(err)
	userReg, err := xputil.ReadTextReplace(filepath.Join(prefix, "user.reg"))
	must(err)
	// XP's common controls 6 beside the programs, as for iexplore.exe (Wine patch 0022): with
	// Wine's, Outlook Express's toolbar stays empty in the Inbox.
	if controls := filepath.Join(prefix, "drive_c/xp/comctl32.dll"); files.IsFile(controls) {
		files.Copy(controls, filepath.Join(winerun.ProgramFiles(prefix)[0], "Outlook Express/comctl32.dll"))
	}
	texts := []string{mailRegistry(inf.Strings["version_oe"]).Text()}
	if editor := outlookEditor(userReg); editor != "" {
		texts = append(texts, editor)
	}
	regedits(wine, prefix, texts...)
	xputil.RegisterDLLs(env(prefix), wine, notRegistered, mailRegister...)
}

// user is the user's profile folder name in the prefix.
func user(prefix string) string {
	entries, err := os.ReadDir(filepath.Join(prefix, "drive_c/users"))
	must(err)
	var names []string
	for _, e := range entries {
		p := filepath.Join(prefix, "drive_c/users", e.Name())
		if files.IsDir(p) && !files.IsSymlink(p) && !slices.Contains([]string{"public", "default"}, strings.ToLower(e.Name())) {
			names = append(names, e.Name())
		}
	}
	if u, ok := os.LookupEnv("USER"); ok && slices.Contains(names, u) {
		return u
	}
	if names != nil {
		return names[0]
	}
	return "Public"
}

// removals are the keys of earlier versions that are in the way (Reg only adds).
func removals() string {
	var b strings.Builder
	for _, key := range oldVerbs {
		b.WriteString(`[-HKEY_CLASSES_ROOT\` + key + "\\shell\\linuxterminal]\r\n\r\n")
	}
	// XP's Compatibility tab, and the name our tab had beside it.
	for _, item := range []string{"exefile", "lnkfile"} {
		for _, name := range []string{"ShimLayer Property Page", "ShimLayer Property Page, LunaticOS"} {
			b.WriteString(`[-HKEY_CLASSES_ROOT\` + item + `\shellex\PropertySheetHandlers\` + name + "]\r\n\r\n")
		}
	}
	b.WriteString(`[-HKEY_CLASSES_ROOT\CLSID\` + compatibilityPage + "]\r\n\r\n")
	return "Windows Registry Editor Version 5.00\r\n\r\n" + b.String()
}

// keyboardLayouts is XP's keyboard layouts (HKLM's Keyboard Layouts), as
// XP's setup registers them: HIVESYS.INF's US layouts and INTL.INF's
// language groups. Input methods (IME) are left out: they need their own
// files.
func keyboardLayouts(assets string) []string {
	dir := filepath.Join(assets, "intl")
	texts := []string{xpreg.HiveEntries(readINF(filepath.Join(dir, "hivesys.inf")), "HKLM", []string{layoutsKey}, xpreg.Options{})}
	raw, err := os.ReadFile(filepath.Join(dir, "intl.inf"))
	must(err)
	var text string
	if bytes.HasPrefix(raw, []byte{0xff, 0xfe}) || bytes.HasPrefix(raw, []byte{0xfe, 0xff}) {
		text = textenc.UTF16(raw)
	} else {
		text = textenc.Latin1(raw)
	}
	// Its strings and the sections that add the layouts of each language
	// group, named [AddReg] for xpreg (not the ones that remove them).
	var lines []string
	section, inSection := "", false
	for _, line := range textenc.Lines(text) {
		if strings.HasPrefix(strings.TrimSpace(line), "[") {
			section, inSection = strings.ToLower(strings.Trim(strings.TrimSpace(line), "[]")), true
			if section == "strings" || strings.HasPrefix(section, "kbd.lgreg.install.") {
				if section == "strings" {
					lines = append(lines, "[Strings]")
				} else {
					lines = append(lines, "[AddReg]")
				}
			}
		} else if inSection && (section == "strings" || strings.HasPrefix(section, "kbd.lgreg.install.")) {
			lines = append(lines, line)
		}
	}
	texts = append(texts, xpreg.HiveEntries(strings.Join(lines, "\n"), "HKLM", []string{layoutsKey}, xpreg.Options{}))
	return texts
}

// regedit is regedit(wine, prefix, text, programs).
func regedit(wine, prefix, text string, programs ...string) {
	xputil.Regedit(wine, env(prefix), "extras.reg", programs, text)
}

// wineDefaults is what stays Wine's of the settings that XPDefaults replaces.
func wineDefaults() *xpprefix.Reg {
	r := xpprefix.NewReg()
	// Objects embedded in documents (Package): Wine's packager.dll serves them,
	// through the class that XP's shell32 takes out as it registers itself.
	class := `HKCR\CLSID\{0003000C-0000-0000-C000-000000000046}`
	r.Add(class+`\TreatAs`, def, "{F20DA720-C02F-11CE-927B-0800095AE340}")
	r.AddKey(class + `\NotInsertable`)
	// No sound at each folder that Explorer opens.
	r.Add(`HKCU\AppEvents\Schemes\Apps\Explorer\Navigating\.Current`, def, "")
	return r
}

// regedits is regedit with several texts, in one file.
func regedits(wine, prefix string, texts ...string) {
	xputil.Regedit(wine, env(prefix), "extras.reg", nil, texts...)
}

var mapID = regexp.MustCompile(`Time Zones\\([^"]+)","MapID",0x00000002,"([^"]*)"`)

// timeZones is XP's Date and Time Properties with Wine's time zones: their
// names in the prefix's language and XP's MapID (the world map's regions
// of a zone), from the user's HIVESFT.INF (prefix/tz-names.c).
func timeZones(assets, prefix, wine, language string) {
	helper := filepath.Join(bridge(), "tz-names.exe")
	hivesft := filepath.Join(assets, "inf/hivesft.inf")
	if !files.IsFile(helper) {
		fmt.Println("* Left out: time zone names, tz-names.exe is not built (bridge-wm/build.sh)")
		return
	}
	if files.IsFile(hivesft) {
		key := `HKEY_LOCAL_MACHINE\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Time Zones`
		var b strings.Builder
		b.WriteString("Windows Registry Editor Version 5.00\n\n")
		for _, m := range mapID.FindAllStringSubmatch(readINF(hivesft), -1) {
			b.WriteString("[" + key + `\` + m[1] + "]\n\"MapID\"=\"" + m[2] + "\"\n\n")
		}
		// Both registry views (C:\windows\regedit.exe is the 64-bit one).
		regedit(wine, prefix, b.String(), `C:\windows\syswow64\regedit.exe`, `C:\windows\regedit.exe`)
	}
	locale, ok := locales[language]
	if !ok {
		locale = "en_US.UTF-8"
	}
	xputil.Run(env(prefix, "LANG="+locale, "LC_ALL="+locale), false, 0, wine, helper)
}

var powerCfg = regexp.MustCompile(`(?m)^\[Control Panel\\\\PowerCfg\]`)

// powerSchemes is Power Options' schemes as XP sets them up, from the
// user's HIVEDEF.INF and HIVESFT.INF: Wine has none. A prefix that has them
// already keeps the user's choices.
func powerSchemes(assets, prefix, wine string) {
	hivedef, hivesft := filepath.Join(assets, "inf/hivedef.inf"), filepath.Join(assets, "inf/hivesft.inf")
	if !(files.IsFile(hivedef) && files.IsFile(hivesft)) {
		return
	}
	userReg, err := xputil.ReadTextReplace(filepath.Join(prefix, "user.reg"))
	must(err)
	if powerCfg.MatchString(userReg) {
		return
	}
	user := xpreg.HiveEntries(readINF(hivedef), "HKCU", []string{`Control Panel\PowerCfg`}, xpreg.Options{})
	machine := xpreg.HiveEntries(readINF(hivesft), "HKLM",
		[]string{`SOFTWARE\Microsoft\Windows\CurrentVersion\Controls Folder\PowerCfg`}, xpreg.Options{})
	regedit(wine, prefix, user)
	// The machine's part where the 32-bit Power Options reads it.
	regedit(wine, prefix, machine)
}

var notepadFont = regexp.MustCompile(`(?ms)^\[Software\\\\Microsoft\\\\Notepad\][^\[]*?^"lfFaceName"="([^"]*)"`)

// notepadDefaults is Notepad's font as XP sets it up, from the user's
// HIVEDEF.INF (FixedSys, 9 points); Wine's own default is System. A font
// the user chose stays.
func notepadDefaults(assets, prefix, wine string) {
	hivedef := filepath.Join(assets, "inf/hivedef.inf")
	if !files.IsFile(hivedef) {
		return
	}
	userReg, err := xputil.ReadTextReplace(filepath.Join(prefix, "user.reg"))
	must(err)
	if m := notepadFont.FindStringSubmatch(userReg); m != nil && m[1] != "System" {
		return
	}
	regedit(wine, prefix, xpreg.HiveEntries(readINF(hivedef), "HKCU", []string{`Software\Microsoft\Notepad`}, xpreg.Options{}))
}

// zoneNamesText is zone_names: the security zones' names and descriptions
// as XP's urlmon.dll registers them; Wine's are English.
func zoneNamesRegistry(assets, prefix, wine, language string) {
	urlmon := filepath.Join(assets, "ie/urlmon.dll")
	if !files.IsFile(urlmon) {
		return
	}
	encoding := "cp1252"
	if language == "ja" {
		encoding = "cp932"
	}
	strs := map[string]string{}
	for _, line := range textenc.Lines(reginst(urlmon, encoding)) {
		key, value, sep := strings.Cut(line, "=")
		if sep {
			strs[strings.ToLower(strings.TrimSpace(key))] = strings.Trim(strings.TrimSpace(value), `"`)
		}
	}
	zones := `Software\Microsoft\Windows\CurrentVersion\Internet Settings\Zones`
	lines := []string{"Windows Registry Editor Version 5.00", ""}
	for zone, name := range zoneNames {
		var values []string
		for _, vk := range [][2]string{{"DisplayName", "name_" + name}, {"Description", "desc_" + name}} {
			if s := strs[vk[1]]; s != "" {
				values = append(values, `"`+vk[0]+`"="`+s+`"`)
			}
		}
		if values != nil {
			for _, r := range []string{"HKEY_CURRENT_USER", "HKEY_LOCAL_MACHINE"} {
				lines = append(lines, fmt.Sprintf(`[%s\%s\%d]`, r, zones, zone))
				lines = append(lines, values...)
				lines = append(lines, "")
			}
		}
	}
	// Both registry views (C:\windows\regedit.exe is the 64-bit one).
	regedit(wine, prefix, strings.Join(lines, "\r\n")+"\r\n", `C:\windows\syswow64\regedit.exe`, `C:\windows\regedit.exe`)
}

// screenSaverMapping: Display Properties writes the chosen screen saver to
// system.ini's [boot] and reads it from the registry: Windows keeps that
// entry in the registry (IniFileMapping), which Wine follows once it is
// set up.
func screenSaverMapping(wine, prefix string) {
	e := env(prefix, "WINEDLLOVERRIDES=mscoree,mshtml=")
	// Wine reads the mapping from the 64-bit view only.
	xputil.Run(e, true, 0, wine, "reg", "add",
		`HKLM\Software\Microsoft\Windows NT\CurrentVersion\IniFileMapping\system.ini\boot`,
		"/v", "SCRNSAVE.EXE", "/d", `USR:Control Panel\Desktop`, "/f", "/reg:64")
}

func stop(wine, prefix string) {
	e := winerun.Env(nil, "WINEPREFIX="+prefix)
	server := filepath.Join(filepath.Dir(xputil.Which(wine)), "wineserver")
	xputil.Run(e, false, 30*time.Second, server, "-k")
	xputil.Run(e, false, 120*time.Second, server, "-w")
}

func copyFiles(assets, prefix string) {
	xp := filepath.Join(prefix, "drive_c/xp")
	must(os.MkdirAll(filepath.Join(xp, "bin"), 0o777))
	for _, helper := range helpers {
		files.Clone(filepath.Join(bridge(), helper), filepath.Join(xp, "bin", helper))
	}
	for _, old := range oldHelpers {
		files.Remove(filepath.Join(xp, "bin", old))
	}
	files.CopyTree(help(), filepath.Join(xp, "help"))
	files.Copy(filepath.Join(root(), "resources/help.ico"), filepath.Join(xp, "help/help.ico"))
	if files.IsDir(filepath.Join(assets, "tray")) {
		files.CopyTree(filepath.Join(assets, "tray"), filepath.Join(xp, "tray"))
	}
	native := filepath.Join(xp, "native")
	paths := concat([]string{filepath.Join(assets, "system32/duser.dll")}, files.Glob(filepath.Join(assets, "cpl"), "*"),
		files.Glob(filepath.Join(assets, "shell"), "*"))
	if hasSearch(assets) {
		for _, name := range searchNative {
			paths = append(paths, filepath.Join(assets, "search", name))
		}
	}
	for _, path := range paths {
		if files.IsFile(path) {
			files.Copy(path, filepath.Join(native, filepath.Base(path)))
		}
	}
	system := winerun.System(prefix)
	// An extraction of versions 70 and 71 still has XP's Compatibility tab.
	for _, dir := range []string{native, system} {
		files.Remove(filepath.Join(dir, compatibility))
	}
	// XP's screen savers where the Screen Saver tab looks for them: the 32-bit
	// system directory (syswow64), with logon.scr ("Windows XP") from the cpl group.
	for _, path := range concat([]string{filepath.Join(assets, "cpl/logon.scr")}, files.Glob(filepath.Join(assets, "screensavers"), "*.scr")) {
		if files.IsFile(path) && files.IsDir(system) {
			files.Copy(path, filepath.Join(system, filepath.Base(path)))
		}
	}
	// XP's Windows Classic theme for Display Properties. A prefix has both
	// Wine's windows/resources/themes and win4wine's Resources/Themes; on
	// Linux they are two folders, and Display Properties lists one of them.
	windows := filepath.Join(prefix, "drive_c/windows")
	for _, name := range []string{"Resources/Themes", "resources/themes"} {
		if files.IsDir(filepath.Join(assets, "themes")) && files.IsDir(filepath.Join(windows, name)) {
			files.CopyTree(filepath.Join(assets, "themes"), filepath.Join(windows, name))
		}
	}
	copyIf := func(source, target string) {
		files.Copy(source, target)
	}
	for _, name := range com {
		if files.IsFile(filepath.Join(assets, "com", name)) {
			copyIf(filepath.Join(assets, "com", name), filepath.Join(native, name))
		}
	}
	if files.IsFile(filepath.Join(assets, "network/netplwiz.dll")) {
		for _, name := range network {
			copyIf(filepath.Join(assets, "network", name), filepath.Join(native, name))
		}
	}
	if files.IsFile(filepath.Join(assets, "network", sharing)) {
		copyIf(filepath.Join(assets, "network", sharing), filepath.Join(native, sharing))
	}
	if hasPrint(assets) {
		for _, name := range printDLLs {
			copyIf(filepath.Join(assets, "print", name), filepath.Join(native, name))
		}
	}
	if files.IsFile(filepath.Join(assets, "tray", sp2Strings)) {
		copyIf(filepath.Join(assets, "tray", sp2Strings), filepath.Join(native, sp2Strings))
	}
	for _, name := range settings {
		// Power Options and its battery meter come with the tray (stobject.dll).
		for _, group := range []string{"settings", "tray"} {
			if files.IsFile(filepath.Join(assets, group, name)) {
				copyIf(filepath.Join(assets, group, name), filepath.Join(native, name))
				break
			}
		}
	}
	writeInfs(windows)
	for _, name := range deviceInfs {
		if files.IsFile(filepath.Join(assets, "settings", name)) {
			must(os.MkdirAll(filepath.Join(windows, "inf/win4wine"), 0o777))
			copyIf(filepath.Join(assets, "settings", name), filepath.Join(windows, "inf/win4wine", name))
		}
	}
	// XP's setupapi.dll, for the device classes' icons only (registry()).
	if files.IsFile(filepath.Join(assets, "settings/setupapi.dll")) {
		must(os.MkdirAll(filepath.Join(filepath.Dir(windows), "xp/res"), 0o777))
		copyIf(filepath.Join(assets, "settings/setupapi.dll"), filepath.Join(filepath.Dir(windows), "xp/res/setupapi.dll"))
	}
	if files.IsFile(filepath.Join(assets, "intl/input.dll")) {
		for _, name := range intl {
			copyIf(filepath.Join(assets, "intl", name), filepath.Join(native, name))
		}
		mkdirExistOK(filepath.Join(windows, "inf"))
		copyIf(filepath.Join(assets, "intl/intl.inf"), filepath.Join(windows, "inf/intl.inf"))
	}
	if hasData(assets) {
		files.CopyTree(filepath.Join(assets, "data"), filepath.Join(xp, "data"))
	}
	if hasDirectPlay(assets) {
		for _, name := range directPlay {
			copyIf(filepath.Join(assets, "directplay", name), filepath.Join(native, name))
		}
	}
	if hasConsole(assets) {
		must(os.MkdirAll(filepath.Join(xp, "mmc"), 0o777))
		for _, name := range consoleFiles {
			copyIf(filepath.Join(assets, "mmc", name), filepath.Join(xp, "mmc", name))
		}
		for _, c := range consoles {
			copyIf(filepath.Join(assets, "mmc", c.dll), filepath.Join(xp, "mmc", c.dll))
		}
		for _, name := range []string{"aclui.dll", "shrpubw.exe", "certcli.dll"} {
			copyIf(filepath.Join(assets, "mmc", name), filepath.Join(xp, "mmc", name))
		}
		// The wizard's starter (helpers/beside.c), also where MMC looks: it
		// turns the redirection to syswow64 off.
		copyIf(filepath.Join(bridge(), "shrpubw.exe"), filepath.Join(prefix, "drive_c/windows/system32/shrpubw.exe"))
		copyIf(filepath.Join(assets, "system32/duser.dll"), filepath.Join(xp, "mmc/duser.dll"))
	}
	// For its icon: Control Panel's link asks for "telephon.cpl,0" without a path, which
	// finds it beside Explorer, and our stand-in shows the same. What runs is the stand-in
	// in the system directory; XP's ends at once here (plans/control-panel.md, task 3).
	if icon := filepath.Join(assets, "cpl/telephon.cpl"); files.IsFile(icon) {
		copyIf(icon, filepath.Join(xp, "telephon.cpl"))
	}
	must(os.MkdirAll(filepath.Join(prefix, helpCenter), 0o777)) // Stage puts it there
	for _, name := range []string{"wscui.cpl", "wuaucpl.cpl"} {
		if file := filepath.Join(assets, "security", name); files.IsFile(file) {
			must(os.MkdirAll(filepath.Join(xp, "wsc"), 0o777))
			copyIf(file, filepath.Join(xp, "wsc", name))
		}
	}
	if hasTasks(assets) {
		copyIf(filepath.Join(assets, "tasks/mstask.dll"), filepath.Join(xp, "mstask.dll"))
	}
	if hasCamera(assets) {
		files.CopyTree(filepath.Join(assets, "camera"), filepath.Join(xp, "camera"))
	}
	// Nothing runs them here; programs only look at their version before they scan
	for _, name := range []string{"twunk_16.exe", "twunk_32.exe"} {
		if file := filepath.Join(assets, "scan", name); files.IsFile(file) {
			copyIf(file, filepath.Join(prefix, "drive_c/windows", name))
		}
	}
	if hasBackup(assets) {
		must(os.MkdirAll(filepath.Join(xp, "backup"), 0o777))
		for _, name := range []string{"ntbackup.exe", "ntmsapi.dll", "ntbackup.hlp"} {
			copyIf(filepath.Join(assets, "backup", name), filepath.Join(xp, "backup", name))
		}
		copyIf(filepath.Join(assets, "mmc/mfc42u.dll"), filepath.Join(xp, "backup/mfc42u.dll"))
		copyIf(filepath.Join(xp, "comctl32.dll"), filepath.Join(xp, "backup/comctl32.dll"))
		copyIf(filepath.Join(assets, "tasks/mstask.dll"), filepath.Join(xp, "backup/mstask.dll"))
		copyIf(filepath.Join(bridge(), "ntbackup.exe"), filepath.Join(prefix, "drive_c/windows/system32/ntbackup.exe"))
	}
	stageHelp(filepath.Join(assets, "help"), filepath.Join(prefix, "drive_c"))
	// Ours, so that XP Explorer's stage() keeps the common controls 6 assembly
	// in winsxs and puts XP's comctl32 beside rundll32 (Wine patch 0149).
	must(xputil.WriteText(filepath.Join(prefix, ".patched-wine"), "1\n"))
}

// stageHelp puts the help files of FOLDER (`w4w extract`'s help group), if it is
// there, into windows\help of the drive ROOT, where Wine's winhlp32 looks for
// them: "What's This?" in the dialogs. A file that is there already in another
// case keeps its name (the accessories bring some).
func stageHelp(folder, root string) {
	target := files.Find(root, "windows/help")
	for _, file := range files.Glob(folder, "*") {
		must(os.MkdirAll(target, 0o777))
		files.Copy(file, files.Find(target, filepath.Base(file)))
	}
}

func mkdirExistOK(path string) {
	if err := os.Mkdir(path, 0o777); err != nil && !files.IsDir(path) {
		panic(err)
	}
}

// Display Properties' DPI setting (Settings, Advanced) lists the sizes of
// C:\windows\inf\font.inf's [Font Sizes] and installs its section
// Font.CP<OEM code page>.<DPI>, with the source disks of its LayoutFile.
// Ours have neither files nor disks: Wine chooses its system fonts by the DPI
// itself. Display Properties keeps the DPI where XP does (HKLM's hardware
// profile, Wine's fallback); the section drops the user's own value, which
// Wine and session/dpi.c would read first.
var (
	fontSizes = []int{96, 120}
	codePages = []int{437, 720, 737, 775, 850, 852, 855, 857, 860, 861, 862, 863, 864, 865, 866, 869, 874, 932, 936, 949,
		950, 1250, 1251, 1252, 1253, 1254, 1255, 1256, 1257, 1258}
)

func fontInf() string {
	lines := []string{"[Version]", `Signature="$Windows NT$"`, "LayoutFile=layout.inf", "",
		"[Font Sizes]", "Normal=96", "Large=120", "",
		"[UserDPI]", `HKCU,"Control Panel\Desktop","LogPixels"`, ""}
	for _, cp := range codePages {
		for _, dpi := range fontSizes {
			lines = append(lines, fmt.Sprintf("[Font.CP%d.%d]", cp, dpi), "DelReg=UserDPI", "")
		}
	}
	return strings.Join(lines, "\r\n")
}

const layoutInf = "[Version]\r\nSignature=\"$Windows NT$\"\r\n\r\n[SourceDisksNames]\r\n1=win4wine\r\n"

func writeInfs(windows string) {
	inf := filepath.Join(windows, "inf")
	mkdirExistOK(inf)
	must(os.WriteFile(filepath.Join(inf, "font.inf"), []byte(fontInf()), 0o666))
	must(os.WriteFile(filepath.Join(inf, "layout.inf"), []byte(layoutInf), 0o666))
}

// themes is Display Properties' Windows XP and Windows Classic themes.
func themes(assets, prefix, wine string) {
	e := env(prefix, "WINEDLLOVERRIDES=themeui=n")
	// The Windows XP theme's Bliss.bmp: `w4w stage`'s StageMedia, at each start.
	// themeui's own registration: Theme.Manager, the visual style folders,
	// .theme and .msstyles files.
	xputil.Run(e, false, 0, wine, `C:\windows\syswow64\regsvr32.exe`, "/s", `C:\windows\system32\themeui.dll`)
	// The Windows Classic style's color schemes and the themes' visual style
	// settings, which XP's themeui writes at first logon and Wine's does not:
	// made from the user's HIVEDEF.INF and themeui.dll (`w4w xp-schemes`).
	hivedef, themeui := filepath.Join(assets, "inf/hivedef.inf"), filepath.Join(assets, "cpl/themeui.dll")
	if files.IsFile(hivedef) && files.IsFile(themeui) {
		text, err := xpschemes.Registry(readINF(hivedef), themeui)
		must(err)
		regedit(wine, prefix, text)
	}
}

// Stage puts XP's files back in syswow64 after Wine updates the prefix:
// XP Explorer's, the COM proxies over Wine's, the Regional and Language
// Options over Wine's intl.cpl, the network dialogs, XP's settings dialogs
// and the SP2 strings.
func Stage(prefix string) {
	xpExplorer()
	xpprefix.Stage(prefix)
	// The helpers as bridge-wm/build.sh last built them.
	system := winerun.System(prefix)
	type pair struct{ helper, folder string }
	var pairs []pair
	for _, h := range helpers {
		pairs = append(pairs, pair{h, filepath.Join(prefix, "drive_c/xp/bin")})
	}
	for _, h := range systemHelpers {
		pairs = append(pairs, pair{h, system})
	}
	pairs = append(pairs, pair{"helpctr.exe", filepath.Join(prefix, helpCenter)})
	for _, p := range pairs {
		source, target := filepath.Join(bridge(), p.helper), filepath.Join(p.folder, p.helper)
		if files.IsFile(source) && files.IsDir(filepath.Dir(target)) && !samefile.Same(source, target) {
			temporary := filepath.Join(filepath.Dir(target), "."+p.helper+".new")
			// With its mode: the Linux helpers are programs.
			files.Clone(source, temporary)
			must(os.Rename(temporary, target))
		}
	}
	for _, name := range standIns {
		source, target := filepath.Join(bridge(), name), filepath.Join(system, name)
		if !files.IsFile(source) || !files.IsDir(system) {
			continue
		}
		if files.Exists(target) {
			data, err := os.ReadFile(target)
			must(err)
			if !bytes.Contains(data, notImpl) {
				fmt.Printf("* %s is there already (%s): left alone\n", name, target)
				continue
			}
		}
		if !samefile.Same(source, target) {
			temporary := filepath.Join(system, "."+name+".new")
			files.Copy(source, temporary)
			must(os.Rename(temporary, target))
		}
	}
	for _, name := range concat(intl, com, network, printDLLs, systemProperties, settings, searchNative,
		directPlay, []string{sharing, sp2Strings, photoWizard, diskCopy, sendMail}) {
		source, target := filepath.Join(prefix, "drive_c/xp/native", name), filepath.Join(system, name)
		if files.IsFile(source) && !samefile.Same(source, target) {
			temporary := filepath.Join(system, "."+name+".xp")
			files.Copy(source, temporary)
			must(os.Rename(temporary, target))
		}
	}
	stageData(prefix)
	stageCamera(prefix)
}

// State is the applied version and Wine build ("" none).
func State(prefix string) string {
	text, err := xputil.ReadText(filepath.Join(prefix, Marker))
	if _, ok := err.(*textenc.DecodeError); ok {
		panic(err) // not text
	}
	if err != nil {
		return ""
	}
	first, _, _ := strings.Cut(text, "\n")
	return strings.TrimSpace(first)
}

// pagesState names our help pages as they are now: with another one on the
// marker's second line, refresh copies them. No Version for them.
func pagesState() string {
	hash := sha256.New()
	paths := []string{filepath.Join(root(), "resources/help.ico")}
	found := files.RGlob(help(), "*")
	slices.Sort(found) // not part by part: the order that the prefixes' markers were made with
	for _, path := range found {
		if files.IsFile(path) {
			paths = append(paths, path)
		}
	}
	for _, path := range paths {
		data, err := os.ReadFile(path)
		must(err)
		fmt.Fprintf(hash, "%s %d\n", strings.TrimPrefix(path, root()), len(data))
		hash.Write(data)
	}
	return "help " + hex.EncodeToString(hash.Sum(nil))
}

// pages is the marker's second line ("" none).
func pages(prefix string) string {
	data, _ := os.ReadFile(filepath.Join(prefix, Marker))
	_, second, _ := strings.Cut(string(data), "\n")
	return strings.TrimSpace(second)
}

// wanted: IE6 and Windows Media Player register again after each Wine
// build: wineboot registers Wine's own mshtml and wmp over them.
// Wine Mono, which setup may install later, is registered once it is there.
func wanted(wine string) string {
	xpExplorer()
	state := Version + " " + xpprefix.WineBuild(wine)
	if hasMono() {
		state += monoState
	}
	return state
}

// current tells whether the additions are in PREFIX as this w4w makes them, and
// still are XP's: an update that Wine has yet to make registers its own classes again.
func current(prefix, wine string) bool {
	return State(prefix) == wanted(wine) && !xpprefix.Stale(prefix, wine)
}

func hasMono() bool {
	return files.IsFile(filepath.Join(monoDir, "wine-mono-"+monoVersion, "support/winemono-support.msi"))
}

// installMono registers mscoree, which every other step here leaves disabled
// (WINEDLLOVERRIDES): with Wine Mono there it installs Mono's support package, the
// .NET Framework's folders and registry keys that programs and installers look
// for. Without Wine Mono it would open Wine's offer to download it. A prefix
// from before registry profile 30 still disables mscoree in its registry, which
// only w4w stage, after this, takes out: the environment's "b" overrides it.
// It tells whether both registered.
func installMono(prefix, wine string) bool {
	e := env(prefix, "WINEDLLOVERRIDES=mscoree=b;mshtml=")
	done := true
	// The 64-bit one installs the package; each registers its own classes.
	programs := []string{`C:\windows\system32\regsvr32.exe`, `C:\windows\syswow64\regsvr32.exe`}
	if winerun.Is32(prefix) {
		programs = programs[:1]
	}
	for _, regsvr32 := range programs {
		if code := xputil.Run(e, false, 10*time.Minute, wine, regsvr32, "/s", "mscoree.dll"); code != 0 {
			fmt.Printf("* mscoree did not register (regsvr32 returned %d)\n", code)
			done = false
		}
	}
	return done
}

func apply(prefix, wine string) error {
	config, err := jsonfile.Load[jsonfile.Object](filepath.Join(prefix, "xp-shell.json"))
	must(err)
	assets := jsonfile.String(config, "assets")
	var missing []string
	for _, h := range concat(helpers, systemHelpers, standIns, []string{"rstrui.exe"}) {
		if !files.IsFile(filepath.Join(bridge(), h)) {
			missing = append(missing, h)
		}
	}
	if missing != nil {
		return exit.Fail("Missing %s: run bridge-wm/build.sh first", strings.Join(missing, ", "))
	}
	xpExplorer()
	e := env(prefix, "WINEDLLOVERRIDES=mscoree,mshtml=")
	language := jsonfile.StringOr(config, "language", "en")
	// Each start of a program takes about half a second on the EeePC, and each
	// new wineserver several. So the files go in place first, all together, and
	// one wineserver serves the steps after them, which import their .reg texts
	// and register their DLLs with as few programs as they can.
	stop(wine, prefix)
	// Until the end: what is cut off from here on is done again, also when the same additions were in before.
	if State(prefix) != "" {
		must(os.WriteFile(filepath.Join(prefix, Marker), []byte("unfinished\n"), 0o666))
	}
	// Before everything else, as it registers Wine's own classes over XP's.
	fmt.Println("* Wine's own files")
	xpprefix.UpdatePrefix(prefix, wine)
	fmt.Println("* XP Explorer additions: files")
	copyFiles(assets, prefix)
	xpprefix.IEFiles(assets, prefix)
	fmt.Println("* XP Explorer additions: registry")
	texts := []string{removals(), registry(language).Text(), securityRegistry().Text(), xpprefix.XPRegistrations(assets),
		advancedOptions(assets), findRegistry(assets)}
	if files.IsFile(filepath.Join(assets, "network", sharing)) {
		texts = append(texts, sharingRegistry().Text())
	}
	if hasPrint(assets) {
		texts = append(texts, printRegistry().Text())
	} else {
		fmt.Printf("* Left out: %s, which Printers and Faxes needs, were not both extracted\n", strings.Join(printDLLs, " and "))
	}
	texts = append(texts, accountsRegistry().Text(), burningRegistry().Text())
	if hasSearch(assets) {
		texts = append(texts, searchRegistry().Text())
	}
	texts = append(texts, wizards(assets)...)
	if hasData(assets) {
		texts = append(texts, dataRegistry().Text())
	} else {
		fmt.Println("* Left out: XP's database components (Jet, ADO), which were not extracted")
	}
	if hasDirectPlay(assets) {
		texts = append(texts, directPlayRegistry().Text())
	} else {
		fmt.Println("* Left out: XP's DirectPlay for network games, which was not extracted")
	}
	regedits(wine, prefix, texts...)
	for _, image := range imageClasses {
		setClass(wine, prefix, image[0], image[1])
	}
	setClass(wine, prefix, ".desktop", desktopClass)
	screenSaverMapping(wine, prefix)
	timeZones(assets, prefix, wine, language)
	powerSchemes(assets, prefix, wine)
	notepadDefaults(assets, prefix, wine)
	zoneNamesRegistry(assets, prefix, wine, language)
	if files.IsFile(filepath.Join(assets, "intl/input.dll")) {
		regedits(wine, prefix, keyboardLayouts(assets)...)
	}
	// The Linux system's layout becomes XP's input language, once.
	xputil.Run(nil, false, 0, filepath.Join(root(), ".local/bridge/keyboard"), "seed", prefix, "--wine", wine)
	// With the wineserver stopped (KnownDlls), XP's files go in place.
	stop(wine, prefix)
	Stage(prefix)
	xputil.RegisterDLLs(e, wine, notRegistered, discProxies)
	saveShortcuts := xpprefix.HoldShortcuts(wine, prefix, env(prefix))
	// SHGetSetSettings writes the task pane setting where XP's shell32 reads it.
	xputil.Run(e, false, 0, wine, `C:\xp\bin\startmenu.exe`, "webview")
	fmt.Println("* XP's sounds, Explorer settings, image previews and Network Connections")
	xpprefix.XPDefaults(assets, prefix, wine, false)
	regedit(wine, prefix, wineDefaults().Text())
	fmt.Println("* XP's Windows XP and Windows Classic themes")
	themes(assets, prefix, wine)
	fmt.Println("* Internet Explorer 6 and Windows Media Player 9")
	xpprefix.InstallIE(assets, prefix, wine)
	// UpdatePrefix registers XP's shell32 again, whose My Computer icon is
	// %SystemRoot%\Explorer.exe,0: Wine's explorer.exe, a blank page. Ours is
	// XP's explorer under its own name (`w4w/internal/registry`).
	regedit(wine, prefix, "Windows Registry Editor Version 5.00\r\n\r\n"+
		"[HKEY_CLASSES_ROOT\\CLSID\\{20D04FE0-3AEA-1069-A2D8-08002B30309D}\\DefaultIcon]\r\n"+
		"@=\"C:\\\\xp\\\\xp-explorer.exe,0\"\r\n")
	if hasData(assets) {
		fmt.Println("* XP's database components (ADO, OLE DB, Jet 4.0)")
		installData(prefix, wine)
	}
	if hasSearch(assets) {
		fmt.Println("* XP's Search Companion with Rover")
		installSearch(assets, prefix, wine)
	} else {
		fmt.Println("* Left out: XP's Search Companion, which was not extracted")
	}
	if files.IsFile(filepath.Join(assets, "accessories/accessor.inf")) {
		fmt.Println("* XP's accessories and games, and the New menu")
		installComponents(assets, prefix, wine)
	} else {
		fmt.Println("* Left out: XP's accessories and games, which were not extracted")
	}
	if hasMail(assets) {
		fmt.Println("* Outlook Express and the Address Book")
		installMail(assets, prefix, wine)
	} else {
		fmt.Println("* Left out: Outlook Express and the Address Book, which were not extracted; Outlook does not start without them")
	}
	if files.IsFile(filepath.Join(assets, "cpl/remotepg.dll")) {
		fmt.Println("* System Properties' Remote tab")
		regedit(wine, prefix, remoteRegistry().Text())
	} else {
		fmt.Println("* Left out: System Properties' Remote tab, which was not extracted")
	}
	if hasConsole(assets) {
		fmt.Println("* XP's Management Console with Linux Services, Services, Shared Folders and Event Viewer")
		installConsole(assets, prefix, wine)
	} else {
		fmt.Println("* Left out: XP's Management Console (Linux Services), which was not extracted")
	}
	if hasTasks(assets) {
		fmt.Println("* XP's Scheduled Tasks")
		installTasks(assets, prefix, wine)
	} else {
		fmt.Println("* Left out: XP's Scheduled Tasks, which was not extracted")
	}
	if hasCamera(assets) {
		fmt.Println("* XP's folder for cameras (Windows Image Acquisition)")
		installCamera(prefix, wine)
	} else {
		fmt.Println("* Left out: XP's folder for cameras, which was not extracted")
	}
	if hasBackup(assets) {
		fmt.Println("* XP's Backup")
		installBackup(assets, prefix, wine)
	} else {
		fmt.Println("* Left out: XP's Backup, which was not extracted")
	}
	fmt.Println("* System Restore")
	installRestore(assets, prefix, wine)
	sendTo(assets, prefix, wine, language)
	saveShortcuts()
	state := wanted(wine)
	if hasMono() {
		fmt.Println("* Wine Mono, for programs for the .NET Framework")
		if !installMono(prefix, wine) {
			// Not in the marker, so that the next setup tries again.
			state = strings.TrimSuffix(state, monoState)
		}
	} else {
		fmt.Println("* Left out: Wine Mono, which is not installed (scripts/wine-mono.sh)")
	}
	// After everything that registers file types of its own.
	fmt.Println("* XP's file types and their icons")
	addFileTypes(assets, prefix, wine)
	stop(wine, prefix)
	Stage(prefix)
	must(xputil.WriteText(filepath.Join(prefix, Marker), state+"\n"+pagesState()+"\n"))
	return nil
}

// refresh is apply when nothing but our help pages changed: it copies files,
// without starting Wine.
func refresh(prefix, wine string) error {
	config := jsonfile.Read(filepath.Join(prefix, "xp-shell.json"))
	fmt.Println("* XP Explorer additions: only files")
	stop(wine, prefix)
	copyFiles(jsonfile.String(config, "assets"), prefix)
	Stage(prefix)
	must(xputil.WriteText(filepath.Join(prefix, Marker), State(prefix)+"\n"+pagesState()+"\n"))
	return nil
}

// Main runs `w4w extras ARGS...` and returns the exit status.
func Main(args []string) int {
	defer samefile.Save()
	fs := cli.New("w4w extras", "PREFIX", description)
	wineOption := fs.String("wine", "", "the Wine to use (default: the prefix's)")
	check := fs.String("check", "", "exit 1 when the additions are not up to date for this `WINE`")
	stage := fs.Bool("stage", false, "only bring the files up to date")
	ifNeeded := fs.Bool("if-needed", false, "only copy files when the additions are up to date for the Wine")
	prefix := files.ResolveExisting(cli.Parse(fs, args, 1, 1)[0])
	if !files.IsFile(filepath.Join(prefix, "xp-shell.json")) {
		return exit.Report("", exit.Fail("Not a dedicated XP prefix"))
	}
	if *check != "" {
		if !current(prefix, *check) || pages(prefix) != pagesState() {
			return 1
		}
		return 0
	}
	if *stage {
		if State(prefix) != "" {
			Stage(prefix)
		}
		return 0
	}
	wine := *wineOption
	if wine == "" {
		config, err := jsonfile.Load[jsonfile.Object](filepath.Join(prefix, "xp-shell.json"))
		must(err)
		wine = jsonfile.String(config, "wine")
	}
	if *ifNeeded && current(prefix, wine) {
		return exit.Report("w4w extras", refresh(prefix, wine))
	}
	return exit.Report("w4w extras", apply(prefix, wine))
}
