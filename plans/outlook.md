# Plan: Microsoft Outlook XP (Outlook 2002)

Status (2026-12-29): **the causes are found, and task 1 (the Wine patch, L0079) is done on `next`.** The other two fixes were tried by
hand in a container and are not built into the repo yet; nothing was changed on the EeePC. With all three Outlook sets up an account,
receives, shows, writes and sends mail. D1 to D3 are answered. All of this plan is done on `next` (the user, 2026-12-29).
**Next: task 2, the prefix.**

Goal: Outlook from Office XP starts and works as a mail program on the EeePC, and on every other install through `setup.sh`.

## What was found

Outlook says at its start: "Cannot start Microsoft Outlook. Outlook requires Microsoft Outlook Express 4.01 or greater. You can
install Outlook Express by running IE5Setup.exe …". The user's memory was right, but that is only the first of three causes:

| | Cause | Seen as | Fix, tried by hand |
|---|---|---|---|
| A | The prefix has no Outlook Express. Outlook looks for the key `HKLM\Software\Microsoft\Active Setup\Installed Components\{44BBA840-CC51-11CF-AAFA-00AA00B6015C}` (32-bit view), and uses XP's `inetcomm.dll` and `msoeacct.dll` | the message above | Outlook Express's files from the XP CD, registered, and the key |
| B | A bug in Wine's `rpcrt4` (below) | "Microsoft Outlook has encountered a problem and needs to close" at Send/Receive, in **15 of 18** runs | a small Wine patch, L0079: **0 of 10** runs crash |
| C | LunaticOS switches the HTML engine off for all programs without an entry of their own (`"mshtml"=""`) | "Can't open this item. The text formatting command is not available"; the preview pane stays empty | `DllOverrides` for `outlook.exe` |

**The key alone is not enough** (tried): Outlook then starts and fetches mail, but shows it without sender, subject and date. Most
of the `MimeOle…` functions that it calls in `inetcomm.dll` are stubs in Wine.

**B in detail.** Outlook's `IEnumCallbackInfo::Next` (in `OUTLCM.DLL`) goes to another thread through COM. It returns a list of
structures that each hold an interface pointer, and after the list the number of entries. `NdrComplexArrayMarshall` sets the place
where the data after the list goes (`PointerBufferMark`) with `NdrComplexArrayBufferSize`. For an interface pointer that is only an
upper limit, but the pointer is written in place with its real, smaller size. So the sender writes the count at offset 188, and
`NdrComplexArrayUnmarshall`, which goes by the real sizes, reads it at offset 100: whatever was in memory. Outlook then runs over
the end of its list (`OUTLCM.DLL+0x9414`). The trace shows it: `NdrComplexArrayMarshall buffer=100/232`, then a reply of 204 bytes
(8 of them the header); with the fix it is 116. `NdrComplexStructMarshall` has the same code. Wine 11 and 12.0-rc3 both have the bug.

How it was tried: a copy of the EeePC's prefix without the games, in the container `w4w-outlook` with the same Wine build as on the
EeePC, on a bare Xvfb **without our session and WM**, with `tools/bench/mail-server.py`. Received: a plain message and an HTML one
with umlauts and an attachment. Sent: an HTML message, complete on the server. Outlook Express itself (`msimn.exe`) opens its main
window and XP's Address Book (`wab.exe`) opens too; neither was tried further.

## Open points

- **Word as the mail editor does not work.** For a new message Outlook starts Word, then says "This form requires Word as your
  e-mail editor, but Word is either busy or cannot be found", and opens its own editor, which works. Cause not looked into (D2).
- **`wab32.dll` answers its registration with an error** (regsvr32 code 5; `MLLoadLibraryW` is a semi-stub). The Address Book
  opens all the same.
- **Not tried:** SSL/TLS (Outlook 2002 has it for POP3 and SMTP on ports of their own; nearly every real provider wants it), IMAP,
  Exchange, calendar and contacts, attachments saved and opened, printing, Outlook in our session, speed on the Atom.
- **Not tried: Office installed after Outlook Express is there**, as on a fresh install. So far Office was always first.

## Decisions (the user, 2026-12-29)

- **D1: Outlook Express and the Address Book are in the Start menu**, as on a real XP, once they pass task 3's check. The question about the
  default mail program at Outlook Express's start then needs an answer of ours.
- **D2: Word as the mail editor waits.** It is switched off in Outlook's options, so that the message does not come with every new mail.
- **D3: for the event it is enough that Outlook starts.** A mail server is talked about later; perhaps someone else there runs one. No task for it now.

## Tasks

| # | Task | Branch | Status |
|---|---|---|---|
| 1 | Wine patch for `rpcrt4` (B) | `next` | **done 2026-12-29** (container; not on the EeePC yet) |
| 2 | Outlook Express from the XP CD, and the HTML engine for Outlook (A, C) | `next` | open |
| 3 | Check in our session on the bench | `next` | open |
| 4 | Install on the EeePC, with the user's go-ahead | `next` | open |
| 5 | Showcase, help | `next` | open |

### Task 1: the Wine patch (done 2026-12-29)

As built: `L0079-rpcrt4-embedded-interface-size.patch`, on `next` only. Wine 11 on `master` has the same bug, and the change
applies there unchanged if it is ever wanted.

- It is not the trial fix described at first (the place after the list taken from the real end). That one left a gap: an entry
  with an interface pointer *and* an ordinary pointer was still read from the wrong place. Instead `NdrInterfacePointerMarshall` writes an
  embedded interface pointer with the size reserved for it, the rest zero. The reader skips it by that size, so all places agree.
- `tests/embedded-interface.c`: structures and lists, with and without ordinary pointers, standard and free-threaded marshaler.
  Without the patch all four free-threaded cases fail, with it all eight pass; 32- and 64-bit, on Wine 11.0 and 12.0-rc3.
- Outlook in the container with the final patch: 10 Send/Receive runs, none crashed, mail with sender, subject and date.
- Wine's own tests of `rpcrt4`, `ole32` and `oleaut32` for marshalling give the same result with and without the patch, 32- and 64-bit
  (`cstub` hangs and one check of `server` fails in both). The builds have `--disable-tests`: a copy of the build was configured without it.

### Task 2: the prefix

Model: Jet (`data`, [jet.md](jet.md)) in `w4w/internal/extract` and `w4w/internal/extras`. Raise `Version`.

- **Extract**, new group `oe` (8 MB; all on the English SP3 CD): `acctres directdb inetcomm inetres msident msidntld msoe msoeacct msoeres
  msoert2 oeimport oemiglib wab32 wab32res wabfind wabimp` (`.dll`), `msimn oemig50 setup50 wab wabmig` (`.exe`), `msoe.txt`. Also the help (D1)
  (`msoe.chm`, `msoe.hlp`, `wab.chm`, `wab.hlp`) and the stationery that `MSOE50.INF` lists.
- **Copy**, 32-bit only, as `MSOE50.INF` and `WAB50.INF` say: `inetcomm inetres msoeacct acctres msoert2 msident msidntld` to
  `windows/syswow64`; `directdb wab32 wab32res` to `Program Files (x86)/Common Files/System`; the rest to `Program Files (x86)/Outlook Express`.
- **Register** by their `C:` paths: `inetcomm msoeacct msident directdb wab32` (code 5 is known) `oeimport oemiglib msoe wabimp wabfind`.
- **Registry** (32-bit view): the key of A with `IsInstalled`=1 (DWORD) and `Version`=`6,0,2900,5512`, **without `StubPath`** (at a logon it would
  run `setup50.exe`); `Software\Microsoft\Outlook Express`: `InstallRoot`, `MediaVer`; `…\Inetcomm`: `DllPath`; `Software\Microsoft\WAB\DLLPath`.
- **Overrides:** `inetcomm` and `msident` `native,builtin` for all programs. For `outlook.exe` (and `msimn.exe`) `native,builtin` for `mshtml
  mshtmled msls31 jscript vbscript imgutil pngfilt iepeers msrating shdocvw shdoclc`; for `outlook.exe` also `riched20` (Office's own; whether it is needed was not tried).
  **Not the list `IENative`:** with `wininet` native `OUTLCM.DLL` does not load.
- **Start menu** (D1): Outlook Express and Accessories » Address Book, named and placed as `SM.Create.OE` and `SM.Create.WAB` in the INFs say.
- **Word off as editor** (D2): find the value that Tools » Options » Mail Format writes, by comparing the registry before and after, and set it only where Outlook has none.
- XP media without these files: leave them out with a line, as for Jet.
- Check that IE still opens a saved `.mht` page, as `inetcomm` is now XP's for it too.

### Task 3: on the bench, in our session

1. A fresh bench prefix gets the files and keys (`bench.sh up`), an existing one too (`bench.sh prefix`).
2. Outlook: Office's files are only in the container `w4w-outlook` (stopped; `/home/cr/win4wine/.local/prefix`, `/home/cr/reg3`: after the account wizard).
   Office's setup asks for the product key, which only the user types. Without it, take Outlook's files and keys from there.
3. With `tools/bench/mail-server.py`: account wizard, Send/Receive **nine times without a crash**, read both messages, reply, `/tmp/sent-1.eml` complete.
4. Frames, taskbar buttons, the reminder and progress windows, 1024x600; calendar and contacts open.
5. D1: Outlook Express: account, receive, read, send.

**Stop and ask** if Outlook crashes anywhere else than in `OUTLCM.DLL+0x9414`, or if a program that worked (IE, Help and Support, Print pictures) changes.

### Task 4: on the EeePC

Ask first; the user logs off. Wine (`container-build.sh --deploy`), `setup.sh --media` for the new files, extras, LOG.md. Then the user starts Outlook. Outlook's
data so far there: an empty `Profiles` key only, so its startup wizard comes. Measure the time to the Inbox, cold and warm.

### Task 5: showcase and help

A picture from the EeePC in docs/showcase.md. Help: a line in `problems.htm` for what stays limited (Word as editor, no modern sign-in). `IDEAS.md`, "E-mail this
file", could use Outlook afterwards. `tools/bench/mail-server.py` gets its line in the skill `bench`.
