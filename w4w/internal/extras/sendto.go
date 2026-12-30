package extras

import (
	"fmt"
	"os"
	"path/filepath"

	"win4wine/w4w/internal/pyshutil"
	"win4wine/w4w/internal/xpprefix"
	"win4wine/w4w/internal/xpreg"
	"win4wine/w4w/internal/xputil"
)

// XP's Send To menu (plans/send-to.md). Each entry is an empty file in the
// user's SendTo folder, whose type names the drop target that gets the files.
const (
	// XP's sendmail.dll (assets/shell) serves "Desktop (create shortcut)" and
	// "Mail Recipient" and makes their files itself when it is registered. The
	// second is also what "E-mail this file" in the task pane drops files on. It
	// sends mail with the standard program's MAPI: for a Linux one that is our
	// lunaticmapi.dll (session/linux-clients.c).
	sendMail       = "sendmail.dll"
	mailSendTo     = "{9E56BE60-C50F-11CF-9A2C-00A0C90A90CE}"
	desktopSendTo  = "{9E56BE61-C50F-11CF-9A2C-00A0C90A90CE}"
	documentsClass = "{ECF03A32-103D-11d2-854D-006008059367}" // mydocs.dll's MyDocs Drop Target
	// It says that this prefix had the entries once: one that the user deleted
	// since then stays away.
	sendToMarker = ".xp-sendto"
)

// documentsSendTo is the file of "My Documents", as XP's setup names it.
var documentsSendTo = map[string]string{"en": "My Documents.mydocs", "de": "Eigene Dateien.mydocs", "ja": "マイ ドキュメント.mydocs"}

func sendToFolder(prefix string) string {
	return filepath.Join(prefix, "drive_c/users", user(prefix), "AppData/Roaming/Microsoft/Windows/SendTo")
}

// sendToRegistry is the class of "My Documents" out of mydocs.dll's REGINST,
// whose other classes change the My Documents folder itself, and XP Explorer's
// icon of the desktop: sendmail.dll enters explorer.exe's, which is Wine's here.
// NeverShowExt is XP's too (HIVECLS.INF): sendmail.dll also writes it, but opened
// its key without the right to set a value. Without it the menu shows ".DeskLink"
// and ".MAPIMail" where Explorer shows the extensions of known file types.
func sendToRegistry(assets string) []string {
	r := xpprefix.NewReg()
	r.Add(`HKCR\CLSID\`+desktopSendTo+`\DefaultIcon`, def, `C:\xp\xp-explorer.exe,-103`)
	for _, class := range []string{mailSendTo, desktopSendTo} {
		r.Add(`HKCR\CLSID\`+class, "NeverShowExt", "")
	}
	return []string{r.Text(), xpreg.HiveEntries(reginst(filepath.Join(assets, "system32/mydocs.dll"), ""), "HKCR",
		[]string{`CLSID\` + documentsClass, ".mydocs"}, xpreg.Options{Extra: module("mydocs.dll")})}
}

// fileNames are the names of the files in FOLDER, none without the folder.
func fileNames(folder string) map[string]bool {
	names := map[string]bool{}
	entries, _ := os.ReadDir(folder)
	for _, e := range entries {
		names[e.Name()] = true
	}
	return names
}

// installSendTo adds "Desktop (create shortcut)", "Mail Recipient" and "My
// Documents" to Send To.
func installSendTo(assets, prefix, wine, language string) {
	folder, marker := sendToFolder(prefix), filepath.Join(prefix, sendToMarker)
	must(os.MkdirAll(folder, 0o777))
	before, again := fileNames(folder), pyshutil.Exists(marker)
	xputil.RegisterDLLs(env(prefix), wine, notRegistered, `C:\windows\syswow64\`+sendMail)
	if !again {
		name, ok := documentsSendTo[language]
		if !ok {
			name = documentsSendTo["en"]
		}
		if !before[name] {
			must(os.WriteFile(filepath.Join(folder, name), nil, 0o666))
		}
		must(xputil.WriteText(marker, "1\n"))
	} else {
		for name := range fileNames(folder) {
			if !before[name] {
				must(os.Remove(filepath.Join(folder, name)))
			}
		}
	}
	regedits(wine, prefix, sendToRegistry(assets)...)
}

// hasSendTo is whether XP's files for it were extracted.
func hasSendTo(assets string) bool {
	return pyshutil.IsFile(filepath.Join(assets, "shell", sendMail)) && pyshutil.IsFile(filepath.Join(assets, "system32/mydocs.dll"))
}

func sendTo(assets, prefix, wine, language string) {
	if !hasSendTo(assets) {
		fmt.Println("* Left out: Send To's Desktop, Mail Recipient and My Documents: XP's sendmail.dll was not extracted")
		return
	}
	fmt.Println("* Send To: Desktop, Mail Recipient and My Documents")
	installSendTo(assets, prefix, wine, language)
}
