# Plan: Microsoft Outlook XP (Outlook 2002)

Status (2026-12-29): **finished: Outlook XP runs on the EeePC**, brought there by setup (tasks 1 to 5). D1 to D3 are answered. All of this plan is on `next`.
Mail itself was sent and received only on the bench: on the EeePC Outlook has no account yet. What does not work is under "Open points"; none of it is
planned.
Since then (2026-12-29, evening): [toolbars that stayed white](#after-the-plan-toolbars-that-stayed-white) are fixed in Wine U0021, on the EeePC since 21:35 and checked there by the user.
[Outlook stays the mail program](#after-the-plan-outlook-stays-the-mail-program): done on the bench; on the EeePC since 2026-12-29, 22:41, not yet checked in a session there.
[Outlook Today is filled](#after-the-plan-outlook-today-is-filled): Wine L0085 to L0087, done on the bench; on the EeePC since 2026-12-29, 22:41, not yet checked in a session there.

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
  Not the cause: Outlook's missing entry in `Clients\Mail` (below); with the entry back the message comes just the same (bench, 2026-12-29).
- **Outlook Express's start page stays white** (the top entry of its folder list). The page loads with all its pictures, and IE 6 shows it
  from the same file, but the pane around it (`ME_DocHost`) is hidden before loading and never shown again. Not the cause: XP's
  `urlmon`, `wininet`, `mlang`, `dxtrans`, `dxtmsft`, the common controls, the INF's settings. New users start in the Inbox instead.
- **Not tried:** SSL/TLS (Outlook 2002 has it for POP3 and SMTP on ports of their own; nearly every real provider wants it), IMAP,
  Exchange, attachments saved and opened, printing.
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
| 2 | Outlook Express from the XP CD, and the HTML engine for Outlook (A, C) | `next` | **done 2026-12-29** (bench) |
| 3 | Check in our session on the bench | `next` | **done 2026-12-29** (bench) |
| 4 | Install on the EeePC, with the user's go-ahead | `next` | **done 2026-12-29** (EeePC) |
| 5 | Showcase, help | `next` | **done 2026-12-29**: help, the skill `bench`, [showcase](../docs/showcase.md#microsoft-outlook-xp-and-outlook-express) |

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

### Task 2: the prefix (done 2026-12-29)

As built (extras 108; [architecture.md](../docs/architecture.md), "Outlook Express and Microsoft Outlook XP"):

- **No group of its own:** both are components in `w4w/internal/xpcomponents`, like the accessories, so the files, their places and the Start
  menu entries (D1) come from `MSOE50.INF` and `WAB50.INF`. New there: `X86`, for programs that go to the 32-bit folders only and whose `AddReg`
  is not taken over (it holds `RunOnce` and `StubPath`). `installMail` in extras writes the values that are needed. The help files and
  the stationery come along.
- `wab32.dll`'s error 5 was the missing `App Paths\wab.exe`, not a stub; with it all ten DLLs register.
- `riched20` for `outlook.exe` **is needed**: without it the Rules Wizard crashes (`OUTLLIB.DLL+0x4cef8f`).
- D2's value is `HKCU\Software\Microsoft\Office\10.0\Outlook\Options\Mail`, `EditorPreference` = 0x20000. It is only set where there is none.
- The question about the default mail program is off for new users (`No Check Default`); Tools, Options, General has "Make Default".

Found in task 3 and also in there:

- **A click on Outlook Today opened windows without end** (95 after 14 seconds). The browser in it found no class for `text/html` in the
  registry and passed the address `outlook:today` to the shell, which starts Outlook. XP's HTML engine registers it; here nothing did.
- **Outlook Express's menu bar was empty** (a class of XP's shell32) and **its toolbar was empty in the Inbox** (Wine's common controls).
- On 600 lines the account wizard's buttons lay under the taskbar, so Outlook Express's window starts further up.

### Task 3: on the bench, in our session (done 2026-12-29)

- Outlook, on a copy of the EeePC's prefix (`w4w-eee`; originally extras 107, taken from `w4w-outlook`), updated with `bench.sh prefix` in 34 s: startup wizard with
  an account, Send/Receive ten times without a crash, both messages read, an HTML reply complete on the server, no question about Word,
  Rules Wizard, Outlook Today, calendar and contacts, frames and taskbar button. It asks once whether to recreate its shortcuts.
- Outlook Express, on a fresh prefix (`w4w-oe`): from Start, Run, account, XP's welcome message, receive, HTML with umlauts and attachment, reply and send, the
  envelope in the notification area. The Address Book opens.
- What the change could have broken, on the final build: Internet Explorer shows a page with script the same with and without the `text/html`
  class; Print pictures, Help and Support and the Start menu work as before.
- Seen on the way, and not from this change: Internet Explorer's menu bar is empty when it runs from its full path. It is just so in the
  untouched copy of the EeePC's prefix, without Outlook Express. Not looked into.

### Task 4: on the EeePC

Ask first; the user logs off. Wine (`container-build.sh --deploy`), `setup.sh --media` for the new files, extras, LOG.md. Then the user starts Outlook. Outlook's
data so far there: an empty `Profiles` key only, so its startup wizard comes. Measure the time to the Inbox, cold and warm.

So far (2026-12-29):

- Built here first, while the user was logged on: the Wine release (digest `cd0afdcf…`, with L0079; the one here was still without it), the bridge and
  `w4w`. Copied over before the log-off, so nothing is compiled there.
- Logged off through the Start menu (only demo windows were open). Registry saved as `.local/prefix-*.reg.before-extras108`, the old Wine is
  `.local/wine-install-old`. Checkout from e02d65bd to cb79de02.
- Setup took 412 s in all (1106 s the time before) and compiled nothing. Extras 108 is in, all ten mail DLLs registered, `text/html`, the editor
  and Outlook Express's key are set, both programs are in the Start menu. [LOG.md](../tools/eeepc/LOG.md) has the entry with the undo.
- In the user's session at 20:31, with their yes to take over: the startup wizard, answered with "No" to a mail account; then the main window, Outlook Today
  (one window), Calendar and Inbox, all drawn completely. No crash in the session's log.
- Start, from the click on its Quick Launch icon (repo cb79de02, polled every quarter of a second), opening Outlook Today:

  | | Window there | Nothing left to do | CPU time | Memory (RSS) |
  |---|---|---|---|---|
  | cold (`drop_caches`) | 10.9 s | 14.7 s | 3.6 s | 75 MB |
  | warm | 3.3 s | 5.9 s | 3.2 s | 75 MB |
  | warm | 2.3 s | 4.5 s | 3.1 s | 75 MB |

- Not tried there: Send/Receive (no account), Outlook Express, the Address Book.

### Task 5: showcase and help

A picture from the EeePC in docs/showcase.md. Help: a line in `problems.htm` for what stays limited (Word as editor, no modern sign-in). `IDEAS.md`, "E-mail this
file", could use Outlook afterwards. `tools/bench/mail-server.py` gets its line in the skill `bench`.

## After the plan: toolbars that stayed white

Reported by the user on 2026-12-29: on the EeePC, Outlook (and other Office programs) had white boxes instead of its menu and toolbars until something redrew them.

- **Cause:** a minimized window has the small region of its minimized caption. On a restore Office paints its toolbars at once, on `WM_ACTIVATEAPP`, before the
  region has grown: the paint is cut off, but counts as done. Our later redraw of the uncovered area left the child windows out.
- **Fix:** Wine U0021 redraws the children there too (`master` 23efb966, `wine-12` 896435d1, `next` 020d561c, all pushed). Probe: `tests/region-child-paint.c`.
- **Checked on the bench:** Outlook and Word white after 6 of 6 restores before, 0 of 6 each with the fix. The release build that goes to the EeePC (`ee25c088…`): the probe
  passes in 32 and 64 bits, and both programs kept their toolbars in two restores each.

| Step on the EeePC | State |
|---|---|
| The user's yes; logged off | done, 2026-12-29, 21:28 |
| Registry saved (`.local/prefix-*.reg.before-u0021`), Wine swapped in (the one before, `cd0afdcf…`, is `wine-install-old`), checkout on 020d561c | done, 21:30 |
| Prefix steps (`tools/eeepc/prefix-steps.sh`, log `/tmp/w4w-prefix-steps.log`) | done, 21:35:46, after 290 s; `w4w extras --check` passes |
| The user logs on | done, 21:37: the session runs on `ee25c088…`, first attempt, desktop and taskbar complete |
| Outlook at normal size: minimize, restore, several times | done by the user, 2026-12-29: "it works" |
| `tools/eeepc/LOG.md`: entry and the Wine row in "Current state" | done |

**Finished 2026-12-29.** No question is open.

## After the plan: Outlook stays the mail program

Found with the deployment above; the user asked for the fix on 2026-12-29.

- **Cause:** `w4w pins` fills the Start menu's left column, registers the Linux mail program and deleted all of `HKLM\Software\Clients\Mail` before that. It came that way from
  AshesTom's XP Explorer (01cdd857), to clear its own earlier entries and Wine's. It also took what Office's setup had written for Outlook: the program to open and
  `DLLPathEx`, by which other programs find Outlook's MAPI. Every registry copy on the EeePC since November lacks them. Outlook enters only its name again at a start.
- **Fix** (`master` ca75a70a, `wine-12` d5a357b5, extras 111 on `next`; `w4w/internal/pins/mail.go`): only our own entries and Wine's go. A Windows mail program stays registered, and stays the standard one
  if it was, before a Linux one too. An Outlook 2002 without its entry gets it back, with the values from the Registry table of Office's MSI.
- **Checked on the bench,** on a copy of the EeePC's prefix: "E-mail" in Customize Start Menu offers Microsoft Outlook (nothing with the old step), and the item opens its Inbox. A second run
  changes nothing. Also with a Linux mail program, after that is gone, with Outlook Express alone and with it as the standard.
- **"E-mail" does not appear by itself on the EeePC:** its Start menu's list of fixed programs has neither "Internet" nor "E-mail", only a Chromium shortcut. The user turns it on: right-click Start,
  Properties, Customize, "E-mail".

| Step | State |
|---|---|
| Fix, tests, bench | done, 2026-12-29 |
| EeePC | waits in [NEXT.md](../tools/eeepc/NEXT.md); handed over on 2026-12-29 to the session that collects everything for one deployment (the user's wish). It needs `w4w` built and copied again, no Wine |

No question is open.

## After the plan: Outlook Today is filled

Asked by the user on 2026-12-29 ("can you look into this then?"). **Done on the bench 2026-12-29**, on `next`; not on the EeePC (it goes
with the deployment collected in [NEXT.md](../tools/eeepc/NEXT.md)).

Outlook Today showed its frame without appointments, tasks or message counts. The page (`outlook.htm` in `outlwvw.dll`) gets them by data binding from
three copies of Outlook's own control `DataCtl` (`OUTLCTL.DLL`), told apart by a `PARAM` "Module": Calendar, Tasks, Inbox. Five
things in Wine stood in the way, one behind the other, found with traces of `urlmon`, `ieframe` and the DLLs' public calls:

| # | What XP's mshtml asked | What Wine did | Now |
|---|---|---|---|
| 1 | `urlmon`: may the page run a script, a control (`ProcessUrlActionEx`)? | "not implemented", taken for a no | the zone's policy (L0086) |
| 2 | `urlmon`: is the control blocked (`CompatFlagsFromClsid`)? | no such function: crash | reads the flags (L0086) |
| 3 | `shlwapi` 564: is the add-on allowed? | another function had that number: crash | allowed (L0085) |
| 4 | `urlmon`: the control's class (`CoGetClassObjectFromURL`) | always failed | the installed class (L0086) |
| 5 | the browser control: has the program around it a security manager for its page? | never passed on | asks Outlook, which allows its own page the `PARAM`s (L0087) |

Without 5 all three copies were the calendar's, so two of the lists stayed empty.

Checked on the bench (a copy of the EeePC's prefix with an account on `tools/bench/mail-server.py`): an appointment appears in the page as soon as it is
saved, tasks too, Inbox/Drafts/Outbox with their numbers; eight times Send/Receive (24 to 40 messages, the page counted along) without a
crash; "Customize Outlook Today" opens and saves. As before: Outlook Express, Help and Support, Internet Explorer, Media Player's Media
Guide, Add Network Place, Print Pictures to its last page. `tests/browser-host.c` passes and failed in every point before.

Not changed by it: Outlook Express's white start page (above), and `.chm` help files, whose text stays empty in Wine's viewer
(the same with the old libraries).

After a new Wine the prefix steps must run (setup does it): until then Wine's own `mshtml` is registered over XP's, and Outlook Today
asks for Gecko.
