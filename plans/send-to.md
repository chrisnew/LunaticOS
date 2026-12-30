# Plan: Send To is complete, and "E-mail this file" writes a mail

Status (2026-12-30): built, and **on the EeePC and checked there** with real Outlook (tasks 1 to 5). Task 6, two names that showed their file
extension, is fixed on the bench (extras 118) and waits for the next deployment ([NEXT.md](../tools/eeepc/NEXT.md)). Nothing is left to decide.

Goal (the user, 2026-12-30): "Desktop (create shortcut)", "Mail Recipient" and "My Documents" are in Send To, with XP's own names and
icons. "Mail Recipient", and "E-mail this file" in a folder's task pane, open a new message in the default mail program with the
file attached.

**D2, answered by the user on 2026-12-30:** setup does not install a mail program. The default one that is there is used, and when there
is none, the user is told so.

<img src="../docs/images/showcase/send-to-menu.png" alt="Send To on a text file: Compressed (zipped) Folder, Desktop (create shortcut), Mail Recipient and My Documents" width="610" />

## How it works

- **XP's own classes.** `sendmail.dll` from the XP CD (`w4w extract`, group `shell`) serves "Mail Recipient" and "Desktop (create shortcut)", and
  registering it creates both files in the user's SendTo folder. `mydocs.dll`, there already, serves "My Documents"; of its registration only
  that class and `.mydocs` are taken, as the rest would change the My Documents folder itself (`w4w/internal/extras/sendto.go`).
  The entries are made once: one that the user deletes does not come back with the next setup (`.xp-sendto` in the prefix).
- **The mail program.** `sendmail.dll` asks the standard program of `Software\Clients\Mail` (the user's choice, then the computer's) for its
  Simple MAPI DLL. For a Linux program that is `lunaticmapi.dll`, which `linux-clients.exe` enters as its `DLLPath`. So "E-mail" in the Start
  menu and "Mail Recipient" are always the same program ([default-programs.md](default-programs.md)), and Outlook keeps its own way.
  Other Windows programs that send mail, such as Word, reach the Linux program the same way, through `mapi32.dll`.
- **From there to Linux.** `lunaticmapi.dll` (`xp-explorer/helpers/`) writes the message into a request file and starts `compose-mail`
  (`session/`), which starts the program from its desktop entry: Thunderbird with `-compose`, the others with a `mailto` link that has
  `attach=` for each file. No shell is involved, and no file name is in a command line on the Windows side.
- **Temporary files** (a picture that XP made smaller, a folder's shortcut) are deleted by XP as soon as the program was started. They
  are copied to `~/.cache/win4wine/mail/` first; copies older than a week go with the next message.
- **Nothing is ever sent by itself:** a message always opens in the mail program, also when a program asks to send without a window.

## Findings

- `sendmail.dll` passes names in the ANSI code page: `Zażółć.txt` arrives as `Zazólc.txt`, `日本.txt` as `??.txt`. `lunaticmapi.dll` looks in the
  folder for the file whose name turns into that. If two could be meant, it refuses rather than attach the wrong one. The
  subject and the text, which XP writes, keep the simpler letters.
- `xdg-email` was not used: its way to Thunderbird breaks on names with `'`, `,` and `%`. Wine's own `winemapi.dll` runs it, and waits until
  the mail program ends.
- Wine's `mapi32.dll` knew only the computer's standard program, not the user's choice. With Outlook chosen and a Linux mail program
  installed, the Linux one would have got the mail. Wine L0110 (`tests/mapi-default.c`).
- `NeverShowExt` hides an entry's extension. `sendmail.dll` tries to enter it, but opened its class's key only for making subkeys, so it is
  refused (registry trace). On XP it does not matter: setup's `HIVECLS.INF` has the value for both classes. `sendToRegistry` enters it now.
- A folder is sent as a shortcut to it: that is what XP's `sendmail.dll` does.

## Tasks

| # | Task | Status |
|---|---|---|
| 1 | The three entries, for new and existing prefixes | **done 2026-12-30** (bench: a fresh prefix, and one updated from extras 116) |
| 2 | Mail Recipient and "E-mail this file" with Linux mail programs | **done 2026-12-30** (bench, with a pretend mail program; `tests/compose_mail.py`, `tests/send-to.c`) |
| 3 | Outlook: the user's choice reaches it (Wine L0110) | **done 2026-12-30** (bench, with a stand-in for Outlook's DLL) |
| 4 | Help, showcase, docs | **done 2026-12-30** |
| 5 | On the EeePC | **done 2026-12-30** ([LOG.md](../tools/eeepc/LOG.md)): shortcut, copy, and a message in Outlook with `Prüfung w4w.txt` attached. Not tried there: "E-mail this file", a photo |
| 6 | Hide the extensions where Explorer shows them (the EeePC): the menu said "Desktop (create shortcut).DeskLink" and "Mail Recipient.MAPIMail" | **done 2026-12-30** (bench, extras 118): all four entries, with "Hide extensions for known file types" on and off, on a fresh prefix and one updated from extras 117. EeePC open |

Checked on the bench: the names `it's $HOME`, `a,b 100%`, `$(touch RAN)`, `Grüße`, `Zażółć`, a folder `Žluť` with `日本.txt`, 60 files at once, a photo made
smaller (1 MB to 36 KB), by mouse from the menu and the task pane, and all names once as Thunderbird gets them. Nothing in a name was run.

## Not tried

- A real mail program: only a pretend one that records its arguments. How Thunderbird reads `-compose` was read in its source (153.9 ESR).
- Real Outlook: which DLL is asked was checked, not the message that Outlook opens. Tried on the EeePC on 2026-12-30: it works.

## Left out

- Without any mail program the message is Wine's: "Mail sending failed as you do not have a MAPI mail client installed." The help explains it.
- Reading mail and the address book through Simple MAPI: `lunaticmapi.dll` only writes new messages.
