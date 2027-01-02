# Architecture

What LunaticOS is made of and how the parts connect. Why it was done this way is in [design.md](design.md).

## Overview

```text
Display manager (LightDM)
 └─ session/supervisor.c ............. starts and watches the session
      ├─ bridge-wm/wm.c ............... the X11 window manager (WM)
      ├─ bridge-wm/tray.c ............. broker for Linux tray icons
      ├─ session/notify.c ............. broker for Linux notifications (libnotify)
      ├─ fcitx5 ....................... Japanese input
      ├─ session/idle-watch.c ......... says when the user is idle (screen savers)
      ├─ greeter/xp-lock.c ............ the lock screen, while the screen is locked
      ├─ session/logind-watch.c ...... locks on logind's request and before sleep
      ├─ session/network-places.c ..... devices on the local network in My Network Places
      ├─ session/removable.c .......... mounts USB sticks and memory cards
      ├─ session/netdrive-watch.c ..... takes network drives off line while their computer is away
      ├─ session/smb-share.c --start .. starts Samba if folders are shared, then ends
      ├─ proxy.exe (on Wine) .......... stand-ins for Linux windows, and their XP frames
      └─ xp-explorer.exe (on Wine) .... the XP shell (explorer.exe extracted from the ISO)
                    ↑ ↓  files in the IPC directory (WM ⇄ proxy ⇄ tray, notify)
```

Preparation builds the following:

| Part | Role |
|---|---|
| `w4w extract` | Takes only the needed files from the ISO (or an XP Windows directory) into `.local/assets`. No network is used. `setup.sh` does not copy the ISO: it mounts it read-only in a mount namespace that only `w4w` is in (the mount ends with it), and where that does not work (containers) `w4w` unpacks the ISO into `.local/tmp`. It takes only XP with SP3, judged by the file versions of `explorer.exe` and `shell32.dll`: the prefix needs SP3's Common Controls, which older media lack (`w4w media --check` looks at an extraction or a prefix made earlier). `w4w media` decides XP's language (Japanese or English) from the language of shell32.dll's resources; for English XP it also extracts the fonts only the English edition has. XP in other languages is treated as English (untested). |
| `wine/build.sh` | Fetches Wine 12.0-rc3, applies `wine/patches/` and builds it ([patches.md](patches.md)). |
| `w4w create`, `w4w stage` | Create the Wine prefix for XP and install XP's DLLs, the COM registrations and the registry settings (registry profiles). Settings follow XP's language (Japanese: the MS UI Gothic font profile and MS Gothic for the console; English: classic Tahoma, Microsoft Sans Serif for MS Shell Dlg, Terminal for the console). The language is recorded as `language` in `xp-shell.json`. A file found equal to its source is remembered in `.staged.json` in the prefix (`w4w/internal/samefile`) with both files' size, times and inode, and compared again only when one of these changes; deleting `.staged.json` is always safe. |
| `bridge-wm/build.sh` | Builds proxy.exe and the other Win32 helper programs (`.local/bridge`). |
| `w4w extras` | Installs into the XP session's prefix the additions taken from the XP Explorer of [AshesTom's fork](https://github.com/AshesTom/win4wine) (XP icons in the notification area, Display Properties, sounds, Internet Explorer 6, Windows Media Player 9 and more), XP's [database components](../plans/jet.md) (ADO, OLE DB, DAO and the Jet 4.0 engine from the CD, unmodified, where XP's `MDAC.INF` puts them, registered as XP's setup does, and `native,builtin` for `msado15`, `oledb32`, `msdaps` and `msdasql`; 32-bit programs only), XP's [accessories and games](../plans/accessories.md) (`w4w/internal/xpcomponents`: Paint, Calculator, Notepad, Command Prompt, WordPad, Solitaire, Pinball and the rest, installed from the INFs of XP's optional components on the CD, with their files, registry and Start menu items; the [Windows XP Tour](../plans/tour.md) comes with them) and the New menu's items (HIVECLS.INF's ShellNew keys, the templates, and XP's Create Shortcut wizard as `C:\xp\native\xpappwiz.cpl`, since Wine's `appwiz.cpl` lacks it), XP's `actxprxy.dll` in XP Explorer (the COM proxies that Taskbar Properties' Customize Notifications needs), XP's security zone values for running items (without them XP's shell drops clicks on the desktop's My Documents), the classes, names and icons of file types from the ISO's HIVECLS.INF and XP's shell32.dll (Wine registers `.dll`, `.txt` and others not at all or without an icon; only values the prefix lacks are added, and the names that Wine gives in English in every language become XP's), Windows Help's files (`*.hlp`, for "What's This?" in the dialogs; Wine patch U0124 shows them) and this fork's [Linux columns](#linux-columns-in-xps-folder-windows-xp-explorerhelperslinuxcolsc), [Open in Linux Terminal](#open-in-linux-terminal-sessionlinux-launchc), [Mount for disc images](#disc-images-sessioniso-mountc), [network drives](#network-drives-and-browsing-xp-explorerhelperslunaticnpc-sessionnet-connectc) and [folder sharing](#sharing-folders-xp-explorerhelperslunaticsharec-sessionsmb-sharec), with the code in `w4w/internal/extras` and `w4w/internal/xpprefix`. The colour schemes of Display Properties (New Schemes), which XP creates at the first logon, are built by `w4w/internal/xpschemes` from the ISO's HIVEDEF.INF and themeui.dll. When they change, raise its `Version` and setup.sh installs them again; for the help pages alone it copies the files without that (`--if-needed`). XP's DirectPlay (`assets/directplay`) replaces Wine's for 32-bit programs, since Wine's cannot create a session and does not do IPX ([plans/ipx.md](../plans/ipx.md)) |

## How the XP shell runs

- XP's `explorer.exe` is placed as `C:\xp\xp-explorer.exe`, a separate process from Wine's own explorer (which manages the desktop).
- XP's shell32, browseui, shdocvw, shlwapi, comctl32 and others are made native, through AppDefaults, **only for the
  xp-explorer.exe process**. Other Wine apps keep Wine's DLLs.
- Most Wine patches only take effect when the environment variable `WIN4WINE_EXTERNAL_SHELL` is set (the opt-in; [patches.md](patches.md)).
- The prefix is 64-bit (WoW64) and XP's DLLs go in `syswow64`. The XP shell's COM registrations are written on the 32-bit side only.
- Upstream also ran ReactOS's and Windows 7's shells this way, each in its own prefix. LunaticOS removed them; their Wine patches
  are still in the series but only act with `WIN4WINE_SHELL=reactos` or `win7`, which nothing sets ([patches.md](patches.md)).

## The WM (`bridge-wm/wm.c`)

An X11 window manager in C (libxcb), which `bridge-wm/build.sh` builds as `.local/bridge/wm`. It draws no frames itself (it does not
reparent). A Python version (`wm.py`, python-xlib) behaved the same until 2026-12-06, when it was retired as upstream win4wine did; it
spent about 5 ms of an Atom N550's CPU on each step of a window drag, wm.c under a fifth of that. `tests/wm_steps.py` compares the
WM's state at each step with the record of the time both gave the same (`tests/wm_steps.txt`, see [development.md](development.md)).
When the WM ends during a session, the supervisor starts it again. At its start it takes over the windows that are shown, those the
WM before it minimized (WM_STATE Iconic) and the proxy's hidden frames, which come back with their windows; a Linux window that was
fitted into its frame (`_NET_FRAME_EXTENTS`) is not placed again. A WM that ends three times within a minute ends the session. It:

- Tells apart XP's desktop (Progman), the taskbar (Shell_TrayWnd), the Start menu (DV2ControlHost), proxy frames, ordinary Wine windows
  and Linux windows by the `_WIN4WINE_CLASS` and `_WIN4WINE_HWND` that Wine's X11 driver sets (patch 0025).
- Keeps the desktop at the bottom and the taskbar and Start menu on top. A top-level WorkerW is not treated as the desktop: XP's and
  Windows 7's "Show Desktop" minimizes the windows, moves the desktop icons into a WorkerW and raises that above the windows (checked on
  real hardware). That WorkerW covers the screen, so Wine puts it in full screen, but it stays below the taskbar; Alt+F4 on it opens
  "Turn off computer" as on the desktop, since closing it would take the icons with it. Win32 topmost windows
  (`_NET_WM_STATE_ABOVE`) and the windows they own go above the taskbar. Among themselves they keep the order
  their program asked for (the XP logo screen saver's logo is a topmost window over its topmost black one), and above the lock
  screen all of a screen saver's windows go, in that order.
- Gives full screen (`_NET_WM_STATE_FULLSCREEN`): a Linux window that asks for it (or maps with it) covers, without a border, the
  monitor it was on before (the RandR monitor it overlaps most, or the nearest; one made with `xrandr --setmonitor` counts as
  one), and leaves it for the rectangle it had. Its XP frame stays at that rectangle under it (the geometry the WM publishes gives the proxy that
  one), so its taskbar button stays, and frame moves, the proxy's `geometry` commands and the window's own requests do not move it
  meanwhile; maximizing or restoring it then changes only the rectangle it returns to. Wine sizes its own full screen windows. As on
  XP, the active full screen window (Linux or Wine), with the windows it owns, covers the taskbar; topmost windows stay above it.
- Builds the work area (`_NET_WORKAREA`) from the taskbar's position, and each monitor's own in `_GTK_WORKAREAS_D0`, so that the
  taskbar takes room on its own monitor only. A maximized Linux window covers the work area of the monitor it is on. Linux windows
  on a monitor that is gone move to the nearest one that is there.
- Activates windows on click. Clicking the desktop or the taskbar gives it the keyboard.
  A window clicked while the Start menu or the taskbar has the keyboard stays the active one: Explorer asks for its taskbar as it closes
  the menu, and the WM declines that until the user does something else, for a second at most.
  A window that appears gets the keyboard, unless it maps with `_NET_WM_USER_TIME` 0: Wine sets that for a window it
  shows without activation (mshtml's tooltips, which Wine manages), and the WM then only raises it.
  Windows owned by a raised window (`WM_TRANSIENT_FOR`; modal dialogs and the like) are kept above it, as in Windows.
  When the active window is closed or minimized, the keyboard goes to the owner of a dialog that closed, else to the topmost window
  still shown, the one used last (as XP activates the next window in its Z-order), or else to XP's desktop.
- Keeps each Linux window's frame (the proxy's window) just below that window and moves them together ("XP frames for Linux windows" below).
- Takes Alt+Tab, the Windows key, Ctrl+Esc, Ctrl+Alt+Del and Ctrl+Shift+Esc and passes them to the XP shell, and Print Screen for the
  clipboard, and a laptop's special keys ("Keyboard" below).
- Keeps a screen saver that covers the screen above every window, and when it or the lock screen comes up, ends the open menus of Wine's
  programs (`_WIN4WINE_END_MENU`, Wine patch L0128) and the Start menu, as a menu holds the mouse.
- Asks for the lock screen on Win+L, keeps its window (`_WIN4WINE_LOCK`) above everything but a screen saver, and gives the keyboard
  back to the window that had it when the screen is unlocked ("Screen savers and the lock screen" below).
- Reads `_MOTIF_WM_HINTS`: a Linux window that asks for no decorations, because it draws its own title bar (GTK's header bars) or wants
  none, gets no XP frame, as XP leaves programs with their own frame alone (Winamp). It keeps its stand-in window, whose non-client area
  is empty (`WM_NCCALCSIZE` in the proxy), so the taskbar, Alt+Tab, Show Desktop and window snapping treat it as any other window.
- Drags and sizes a Linux window when its program asks for it (`_NET_WM_MOVERESIZE`), as Firefox, GTK, Qt and Chromium do for a title
  bar they draw themselves. Firefox does not move at all without it. Wine's windows keep Win32's own loop (Wine patch L0056).
- Automatically redirects Wine's windows (except proxy frames) with Composite, so the X server keeps their contents (`composite` in
  `session.json`, default `true`). When moving or closing a window uncovers a Wine window, the X server shows its contents as they were,
  so it never shows black until that window's process repaints (Wine makes the background of its X windows black). Linux windows repaint
  quickly by themselves, and Linux windows and frames change size often (a redirected window re-creates its image at every resize), so
  they are not redirected. Frames are redirected only while they move, though (and put back when the size changes): at every drag step
  the Linux window, which moves first, covered the frame's leading edge, the frame could not copy that edge when it moved, and it showed
  black until Wine repainted (about 5 ms); this was noticeable with Windows 7's thick borders. There are no effects such as shadows or
  transparency.

The WM does not wake periodically. It wakes on X events, inotify on the IPC directory and signals, and writes only files whose contents
changed. It remembers window positions and titles from X events to cut down on round trips to X. A window drag brings an X event per
step; moving a Wine window does not re-check the files, and when only a Linux window's position changed only the geometry is published (`geometry/` below).

Wine windows get no frame and no stand-in. Wine decides the size of its own maximized windows (patch 0031).

## The proxy (`bridge-wm/proxy.c`)

A Win32 process running on Wine. For each Linux window it creates a Win32 window (a stand-in) of class `Win4WineProxy`.

- XP's taskbar treats the stand-in as an ordinary Win32 window (title, minimized state, icon, shell hook notifications).
- The stand-in has `WS_OVERLAPPEDWINDOW`, and Wine draws an XP (Luna) frame on it. The WM stacks it just below the Linux window, so the
  Linux window appears to have an XP frame.
- Actions on the frame's buttons and on the taskbar (minimize, maximize, close, move) are passed to the WM in command files.
- Shell hooks (HSHELL_WINDOWCREATED and so on) are sent by the proxy to the recipients that Wine patch 0026 recorded.
- It does not wake periodically. It wakes on change notifications of the IPC directory, on the WM's geometry channel (a thread of its
  own reads `geometry/changes.fifo`) and on Win32 WinEvents (foreground, minimize,
  window creation and destruction, title changes).
- In the XP session, a thread of its own follows XP's input languages (`HKCU\Keyboard Layout`) and runs
  `.local/bridge/keyboard apply` (`session/keyboard.c`) after each change, which sets the XKB layout. It gets the program's path
  as the proxy's second argument.
- Once, just after it starts, it sends the taskbar a `WM_SIZE` of its current size, so that the XP shell lays out its children itself.

## IPC (files between the WM, the proxy, the tray and the notification brokers)

Each session gets a directory under `$XDG_RUNTIME_DIR` that only the user can read (0700). Files are written as a temporary file in the
same directory and then renamed, so readers never see a half-written file. Each is written only when its contents change.

| File | Writer → reader | Contents |
|---|---|---|
| `windows.tsv` | WM → proxy | The list of Linux windows. One line per window: `XID(hex) TAB minimized(0/1) TAB active(0/1) TAB decorated(0/1/3) TAB title` (decorated: 0 when it asks for no XP frame, 3 for a frame that keeps its size, with a grey maximize button, when `_MOTIF_WM_HINTS` allows neither resizing nor maximizing; a dialog hidden with its minimized owner is not minimized: 0) |
| `owners.tsv` | WM → proxy | The owner of each owned (transient) Linux window in `windows.tsv`: `XID TAB OWNER-XID`. Written before `windows.tsv` |
| `pids.tsv` | WM → proxy | The process of each Linux window, which Task Manager's "Go To Process" selects: `XID TAB PID`, 0 when it is not known. As the X server knows it (X-Resource), else `_NET_WM_PID` of a program on this computer. The proxy keeps it in the frame's property `Win4WineUnixPid`. Written before `windows.tsv` |
| `programs.tsv` | WM → proxy | The program of each Linux window, for the taskbar's groups: `XID TAB NAME` (["The taskbar's groups"](#the-taskbars-groups-of-linux-windows)). Written before `windows.tsv`; labwc does not write it |
| `geometry/text.shm`, `geometry/changes.fifo` | WM → proxy | The geometry of the Linux windows, one line each: `XID x y width height maximized(0/1) workarea-x workarea-y workarea-width workarea-height` (the position of the Linux window's contents). `text.shm` (256 KB) holds `W4WGEO1`, a NUL, a 32-bit sequence and a 32-bit length, then the lines; the WM writes them under a sequence lock (the sequence is odd while it writes) and then a byte into the FIFO `changes.fifo`. The proxy maps the file, and a thread of its own reads the FIFO: the FIFO is synchronous, so Wine reads it with `read()` and `poll()` in the proxy, without wineserver. Until 2026-12-16 the WM renamed `geometry.tsv` in every step of a move, and each rename reached the proxy as a completion of its directory watch: a SIGUSR1 from wineserver and seven requests (plans/gui-costs.md, task 15). The directory (0700) is made as `geometry.new` and renamed, so the proxy, told of `geometry`, finds both files; it is a directory of its own because a kernel may report each write to a FIFO as a change of the directory it is in (Linux 7.0 does not; older ones were not tried). Both stay when the WM ends, for the next one |
| `geometry.tsv` | labwc → proxy | The same lines as a file, written by labwc (Wayland) and `tools/eeepc/miniwm.c`; the proxy reads it when there is no `geometry/`. The X11 WM removes one left over |
| `frames.tsv` | proxy → WM | `HWND XID left right top bottom maximized minimized border-x border-y` (the size of the frame's margins) |
| `PID-NUMBER.cmd` | proxy → WM | `activate`, `minimize`, `close`, `maximize`, `restore` and an XID, or `geometry XID x y width height`, or `switch XID`, or `kill XID PID` ("End Now" for a Linux window: SIGKILL to its process, if the X server still names PID for that window; never a Wine window's, PID 1, the WM or its parent). The WM reads each process's files in number order. `geometry` comes only for a frame that Win32 moved (a caption drag, Cascade Windows), not for one the WM moved with its client: the proxy checks the frame against the WM's geometry before it sends one |
| `switch.tsv` | WM → proxy | Alt+Tab state: `number tab-count state` (state: o = showing, c = confirmed, x = cancelled) |
| `shellkeys.tsv` | WM → proxy | The Windows key and Ctrl+Esc pressed over a Linux window: `windows VK...` (100 added to VK when Shift is held) or `ctrl-escape`. Also `alt-f4` (on the desktop) and `ctrl-alt-del`. Each key adds a line, and the proxy reads the lines it has not read yet |
| `icon-XID.argb` | WM → proxy | A Linux window's icon ("Icons" below) |
| `tray.tsv`, `tray-ID.argb`, `menu-ID.tsv` | tray → proxy | Tray icons ("Tray icons" below) |
| `tray-ids.tsv` | tray → proxy | `ID TAB PID TAB Id TAB IconName` per StatusNotifierItem: the process and names a notification is matched with ("Notifications" below) |
| `notify.tsv`, `notify-ID.argb`, `notify-ID.actions` | notify → proxy | Linux notifications ("Notifications" below) |
| `notify-in/*.notify` | proxy → notify | A balloon clicked, an action chosen, a balloon ended. `notify-in` (0700) is the notification host's own inbox, made by whichever of the two starts first, as `tray-in`: the host watches only it (the PR watched the whole IPC directory) |
| `supervisor.pid` | supervisor → tray, notify | The supervisor's PID: the tray and notification hosts end with it (a pidfd), and a new tray host tells from it whether the session of an old one still exists |
| `tray-in/*.tray`, `tray-in/tray-size` | proxy → tray | Clicks on tray icons and menu choices, and the notification area's icon size. `tray-in` (0700) is the tray host's own inbox, made by whichever of the two starts first: the host watches only it, so the WM's and the proxy's other files do not wake it (until 2026-12-16, `geometry.tsv` in every step of a move) |
| `lock-in/lock-request` | WM (Win+L), the permission prompt (Win+L) and Wine's LockWorkStation → supervisor | `lock`; the supervisor removes it and locks the screen. `lock-in` (0700) is a directory of its own, made by the supervisor's screen guard when it starts, so that the supervisor does not wake for the other files (until 2026-12-15 it watched the whole IPC directory and woke about 200 times a second while a window moved) |
| `lock` | supervisor | There while the screen is locked |
| `proxy.lock` | proxy | While the proxy runs it holds the first byte with LockFile. The WM checks the proxy is alive with F_GETLK |
| `hung.tsv` | WM → proxy | Wine windows that have not answered a ping for a second: `XID TAB HWND TAB closes TAB active` ("Programs that do not answer" below). Also a Linux window that was asked to close and does not answer its ping, with HWND 0 |
| `ghosts.tsv` | proxy → WM | The ghost windows and the windows they stand for: `GHOST-HWND HWND` (hexadecimal), written before a ghost shows |

## XP frames for Linux windows

1. When the WM writes a Linux window into `windows.tsv`, the proxy creates its stand-in.
2. The proxy writes the stand-in's frame margins (measured with the public APIs GetWindowRect and GetClientRect) into `frames.tsv`.
3. The WM pairs the frame's X window with the Linux window through `_WIN4WINE_HWND` and the HWND in `frames.tsv`, and stacks the frame
   just below the Linux window. The margins are also published as `_NET_FRAME_EXTENTS`.
4. Dragging the frame's title bar or corners moves the frame through ordinary Win32 handling (Wine's move loop). In the same pass in
   which the WM receives the frame's move request, it also moves the Linux window to the position and size worked out from the margins
   (it moves the Linux window first, so the empty area inside the frame is never visible). The proxy writes no `geometry` command during
   the loop, only once when it ends, for the case the WM could not follow yet (a window that was maximized when the drag began). Late
   commands for a position the WM already matched are ignored.
   When the Linux window moves itself (dragging a GTK header bar, for instance), the WM likewise moves the frame in the pass that
   handles that request, and redirects it as in a drag. Wine receives the X window's new position just as when another WM moves
   it. The WM then publishes the geometry, after a round trip to X, so that Wine has the frame's ConfigureNotify before the proxy
   wakes; the proxy lets Wine take it (`GetQueueStatus(QS_POSTMESSAGE)`, driver events only) and then checks the frame's
   position. Before 2026-12-16 the proxy usually looked first, placed the frame once more, and Wine's configure request came
   back to the WM.

- A new Linux window waits for its frame before it shows, as XP shows a window complete. While the proxy runs (it holds a lock on
  `proxy.lock`), the WM does not map the window at its map request but lists it in `windows.tsv` at once. When `frames.tsv` gives the
  frame's margins, the WM places the window while it is still unmapped, moves the frame around it, and maps both in the same pass.
  A window whose frame has not come after a second (a proxy that restarts or is stuck) shows without it and gets it later. A window
  that asks for full screen shows at once. Mapped at once, a window showed bare for the round trip (about 300 ms on the EeePC), and
  then jumped to its cascade position.
- When a window first gets a frame and has no requested position, it is placed at the next cascade position, as in XP. One with a
  fixed size stays inside the work area there, as the user cannot make it smaller. A window with a
  requested position is corrected so its title bar does not leave the work area.
- To maximize, the proxy really maximizes the stand-in with `ShowWindow(SW_MAXIMIZE)`, and the WM sizes the Linux window to "the work
  area minus the frame's margins" (as in XP, the outer border goes off screen).
- Minimizing hides the frame and the window together.
- The WM maps and hides frames itself, and their `WM_STATE` says what it does with them: Normal while shown, Iconic while hidden
  with their minimized window. winex11 waits for that answer to each of its requests for a frame (map, iconify, withdraw), and
  while it waits, the frame's thread ignores `_NET_ACTIVE_WINDOW`. Without it, a minimized frame stayed Win32's foreground
  window and took the keys meant for the window below. A frame that Win32 minimizes or restores (the taskbar and Alt+Tab act on
  the frame) takes its Linux window along; a frame that Wine withdraws stays unmapped until Wine maps it again.
- The frame looks active only while the Linux window has the X keyboard ("active" in `windows.tsv`). The proxy switches the frame's look
  directly with `WM_NCACTIVATE`: like Windows, Wine refuses SetForegroundWindow from a process that did not receive the last input,
  and input goes to the Linux window, so the stand-in often cannot become the Win32 foreground window.
  As in XP, Luna frames too are drawn by their `WM_NCACTIVATE` state rather than by which window is in the foreground (patch 0069).
- Transient (dialog) Linux windows get a frame owned by their owner's frame, as XP's owned windows: no taskbar button, no Alt+Tab
  entry, only a close button. The proxy creates them after their owners' frames (`owners.tsv`); one whose owner has no frame gets an
  ordinary frame. They keep the place they mapped at instead of cascading. Ones larger than the work area (GTK's file chooser on a
  small screen) are shrunk to fit it, and ones with no requested position (GTK 4) are centred on their parent.
- A minimized Linux window's dialogs (and theirs) are hidden with it and come back above it when it is restored, as XP hides a
  minimized window's owned windows. They are not minimized themselves: no Iconic `WM_STATE`, `0` in `windows.tsv`'s minimized
  column, and their frames stay Normal for Wine; the WM only unmaps the dialog and its frame. A program that activates or maps
  such a dialog brings its owner back with it; a dialog whose owner goes is shown again. Wine's own windows are left to Wine.

## The taskbar's groups of Linux windows

XP's taskbar groups the buttons of one program, and names the group ("3 xterm") and draws its icon from the program's file. It reads that
file's path from the window's process, which for every Linux window is the proxy: they all were "proxy".

- The WM writes each Linux window's program to `programs.tsv`: the name of the process that its `_NET_WM_PID` names (`/proc/PID/comm`, in full
  where the kernel cut it after 15 bytes). Without a PID that is a process of this user on this computer (old X programs such as `xclock`
  tell none, a sandbox's or a remote client's is another machine's or namespace's) it is `WM_CLASS`'s instance name.
- The proxy keeps for each program a copy of its own loader entry with the path `C:\xp\linux-programs\NAME.exe`, and points the frame's property
  `Win4WineProgram` to it. That file is no program: it holds the icon of the program's window in `.ico` format, which XP's shell takes
  for the group's button (an empty file, with XP's icon of a program, while the window has none).
- Wine patch L0080 lets the taskbar's process read that entry instead of the proxy's.
- The name is looked up when the frame is made; a window that tells its PID only later stays in the group of its `WM_CLASS`.

## Programs that do not answer (`bridge-wm/hung.c`)

A Wine thread draws, moves, raises and activates its windows itself. One that hangs leaves them where they are, and with them
whatever waited for it: XP's taskbar switched windows with `SwitchToThisWindow`, which waited for the window's thread, and the
proxy shared the foreground thread's input to pass Win32's foreground rule, so its activations waited too. A thread that hangs
while it drags a window or has a menu open also keeps X's grab of the mouse, so no click reached anything else. Patch 0200 makes
`SwitchToThisWindow` ask without waiting, and the proxy no longer shares any thread's input.

The hung window itself gets what XP gives it: a **ghost**, a window of class `Ghost` in its place with its frame, its last
picture (from the X server, which keeps the windows' contents) and "(Not Responding)" in its title, which can be moved,
minimized and closed. Closing it asks with XP's **End Program** dialog, XP's own template and texts (`winsrv.dll` from the XP
files, in `C:\xp\tray`; extraction group `tray`): End Now ends the program's process. When the program answers again, its window
comes back where the ghost was and the ghost goes. The shell's own windows and the proxy's are never ended: XP's "locked by the
system" message answers instead, as the supervisor would start Wine anew without the shell and end every program.

- **Noticing:** the WM pings a Wine window (`_NET_WM_PING`, which Wine answers from the thread's message loop) when it activates
  it (a click, Alt+Tab, the taskbar) and when it asks it to close. A window that has not answered after a second goes into
  `hung.tsv` until it does; the WM wakes for that second only. The proxy's thread for hung windows then asks
  `IsHungAppWindow` (no look at its messages for 5 seconds, what Task Manager says too) every half second, for at most 30
  seconds while it is not hung. Nothing is polled while all programs answer. A window dragged or with a menu open is watched
  from `EVENT_SYSTEM_MOVESIZESTART` and `EVENT_SYSTEM_MENUSTART` (patch 0201) until its loop ends, once a second.
- **Replacing:** the proxy writes `ghosts.tsv` before it shows the ghost. The WM maps the ghost just above the window, hides the
  window, the windows it owns and what its thread shows without the WM (menus: a window that is not viewable loses its grab),
  and gives the ghost the keyboard if the window had it. Wine gives each thread an X connection, so a thread's windows are
  those with the same resource base. The taskbar keeps the button where it was (`HSHELL_WINDOWREPLACING`, then
  `HSHELL_WINDOWREPLACED`), and Alt+Tab lists the ghost instead of the window.
- **The end:** the window's answer to the ping ends it in the WM, which shows the windows again at the ghost's place (or
  minimizes the window if the ghost was minimized); the proxy then removes the ghost. A program that ends takes its window along
  and the ghost goes.
- **"End Program" without a ghost:** windows without a title bar (a game in full screen) get no ghost, but Alt+F4 on them,
  "Close" on their taskbar button and Task Manager's End Task (`EndTask`, patch 0200) show the dialog once they hang. A
  program that answers but has not closed 5 seconds after `EndTask` gets the dialog with XP's "waiting for a response from you".
- **Linux windows:** the frame is the proxy's own window, which always answers. End Task and "Close" on the taskbar button ask the window to
  close, as the frame's close button does. The WM pings a Linux window that it asks to close, if the window knows `_NET_WM_PING`, and lists
  one that leaves the ping for a second in `hung.tsv`. The dialog shows for a listed window, and for one that is still there after 5 seconds.
  "End Now" has the WM end the window's process (`kill XID PID`, with the frame's `Win4WineUnixPid`). A window whose process is not known is
  refused like the shell's own. `proxy.exe` is never ended.
- The ghost's icon is the window's X icon, which the WM writes as for Linux windows: other processes cannot get a window's
  Win32 icon without asking it.

## A dragged border (Wine U0148)

While the mouse drags a border or corner of a Windows program's window, the screen shows the window in the size where the pointer is,
at most every 12 ms, and the program gets a new size only when it is done with the last one. In between the window is its last painted picture: the
frame, the caption's buttons and the scroll bars at the new edges, and in the middle the row and the column with the fewest changes repeated
or left out. The program does not notice any of it.

- During the drag the window is override-redirect, so the window manager is not asked. Place, size, shape and picture change under one grab of
  the X server. The last rectangle goes through the window manager again.
- A program that chooses its size itself (`WM_SIZING`, `WM_WINDOWPOSCHANGING`), or hides its window meanwhile, gets each step one by one, as before.
- Linux windows are not concerned: their frames are the WM's and the proxy's. Nor are layered and scaled windows, and Xwayland.

**Off switch:** the DWORD `LiveBorder` = 0 in `HKCU\Software\win4wine` brings back the old way from the next drag on, without a new
logon: `win4wine-wine reg add 'HKCU\Software\win4wine' /v LiveBorder /t REG_DWORD /d 0 /f`, and `reg delete ... /v LiveBorder /f` to undo it.
`tools/eeepc/resizebench.py TITLE` measures both.

## Icons

- A Linux window's icon is read from `_NET_WM_ICON` (or, failing that, the pixmap in `WM_HINTS`) and written to `icon-XID.argb`.
  The format is `W4I1`, width and height (32-bit, little endian), then straight ARGB pixels. The proxy builds an HICON from it.
- XP's taskbar reads the icons of other processes' windows with `WM_GETICON` and `GetClassLongPtr`. Wine does not allow cross-process
  reads, so patch 0028, with the opt-in only, registers the icon's pixels with the wineserver so they can be read.

## Keyboard

- **Alt+Tab**: while Alt is held the WM grabs the keyboard and writes `switch.tsv`. The proxy draws XP's switcher window, and on
  confirmation sends `switch XID`; the WM activates that window. If the proxy is not running, the WM cycles through windows itself.
  As on XP, windows related by ownership share one entry, the first of them that shows: an application with a modal dialog is
  listed and choosing it activates the dialog, and a dialog whose owners are hidden (a file's properties, Run) is listed although it
  has no taskbar button. Tool windows and dialogs beside their visible owner have no entry of their own.
- **Ctrl+Alt+Del** and **Ctrl+Shift+Esc** are always the WM's, whichever window has the keyboard: on Windows it is the system's, and nothing in Wine
  acts on it. As XP with the classic logon, the proxy opens Task Manager, or brings the running one forward. It is XP's own
  `taskmgr.exe` (Wine's, where the extracted files are older than that). Wine lists the Linux processes for it and ends them (U0082, U0083;
  not those that the session needs), and a Linux window's `GetWindowThreadProcessId` is its program there (U0086, `pids.tsv`).
- **A laptop's special keys** (`hotkeys[]` in `wm.c`): the WM grabs `XF86TouchpadToggle`, `XF86Display`, `XF86DisplayOff` and `XF86WLAN` and
  starts `.local/bridge/hotkey ACTION` (`session/hotkey.c`); `XF86Launch1` (Task Manager on the Eee PC) goes the way of Ctrl+Alt+Del.
  - `touchpad` runs `settings touchpad`, which turns libinput's Send Events Mode of all touchpads off or on. It is not recorded, so that
    nobody logs on without a touchpad.
  - `display` runs `settings display-next`: the laptop's own screen, the same picture on both (the largest mode that all have), side by
    side, the other one only, and round again. It is not recorded in `displays.json` either.
  - `screen-off` turns the screen off with DPMS, which any input ends. It stays until a second after that, holding a lock: the press that
    lights the screen would otherwise turn it off again. DPMS and its times are left as they were.
  - `wlan` changes nothing, as the kernel has switched the radio already: it reads rfkill and says how it is now.
  - What they say is a notification to the XP shell (`session/notify.c`), with XP's own icons (main.cpl, desk.cpl, netshell.dll). All share
    one notification ID: XP shows balloons of different icons one after the other, 10 s each, so the third press would be answered
    half a minute late.
- **Print Screen and Alt+Print Screen** copy the screen, or the active window (a Linux window with its XP frame), to the clipboard
  as on Windows. The WM grabs Print on every keycode that has it, starts `.local/bridge/screenshot` (`session/screenshot.c`,
  `--window XID` with Alt) and replays the key, so Wine still gets `VK_SNAPSHOT`. The helper takes the picture with X and owns
  the `CLIPBOARD` selection until another program takes it, offering `image/png` and `image/bmp` (large ones with INCR); Wine's
  clipboard gives Win32 programs `CF_DIB` and `CF_BITMAP` from them, so XP's Paint pastes it.
- **The Windows key and Ctrl+Esc**: when a Wine window has focus they go straight to Wine (patch 0029 opens the Start menu, and Wine
  handles hotkeys such as Win+R). When a Linux window has focus, the WM takes the keys until the Windows key is released, adds them
  as a line to `shellkeys.tsv`, and the proxy feeds them to Wine with `SendInput`.
- **Window snapping (only with `window_snap`)**: the proxy takes Win+←/→/↑/↓ with `RegisterHotKey` and snaps the foreground window (or,
  if a Linux window has focus, its frame) to the left or right half of the work area, or maximizes, restores or minimizes it. The proxy
  remembers the position from before the snap and returns to it on Win+↓ or the opposite Win+arrow. In the X11 session it learns of title
  bar drags from EVENT_SYSTEM_MOVESIZESTART/END sent by Wine's move loop (patch 0038); when the pointer is at the screen's left, right or
  top edge it shows the target with the same hatched outline as XP's drag frame, and snaps on release. Snapped windows are marked with
  `Win4WineSnapRestore`, and when one is pulled away by a drag Wine restores its size. Dragging the title bar of a maximized window also
  makes Wine restore its size and keep moving it (with `WIN4WINE_WINDOW_SNAP=1`).
  In the Wayland session labwc drags normal-sized windows, so `wayland/session.sh` writes an `rc.xml` with labwc's snapping enabled into
  the IPC directory and uses it. Only labwc remembers which windows are snapped. The proxy asks labwc to handle Win+arrow with the
  commands `snap HWND side` and `unsnap HWND`, and learns which windows are snapped from `tiled.tsv`. During a drag labwc writes the
  target into `snapping.tsv`, and the proxy shows it with the same hatched outline as on X11.

## Tray icons (`bridge-wm/tray.c`)

A resident program in C (GIO, GdkPixbuf, libxcb), built as `.local/bridge/tray`. Until 2026-12-06 it was `tray.py`, which behaved
the same (upstream win4wine rewrote it). `tests/tray_host.py` checks it with StatusNotifierItem and XEmbed icons of its own.

- **StatusNotifierItem**: owns `org.kde.StatusNotifierWatcher` on the session bus and writes registered icons to `tray.tsv` and
  `tray-ID.argb`. Context menus are read from `com.canonical.dbusmenu` and written to `menu-ID.tsv`.
  If another watcher exists it does nothing.
- **XEmbed**: if there is no other X tray it owns `_NET_SYSTEM_TRAY_S0`, puts the icon windows into an off-screen container and reads
  their images with Composite. Clicks are injected as real presses with XTest.
- The proxy shows the icons in XP's notification area with `Shell_NotifyIconW`. That they arrive in a form XP's Explorer can read is
  thanks to patch 0034. Clicks and menu choices come back as `*.tray` files in `tray-in/`, the host's inbox, with the icon size
  in `tray-in/tray-size`; the host watches nothing else (until 2026-12-15 it watched the whole IPC directory and woke 37 to 62
  times a second while a window moved).
- libappindicator registers its item by object path (`/org/ayatana/NotificationItem/...`); the host then takes the sender's
  unique name with that path. For each item it also writes the application's process (`GetConnectionUnixProcessID`) and the
  item's `Id` and `IconName` to `tray-ids.tsv`, so that the proxy can put a notification on the sending application's icon.
- A host left by a session that ended without stopping it keeps the watcher name, and the next session's icons would go nowhere.
  If the name's owner is our own tray program and its session is gone (nobody holds its `proxy.lock`, the process in its
  `supervisor.pid` is gone), the new host ends it, takes the name and registers the items it had. Another desktop's watcher, or
  a session that still runs, keeps the name. `tests/tray_takeover.py` checks both.

## Notifications (`session/notify.c`)

A resident program in C (GIO, GdkPixbuf), built as `.local/bridge/notify`, from upstream PR #45 ([plans/notifications.md](../plans/notifications.md)).
It owns `org.freedesktop.Notifications` on the session bus and has the proxy show Linux programs' notifications as XP's balloons.
`tests/notifications.py` checks it on a private bus, `tests/notification-balloon.c` the balloons on Wine.

- **Notify**: the app name, summary, body, icons, actions, urgency and timeout go to `notify.tsv` (one line per notification,
  oldest first: `ID TAB SEQ TAB TIMEOUT TAB FLAGS TAB PID TAB APP TAB TITLE TAB BODY TAB DESKTOP`; FLAGS has `a` actions, `e`
  critical, `l` low, `s` silent), the application's icon (`app_icon`, `desktop-entry`, else the notification's image,
  `image-data`, `image-path`) to `notify-ID.argb` (32x32 W4I1), for a temporary icon, and the actions to
  `notify-ID.actions` (all but `default`, with their indexes). Markup is reduced to text, whitespace to single spaces.
  `replaces_id` keeps the ID with a new SEQ. At most 32 are kept. No `persistence`: there is no list of past ones.
- **Balloons**: the proxy shows one at a time with `Shell_NotifyIconW(NIF_INFO)`. If a tray icon belongs to the sender (same
  process, else `desktop-entry`, `Id`, `IconName` or the tooltip), the balloon comes from that icon; else from a temporary
  icon with the application's icon. Urgency picks the balloon's icon (info, none, error). XP keeps a balloon 10 to 30 s.
  The proxy reads `notify.tsv` when it changes, on its own (not a whole pass, which costs about 9 ms on the Atom), and
  `tray-ids.tsv` only when a notification is about to show; the hosts' icons, actions and temporary files (`*.tmp-notify`,
  `*.tmp-tray`) bring no pass at all.
- **How long**: a notification lasts as long as its balloon. notify.c has no timers; XP shows a balloon 10 to 30 s
  (`expire_timeout` within that, `-1` 10 s, `0` 30 s), counts that time only while the user is active and holds a balloon
  back while the user is idle, so a notification that comes while nobody is there waits for them. The proxy's own guard
  against a lost callback starts at `NIN_BALLOONSHOW` (the balloon's time + 30 s).
- **Answers**: come back as `*.notify` files in `notify-in/`, the host's inbox, which is all it watches; notify.c sends
  `ActionInvoked` and `NotificationClosed` (1 expired, 2 dismissed, 3 closed by `CloseNotification`). A click on the
  balloon (or the temporary icon) invokes `default` if the sender offers it, else only dismisses. The balloon's end,
  timed out or closed with its X, expires the notification, also one with timeout 0. XP reports any press on an icon whose
  balloon shows as a balloon click, before the press: the proxy waits 200 ms for a right button, which instead opens the
  temporary icon's menu of the other actions (a menu closed without a choice dismisses), or an application's own icon's
  menu, and dismisses the notification.
- If another daemon owns the name (another desktop), it does nothing.
- It and the tray host end with the session's supervisor (`session/session-watch.h`): a pidfd on the process in
  `supervisor.pid` quits them when it ends, also by a crash or SIGKILL, and neither starts for a supervisor that has ended.
  An event, not a timer: the PR polled every 5 s, which woke both while idle. At a log off the supervisor ends them itself.

## The session (`session/supervisor.c`)

- Startup order: XP's logon screen → WM (waited for until it sets `_NET_SUPPORTING_WM_CHECK`, at most 3 s) → tray → notify → fcitx5 →
  updating the prefix (`w4w stage`), with the keyboard layout (`.local/bridge/keyboard apply`, `session/keyboard.c`) set beside it; both end before
  the shell starts → proxy → the XP shell. An IBus that the login started (im-config) is ended before fcitx5 starts: fcitx5 would
  end it itself, but only when it is ready, and both use the processor until then. No Wine starts before the shell, except by `w4w stage` to update the prefix after a
  new Wine (or to write the user folders' registry values when they change, below), and it stops that one: Wine's desktop
  process keeps the environment of the program that started it.
- **The user folders are the Linux ones** (`w4w stage`, `w4w/internal/stage/userdirs.go`, [plan](../plans/xdg-folders.md)):
  before each session the profile's Desktop, Documents, Pictures, Music, Videos and Downloads become links to the XDG user
  folders (`~/Desktop`, `~/Pictures` …, from `~/.config/user-dirs.dirs`, which `xdg-user-dirs-update` writes when it is
  missing). Wine makes such a link only when it creates the profile folder. A real folder's files move over first, only
  when no name is in both; nothing is overwritten. Templates and Public stay XP's. `StageFolders` marks the linked Pictures
  and Music with XP's `desktop.ini`, and My Pictures, My Music and My Video point into My Documents (`H:\Pictures` …, the
  home folder), as on XP, so that XP names them "My Pictures" there and shows Picture Tasks; one `regedit` import when
  these values change (`.xp-shell-folders` in the prefix).
- Once the taskbar is up, the screen saver and lock screen, the permission prompt's agent and the USB sticks start at once. The
  rest waits, so that the desktop is usable sooner: the Linux apps' Start menu after 5 s, network drives after 10 s, Samba after
  12 s and My Network Places after 15 s. The Start menu's most used programs are XP's own list: `w4w extras` registers the
  shortcut handlers under `HKCR\.lnk\ShellEx` that it reads a shortcut's target through. A shell that stops before then takes the plan with it, and the next one plans it again.
- When an installer changes PATH, the shell makes its environment anew from the registry. Wine's ntdll (U0029) then keeps the
  session's variables, whose names the supervisor lists in `WIN4WINE_SESSION_VARIABLES`; without them the tray's icons turned
  black and the Run dialog started nothing until the next logon.
- The session counts as started once the taskbar appears. If the XP shell or the proxy crashes, Wine is stopped and started again.
  After 3 failures in 120 seconds it starts Wine's standard explorer and xterm in a separate prefix that uses no XP DLLs (for recovery).
  `WIN4WINE_EXTERNAL_SHELL` and `WIN4WINE_SHELL` are removed then, giving a plain Wine on which the patches' changes do not take effect.
- At XP's log off and shut down Wine's `wineboot` first asks the Windows programs that show windows, with the desktop still there (patch
  U0087): one may ask whether to save, and "Cancel" keeps the session. A program that does not respond gets XP's "End Program" (L0123).
  When all have agreed, the request goes to a file (patch 0024), the supervisor shows the log off screen and ends the session.
  Linux programs are not asked: they get SIGTERM (below).
  Shut down and restart run `shutdown_command` and `reboot_command` from `session.json`.
- At the end of a session, after Wine and its own helpers, the supervisor sends SIGTERM to every other process of logind's login
  session (`session/logoff.c`) and waits at most 5 s, while the X server is still there: XP ends every program at a log off. A
  Linux program that left its process group would otherwise only go when the X server does (Redshift's icon did, and left its
  `redshift` behind at each log off). A program meant to outlive the session belongs in a systemd user service. Nothing is
  ended unless the session is X11, the supervisor comes from its first process and draws on its display (not over ssh, from a
  terminal or on the bench), nor on Wayland, nor when it shuts the computer down. `~/.xsession-errors` names what was ended.
- Environment: the session's Wine goes first in the `PATH` of Wine and of Linux apps. The Japanese input variables (`XMODIFIERS` and
  others), the font settings (`linux_font`'s fontconfig), the DPI settings ("DPI" below) and the cursor theme are set as well.
  The variables for Wine programs (the prefix, opt-ins such as `WIN4WINE_EXTERNAL_SHELL`, `WINEDLLOVERRIDES`, the locale) are put
  together by `session/shells.c`, which both the supervisor and `win4wine-wine` (`session/wine.c`, installed into
  `~/.local/bin`) use, so Windows programs
  started from outside the session look and behave as in the session (without the opt-in they get Wine's standard look). Inside the
  session, plain `wine` is started.
  `WIN4WINE_FOLDER_SHELL` names XP's explorer: Wine's `explorer.exe` (`explorer C:\path`, `start C:\`) hands the folders it opens
  to the shell's window (0090), and `control` and `control printers` open XP's Control Panel and Printers and Faxes (0210).
- The supervisor is a C program of a few MB, like the helpers it starts, and reaps each child as it ends.
- It does not wake periodically (only while waiting for the taskbar at startup does it check once a second). Logs go to
  `~/.local/state/win4wine/`; at each start the previous one becomes `*.log.1`. Wine logs only errors by default
  (`WINEDEBUG=+timestamp,fixme-all`, inherited by every Windows program in the session). To investigate, choose Wine channels with
  `"debug"` in `session.json` (e.g. `"+timestamp,+seh,+loaddll"`).

## Screen savers and the lock screen (`session/screen.c`)

Only in the XP shell's X11 session. The supervisor starts it once the shell is up, and sleeps on its pipes and processes with
everything else: nothing polls, so an idle machine is not woken up.

- **Settings**: XP's own, from Display Properties' Screen Saver tab: `ScreenSaveActive`, `ScreenSaveTimeOut`, `SCRNSAVE.EXE`
  and `ScreenSaverIsSecure` in `HKCU\Control Panel\Desktop`. The supervisor reads them from the prefix's `user.reg` and watches it
  with inotify (the wineserver writes it within half a minute of a change). Wine patch 0158 makes "active" the user's setting
  instead of the X server's blanking timer. XP's tab writes `SCRNSAVE.EXE` to `system.ini` and reads it from the registry;
  `w4w extras` sets up Windows' `IniFileMapping` for that entry, so that both are the registry.
- **Idle time**: `session/idle-watch.c` (built as `.local/bridge/idle-watch`) sets XSync alarms on the server's `IDLETIME` counter
  and writes `idle` and `active`. It turns the X server's own blanking off and sets the monitor's DPMS off time (from Power
  Options, or `dpms` in `session.json` while the prefix has no power scheme), and reports `sleep` after the scheme's standby time. Players that call `XResetScreenSaver` (mpv, VLC, and Wine's dinput for a joystick) hold the screen saver off.
- **The screen saver** is the chosen `.scr` run with `/s`. The path the tab stores names `system32`, which for that 32-bit program
  is `syswow64`; the supervisor translates it. One that ends by itself is not started again until the user has been active.
- **The lock screen** (`greeter/xp-lock.c`, built as `.local/bridge/xp-lock`; in Python until 2026-12-06) is XP's Welcome screen as Fast User Switching shows it: the session's user with "N
  programs running" (the X windows that would have a taskbar button). It is an override-redirect window that holds the keyboard
  and pointer grabs; PAM checks the password (`/etc/pam.d/win4wine-lock`, installed by `greeter/install.sh`; without that file the
  session does not lock). It is started when:
  - **Win+L**: XP's Explorer does not register it (a `+relay` trace of `RegisterHotKey`), so the WM does, writes `lock-in/lock-request`
    and passes the key on; patch 0159 keeps it from Windows programs.
  - **LockWorkStation** (patch 0159), e.g. `rundll32.exe user32.dll,LockWorkStation`.
  - **A screen saver starts with "On resume, password protect"**: the lock screen waits below the screen saver without the grabs,
    and takes them when the screen saver's window goes. Within 5 seconds of its start, no password is asked for (XP's grace period).
  - **logind** (`session/logind-watch.c`): the session's `Lock` signal (`loginctl lock-session`), and before sleep (a closed lid),
    which it delays with an inhibitor until the screen is locked (`lock_on_suspend`).
- **One lock screen waits** (`--standby`), started with the guard and again after each unlock: starting one and its first
  drawing take about 2 s on the EeePC. It loads the XP files, draws the screen once off screen and waits for `start` on its
  stdin. It holds no X connection while it waits, so nothing wakes it, and it reads the keyboard layout, the screen's size and
  the number of programs when it locks. If it dies, a lock screen is started when one is asked for.
- The supervisor and the lock screen talk over its stdin and stdout (`session/screen.c` lists the words). While the screen is
  locked a screen saver may start over it: the lock screen lets go of the grabs and takes them back when it ends.
- A lock screen that dies without unlocking (exit status 0) is started again. One that fails three times without ever locking is
  given up, so that a broken one does not restart for ever.

## Administrator permission (`session/polkit-agent.c`, `greeter/permission.c`)

When something on the Linux side needs administrator rights through polkit (XP's User Accounts, `pkexec`, `systemctl` and
other D-Bus services), the desktop fades to XP's grey and a dialog in XP's look says which program wants to do what, and
asks for an administrator's password ([plans/uac.md](../plans/uac.md)). Only in the XP shell's X11 session.

```text
program ─► polkitd ─► session/polkit-agent.c ─► greeter/permission.c ─► polkit-agent-helper-1 ─► PAM
             ▲         (Gio, one at a time)      (fades, draws, asks)       (setuid root)         │
             └─────────────────────── "this user has proven who they are" ◄───────────────────────┘
supervisor (session/screen.c) ─► the agent: "hide" before the lock screen or a screen saver, "show" after it
```

- **Who decides**: polkit takes an approval only from its own setuid helper, which has PAM check the password. Our agent and
  prompt only pass on text: nothing of ours decides that somebody is an administrator. So it always asks for a password; there
  is no click-only "Continue". Windows programs get no rights from it, as Wine runs them as the user.
- **The agent** registers for the login session, takes calls from polkitd's own bus name only, shows one prompt at a time
  (further requests wait, for 120 s at most) and ends one that polkit cancels. Its log (`polkit.log`) names the action, the
  program and the outcome, never polkit's cookie or message.
- **The prompt** (`.local/bridge/xp-permission`; `greeter/permission-xp.c` draws it with `greeter/luna.c`) is a process per
  request, drawn with cairo from the user's XP files (credui's banner of keys, Luna's frame, buttons and fields, Tahoma; the
  title and the shield are ours). Its window is above everything (`_WIN4WINE_LOCK`) and it holds the keyboard and the
  pointer; the password box takes input only while it has both. The password goes into the helper's stdin and nowhere else. polkit's texts may come from any program: they are drawn as plain text, without control
  and bidirectional characters, cut to fit. It ends by itself after 120 s without input, on a change of the screen's size and
  when a lock screen shows.
- **The lock screen and the screen saver come first.** Two windows must never read a password at once: the supervisor has the
  agent end its prompt before either shows, and kills the agent's process group if that takes more than 2 s, so a fault there
  never keeps the screen from locking. The agent that is started again stays hidden until the screen is free. As the prompt
  holds the keyboard, the WM does not see Win+L: the prompt handles it, cancels and writes `lock-in/lock-request` itself.
- **What it protects against**: people at the machine who do not know a password. **Not** programs that already run as the
  user: on X11 they can read the keyboard, send keys and draw a dialog that looks like this one. Vista's secure desktop has
  no counterpart here, and `sudo` in a terminal has the same limits.
- **One prompt for a wizard**: XP's User Accounts shares one permission among its changes ([below](#accounts-xp-explorerhelperslunaticaccountsc-sessionaccountc-sessionaccount-rootc)).
- **What must not ask**: what the session does by itself, with nobody to answer, tells polkit so (`--no-ask-password` for
  `systemctl`, `--no-user-interaction` for `udisksctl`), including the power commands that run as the session ends.

## XP's settings dialogs set up Linux (`session/settings.c`)

- The shell's settings are made in Windows' own dialogs wherever possible: the real Control Panel items from the user's XP
  media (`w4w extract`'s group `settings`, `w4w extras`), whose changes Wine hands to Linux. As they come through
  Windows APIs, any program that sets them the same way reaches Linux too.
- The helper `session/settings.c` (`.local/bridge/settings`) is named by `WIN4WINE_SETTINGS` (`session/shells.c`); only processes with it change the Linux
  system. It asks systemd's services, and polkit asks for the administrator's password through the session's agent (the XP-style
  prompt, "Administrator permission" above).
- Date and Time (XP's timedate.cpl): a change of the clock (`SetLocalTime` and the others, two seconds or more) and of the time
  zone (`SetTimeZoneInformation`, `SetDynamicTimeZoneInformation`) goes from Wine (0220) to the helper, and systemd-timedated
  makes it. Windows' zone keys become IANA names through the Unicode CLDR table (`session/windows-zones.h`). Running Windows
  programs notice a changed `/etc/localtime` and show the new zone's time.
- The zones' names in the prefix are rewritten from Wine's English ones to the prefix language's (`prefix/tz-names.c`, built
  by `bridge-wm/build.sh`), because XP's page finds the current zone by its name. The map's regions (MapID) come from the
  user's HIVESFT.INF; a zone XP did not have takes the MapID of an XP zone with the same offset from UTC.
- Mouse and Keyboard (XP's main.cpl, with devmgr.dll for the Hardware tabs): the pointer speed, "Enhance pointer precision",
  the button swap and the key repeat's delay and rate go from Wine (0221) to the helper, only the value that changed (the key repeat's two together). On X it sets libinput's properties
  (xinput) and xset; on Wayland it rewrites labwc's rc.xml (the session's copy, `WIN4WINE_LABWC_RC`) and sends SIGHUP. Linux
  programs get the same settings. At each logon the supervisor applies the prefix's registry values the same way
  (`settings input-prefix`).
  - **The Scrolling tab of Mouse Properties is an addition** (upstream win4wine's): "Tap to click" for touchpads and the scrolling direction, for touchpads and
    mice apart. `linuxscroll.dll` (`xp-explorer/helpers/linuxscroll.c`) is registered under `Controls Folder\Mouse\shellex\PropertySheetHandlers` by
    `w4w extras`, and XP's main.cpl loads the page. Its values are `TapToClick`, `NaturalScrollTouchpad` and `NaturalScrollMouse` (DWORD) in
    `HKCU\Software\win4wine\Input`, only those that were changed; `settings scroll` sets libinput's properties. A device that can tap is a touchpad. Without a
    value the scrolling direction stays as Linux has it (`xorg.conf.d`), but taps click: libinput has them off. Touchpads with the synaptics driver have
    none of these properties.
  - **Linux's own changes are read back**: before the pages read them, `linuxscroll.dll` gives Windows the speed, precision and button swap that X's devices
    have now (`settings scroll-status`), not written to the registry. Devices that differ among themselves are left out. XP's slider has 11 steps; a speed
    between two of them shows as the nearest and stays as it is.
  - **A device connected later** gets what was applied last (`$XDG_RUNTIME_DIR/win4wine-input-UID.last`): the supervisor sees it (XInput 2,
    HierarchyChanged) and runs `settings input-again`.

  The Hardware tabs list the Linux mice and keyboards (`/proc/bus/input/devices`) as devices with the hardware IDs Windows
  gives them (patch 0242: a PS/2 port is "PS/2 Compatible Mouse" or "Standard 101/102-Key or Microsoft Natural PS/2
  Keyboard", USB is "HID-compliant mouse" or "HID Keyboard Device"). Their driver's name, date and version come from XP's own
  msmouse.inf, keyboard.inf and input.inf, which `w4w extras` puts in `C:\windows\inf\win4wine`, outside Wine's own driver
  search, and the classes' icons from XP's setupapi.dll in `C:\xp\res`. Unlike a real XP, the devices cannot be disabled,
  Update Driver and Roll Back Driver have no driver to change to, and Uninstall comes back from the Linux device at the next
  look.
  The Pointers tab's schemes are ACCESSOR.INF's `MousePoint` component (the schemes and their cursors in
  `C:\windows\Cursors`, installed by `w4w/internal/xpcomponents`); a scheme chosen there changes the pointers of running
  programs at once (patch 0241). XP's Windows Default has empty values, which keep the session's X cursor theme.
- Power Options (XP's powercfg.cpl and batmeter.dll): the schemes are XP's, from the user's HIVEDEF.INF and HIVESFT.INF
  (`w4w extras`); Wine 0222 keeps them in the registry as XP does. The session (`session/screen.c`) gives idle-watch the
  chosen scheme's "Turn off monitor" and "System standby" times: the X server's DPMS turns the monitor off, and standby is
  `systemctl suspend` (`hibernate` for hibernation), before which logind has the screen locked. On batteries the battery
  values apply (decided when the scheme changes). Without a scheme, `session.json`'s `dpms` holds and the system does not
  sleep. Standby and hibernation are offered only where Linux can do them (`/sys/power/state`, and swap for hibernation).
  XP's Turn Off Computer's Stand By also asks logind. Not passed on: "Prompt for password when computer resumes from
  standby" (the session locks after a suspend as `lock_on_suspend` says), the Hibernate tab's time after standby, and power
  settings in the Wayland session (idle-watch does not run there).
- Sounds and Audio Devices and Volume Control (XP's mmsys.cpl with mmdriver.inf, and sndvol32.exe): Wine plays through
  PulseAudio (or PipeWire's pipewire-pulse) and makes the devices' volume (`IAudioEndpointVolume`) the PulseAudio sink's and
  source's volume and mute (0223). In the XP session winmm's mixer master is that volume too, and a change made elsewhere
  moves the sliders. "Place volume icon in the taskbar" shows and hides the icon as XP does, through a message to the
  `SystemTray_Main` window (xptray.exe) and `systray.exe 4` (`xp-explorer/helpers/systray.c`), and keeps it in HKCU's
  `Applets\SysTray` `Services`. The volume icon's double click and "Adjust Audio Properties" open XP's Volume Control and
  Sounds and Audio Devices (the power icon's "Adjust Power Properties" XP's Power Options). Not passed on: the default
  Recording and MIDI devices, Speaker Settings, and Volume Control's balance (Linux keeps its left-right ratio).
- The sound scheme's own sounds: the supervisor plays them with `playsound.exe` (`session/playsound.c`). Every logon plays the
  startup sound (`SystemStart`) and every log off, shut down or restart the shut down sound (`SystemExit`). XP plays
  `WindowsLogon` and `WindowsLogoff` at most logons and log offs; we never do (the user's choice). Message boxes and
  `MessageBeep` play the scheme's sound of their type (`SystemHand` and the others) instead of the X bell (0230).
- Display Properties (XP's desk.cpl): Wine sets a mode through XRandR and XP asks "Do you want to keep these settings?". A
  mode kept (`CDS_UPDATEREGISTRY`) goes from Wine (0224) to the helper, which records the X outputs' modes, rates and places in
  `displays.json` in the session's state directory; at the next X11 logon the supervisor sets them again with `xrandr`
  (`settings display-restore`, before the Welcome screen), as XP starts in the mode it saved. Before that the session probes the
  outputs: after the X server's reset at logon an output has no EDID property until a probe, and Wine, which does not probe,
  counted the monitor as one without EDID (Default_Monitor). Outputs that are gone or lack
  the mode keep theirs, and a monitor without a record goes to the right of the others when it would lie partly over them.
  An output's rotation is recorded too; one made from Linux at log off (`settings display-logoff`). A mode change drops the work area set before, as on Windows, so that XP's desktop fills the screen
  again after it shrank and grew. The DPI under Advanced goes where XP keeps it, HKLM's hardware profile's `LogPixels`, and
  applies from the next logon ("Restart now?" restarts Linux; logging off and on is enough). Its list comes from
  `C:\windows\inf\font.inf`'s `[Font Sizes]`, so `w4w extras` writes LunaticOS's own font.inf and layout.inf (no font
  files: Wine picks its system fonts by the DPI), whose section deletes the user's value (HKCU) so that HKLM's is used.
  `w4w display --dpi` writes both. Not passed on: resolutions in the Wayland session (Wine only emulates the mode;
  `session.json`'s `outputs` decide), and the Adapter and Monitor tabs under Advanced (refresh rates).
- Monitors plugged in or out during an X11 session: X only reports them, so the supervisor watches RandR's output changes and runs
  `settings display-hotplug` a second after the last one. A new monitor is lit as it was before it was unplugged, else as
  recorded in `displays.json`, else to the right of the others. One that is gone is turned off, the others move to the top left
  and one of them becomes the primary one. The last one is never turned off. If only a laptop's own screen is left, and it was dark or
  showed the same picture as the monitor, it is lit in its own mode.
- System Properties (XP's sysdm.cpl, with netid.dll for the Computer Name tab): a new computer name goes from Wine (0225)
  to the helper and systemd-hostnamed (its static host name, which a DHCP host name does not override). Linux takes letters,
  digits and hyphens only; for other names XP says the name is not valid. `/etc/hosts` keeps the old name, and
  libnss-myhostname (`scripts/setup.sh`) resolves the new one. The computer description is Linux's "pretty" host name. Not
  passed on: the workgroup (not given to Samba's `workgroup`), Hardware Profiles (shows a broken registry), Driver Signing and
  Windows Update (open nothing), Device Manager (XP's snap-in for it is not installed), and Startup and Recovery (no boot.ini, XP's page
  stays grey).
- A network connection's Properties (XP's netshell.dll General page, and netcfgx.dll's Internet Protocol (TCP/IP)
  Properties with Advanced TCP/IP Settings' IP Settings and DNS): the tray helper (`xp-explorer/helpers/netprops.c`, part of
  xptray.exe) shows the dialogs from the user's XP files and reads and writes the NetworkManager profile's IPv4 settings
  through the helper (`settings ipv4-get`, `ipv4-set`): DHCP or a manual address, subnet mask and default gateways, DNS
  servers, the connection's DNS suffix and the metric (gateways after the first become default routes). As on XP, TCP/IP's OK
  keeps nothing yet; closing the connection's Properties makes the change, with XP's checks and messages (netcfgx.dll's
  strings). The active device takes it at once (`nmcli device reapply`, else the connection comes up again). polkit asks for
  the password as the system's rules say (Debian does not ask members of the sudo group). The items' names come from XP's
  network INFs. It opens from the network flyout's Properties and the status sheet's Properties. Not passed on: the items'
  check boxes, Install, Uninstall, Configure, "Show icon in notification area when connected", TCP/IP's Alternate
  Configuration, WINS and Options, the DNS settings for all connections (suffix search, DNS registration), the wireless
  connection's Wireless Networks tab, and IPv6.
- Internet Time: Wine's own w32time.dll and Windows Time service (0226) stand for the Linux NTP client. At each start it takes
  the Linux settings (whether timedated synchronizes, timesyncd's server, the last synchronization and the poll interval) and
  turns Linux's NTP on or off when the page changes it (`settings ntp-status`, `ntp on|off`, `ntp-sync`; one polkit
  request). Update Now restarts systemd-timesyncd. Another server is not passed on to Linux.
- A time set by hand in Date and Time while Linux synchronizes: systemd-timedated would refuse, as synchronization would turn
  the clock back. The helper (`settings time`) turns Linux's synchronization off first and then sets the time (and turns it
  on again if the time could not be set); Wine (0227) then sets the service's `Type` to NoSync, so Internet Time shows
  synchronization off from then on. polkit asks twice (two separate actions).

## The Start menu of Linux apps (`session/linux-apps.c`)

- Reads the XDG `applications` desktop entries and puts a shortcut for each app to show into the prefix's common Programs folder.
  Names get ` (Linux)` appended, and apps are put into XP folders (Accessories, Internet and so on) by their Categories.
- Shortcuts point to `linux-launch.exe` (`session/linux-launch.c`), which starts the Linux program through `/usr/bin/env`.
  Icons are made into .ico files from the icon theme.
- What it created is recorded in `C:\xp\linux-apps\state.json`, and only the entries of apps that disappeared are cleaned up. During the
  session it watches with inotify and follows packages being installed and removed. The session starts it 5 s after the taskbar:
  the menu keeps its entries between sessions, and what changed since the last one comes in then.
- XP's "Internet" and "E-mail" come from here too ([plan](../plans/default-programs.md)): every shown program that opens `https` or
  `mailto` is entered under `HKLM\Software\Clients` by `linux-clients.exe` (`session/linux-clients.c`), and the standard ones follow Linux's
  defaults, as the watch also follows `~/.config/mimeapps.list`. `clients.tsv` beside `state.json` holds what XP was told last, so Wine starts
  only for a change. The other way, a thread of the proxy waits for `HKCU\Software\Clients` (Customize Start Menu) and runs
  `linux-apps PREFIX --choose browser|mail KEY`, which sets Linux's default. A Windows mail program that was chosen stays until Linux's
  default changes.

## Send To and "E-mail this file" (`xp-explorer/helpers/lunaticmapi.c`, `session/compose-mail.c`)

XP's own `sendmail.dll` and `mydocs.dll` serve "Desktop (create shortcut)", "Mail Recipient" and "My Documents" in Send To, and "E-mail this
file" in the task pane ([plan](../plans/send-to.md)). `w4w extras` registers them and makes the entries once
(`w4w/internal/extras/sendto.go`).

- For a mail, `sendmail.dll` loads the Simple MAPI DLL of the standard mail program. `linux-clients.exe` enters `lunaticmapi.dll` as that of every
  Linux one, so "E-mail" in the Start menu decides, and a Windows program such as Outlook keeps its own (Wine L0110: also through
  `mapi32.dll`, which other programs use).
- `lunaticmapi.dll` finds the files again whose names the ANSI code page changed, writes a request file and starts `compose-mail`. That opens a
  new message in the program: Thunderbird with `-compose`, others with a `mailto` link and `attach=`.
- File names go through no shell and are not in the log. Nothing is sent without the user.

## My Network Places (`session/network-places.c`, `session/network-shortcuts.c`)

XP's own My Network Places lists the devices on the local network as plain shortcuts in the user's `Network Shortcuts`
folder, which the folder shows and follows while it is open. The supervisor starts the watch, `session/network-places.c`, once
the shell is up (XP shell). It follows Avahi, SSDP and the interfaces, and on a change (after 3 s, 10 s at most) runs
`.local/bridge/network-shortcuts --write` (`session/network-shortcuts.c`) with the services as JSON lines; that program writes the shortcuts and `computers.txt` and
ends (only the C watch stays; until 2026-12-06 the Python program did it all).

| Announced | Shortcut | A double click |
|---|---|---|
| `_http._tcp`, `_https._tcp`; a UPnP device with a presentation URL | Web page on NAME | `C:\xp\bin\iexplore.exe` opens the Linux browser |
| `_ipp._tcp`, `_ipps._tcp`, `_printer._tcp`, `_pdl-datastream._tcp`; a UPnP printer | Printer on NAME | its web page; without one, "not accessible" |
| `_ssh._tcp`, `_sftp-ssh._tcp` (with `ssh` and a terminal installed) | SSH on NAME | a terminal running `ssh` |
| `_sftp-ssh._tcp`, `_webdav._tcp`, `_webdavs._tcp`, `_ftp._tcp`, `_nfs._tcp` | Files on NAME, with the protocol where there are several | XP's folder of [the server](#servers-that-are-not-smb), such as `\\HOST@SSL\DavWWWRoot\dav` |
| `_smb._tcp` (beside whatever else it offers) | NAME | XP's folder of `\\HOST`, its [shares](#browsing) |
| `_workstation._tcp`, a UPnP device without a page, and nothing else | NAME | XP's "\\NAME is not accessible" (`linux-launch.exe --unreachable`) |

- **Sources**: Avahi's D-Bus API for mDNS (needs `avahi-daemon`; without it only UPnP is shown), IPv4, without this machine's
  own services. For UPnP it listens for SSDP `NOTIFY` on 239.255.255.250:1900 and sends an `M-SEARCH` at start, when the
  machine's addresses change (netlink) and every 10 minutes, then reads each root device's description.
- **A device** is what shares an address or a host name. Its name is the UPnP friendly name, else the mDNS host name. One page
  announced twice is one shortcut, and of the same page over http and https the http one stays.
- **Departures**: mDNS removals, SSDP `byebye` and an expired `max-age` take effect after a grace period (60 s). After a
  change of addresses, UPnP devices that do not answer again go too.
- **Writing**: changes are collected for 3 s (at most 10) and written by one `linux-links.exe` run, since each starts Wine.
  Removing a file needs no Wine; Explorer notices it. It runs as `network-links.exe`, a copy whose `shell32` is XP's
  (`w4w extras`): a shortcut to `\\HOST` that Wine's `shell32` made opens nothing.
- **Computers with shares** are also listed in `C:\xp\network-places\computers.txt`, a line of name and comment each, for
  the network provider's workgroup. The name is the announced host name where that is a plain one, else the address; the
  comment is the name of the service where it says more (a Mac's "Anna's MacBook"). `web.txt`, `sftp.txt`, `ftp.txt` and `nfs.txt`
  list the file servers for the other providers, with the announced folder (TXT `path`) as a third field. An NFS server without
  one is left out, since its exports cannot be listed; WebDAV without encryption is, where the same folder is offered with it. The
  shortcut of a server's first folder has the UNC name as its target; one to a deeper folder is `linux-launch.exe --open-folder`.
- **Only its own files** are touched: they are listed in `C:\xp\network-places\state.json` before they are written, and a
  name the user already has gets ` (2)`. All of them are removed at start and at the session's end, so that none stay behind
  from a crash or another network.
- **Announcements are not trusted**: only private and link-local addresses count; names lose control, formatting and file name
  characters; URLs are rebuilt from the announced address (http or https, percent encoded), and a UPnP or printer page gets the
  device's own address whatever host it names; SSH gets the address after `--`, never the name; an SSDP location must be on
  the sender's own address; a description is read with a time and
  size limit, without redirects, and refused if it has a DTD. The numbers of devices tracked and shortcuts shown are capped.
- **Settings**: `network_places` in session.json: `false`, or `{"show": ["web", "printer", "files", "ssh", "computer"], "limit": 30,
  "grace": 60}`.
- **Grouping**: XP puts every shortcut under "Unspecified", and its folder has no Type column (what was tried:
  [plans/network-places.md](../plans/network-places.md#grouping-and-columns)). Shares are not listed there themselves: a
  computer's shortcut opens them ([Browsing](#browsing)).
- XP's `HIVESFT.INF` also adds a namespace item whose class nothing here registers, an item without a name; the prefix leaves
  it out (`w4w/internal/xpprefix`).

## Linux columns in XP's folder windows (`xp-explorer/helpers/linuxcols.c`)

XP's Explorer can show **Linux Permissions** (`-rwsr-xr-x`), **Linux Owner**, **Linux Group** and **Linux Path** as columns in
Details view (right click on the column header, or View → Choose Details), and the same four in the **Details** section of the
task pane. Wine's own shell32 does not use column handlers, so only XP's Explorer has them. It only reads.

- **The handler** is a 32-bit in-process COM server, `C:\xp\bin\linuxcols.dll`, with `IColumnProvider`, listed under
  `HKCR\Folder\shellex\ColumnHandlers`. `w4w extras` copies and registers it. The DLL's second class is the context menu
  handler of [Open in Linux Terminal](#open-in-linux-terminal-sessionlinux-launchc).
- **Mode, user and group** come from `NtQueryInformationByName` with `FileStatLxInformation` (Wine patch 0160): a path conversion
  and `lstat()`. A symbolic link shows itself (`l`, its own owner), as `ls -l` does. Without the patch only the path is filled in.
  Names are read from `\\?\unix\etc\passwd` and `group`, again when they change; users only NSS knows show as numbers.
- **No item is opened.** `wine_get_unix_file_name` opens the file in the wineserver, so it is asked only for a drive's root
  (it returns the resolved directory), and the rest of the path is appended in the folder window's spelling. Items under
  `/proc` and `/run/user/*/gvfs` are left empty. (Wine hides `/dev`, `/proc` and `/sys` from folder listings anyway.)
- **Filled in the background** (`SHCOLSTATE_SLOW`): XP's own task asks from its thread, for the visible rows, and again after
  scrolling or F5. Nothing wakes afterwards. Sorting by one of these columns asks for every item on the view's thread.
- **The Details section** reads a property list from the value `Details` of the item's type; `w4w extras` sets it on `*` and
  `Directory`. XP reads a property ID only after a space (`{FMTID} 6`; after a comma it takes 0), and it shows a property it
  does not know without a name. So the handler has the four columns twice: the second set is hidden (`SHCOLSTATE_HIDDEN`,
  not in the column menus), and its values carry the name (`Owner: root`). The path there has zero width spaces after `/`, `_`,
  `-` and `.`, and in long runs, where the narrow pane can wrap it.
- **To see XP's calls** (the columns' and the menu's): `HKCU\Software\win4wine\LinuxColumns`, DWORD `Debug` = 1, and
  `"debug": "warn+seh"` in `session.json` (Wine prints `OutputDebugString` on the `seh` channel).

## Linux programs in the Command Prompt (`session/lx.c`, `session/lx-run.c`)

`lx PROGRAM` in XP's `cmd.exe` runs a Linux program there ([plans/lx.md](../plans/lx.md)). `w4w extras` puts `lx.exe` and `lx-run` into
the system directory, where `cmd.exe` finds `lx` by its name.

- **Two halves**, joined by a loopback connection: Wine hands a Linux program neither its consoles nor its pipes, but it does hand it sockets.
  `lx.exe` has the Windows side's console, files and pipes, `lx-run` starts the program and waits for it. They talk in frames (`session/lx.h`).
- **What is the console for `lx.exe` is a pseudo-terminal for the program**, everything else a pipe, for input, output and errors each.
  The pseudo-terminal echoes, edits lines and turns Ctrl+C into a signal; `lx.exe` passes single keys on and never waits in
  `ReadConsole`, as a read left behind takes the next line from `cmd.exe`.
- **When the program ends**, keys that it did not read go back to the console, and `lx.exe` ends with its exit code: 127 for a program that does not
  exist, `STATUS_CONTROL_C_EXIT` after Ctrl+C, at which `cmd.exe` offers to end a batch file.
- `TERM` is `dumb`: Wine's console shows escape sequences as signs.

## Linux programs from Run and from .desktop files (`xp-explorer/helpers/linuxrun.c`, `session/linux-apps.c`)

**Start » Run** starts a Linux program by its name (`firefox`, `ls -la`) when Windows has nothing of that name.

- **The hook** is an `IShellExecuteHook`, the 32-bit `C:\xp\bin\linuxrun.dll`, listed under `ShellExecuteHooks` by `w4w extras`. The shell
  asks it before it starts anything. It takes only a plain name, without a drive, folder or protocol, and only after a look for a file in
  the current folder, a program in the search path and one under `App Paths`. It works in the shell's process alone, so what
  `ShellExecute` answers to other programs stays as it is.
- **The start** is `linux-launch.exe --run`, which has `linux-apps --run` find the program (`C:\xp\linux-apps\run-command`). A program that
  shows no window gets a terminal, which waits for Enter at the end. Whether it does is read from its application entry, or else from the
  libraries it needs; a script is judged by the program that it ends in (`/usr/bin/firefox` ends in `firefox-esr`). No shell reads
  the arguments. When there is no such program either, XP's own message appears.

**A double click on a `.desktop` file** starts its application: `w4w extras` gives `.desktop` the class `win4wine.desktopentry`
("Linux Application"), whose Open is `linux-launch.exe --desktop "PATH"` with `linux-apps --open` behind it. A file that is neither executable
nor one of the installed applications shows its command and asks first, with No as the default: one from the web can run anything.
`Type=Link` opens in the browser, and a file that cannot be started says why.

## Open in Linux Terminal (`session/linux-launch.c`)

Folders and drives that exist on the Linux file system offer **Open in Linux Terminal** (access key T): a Linux terminal
(`x-terminal-emulator`, else `xterm`) in that folder, with an XP frame and a taskbar button from the WM.

- **The menu item** comes from a context menu handler (`IShellExtInit` and `IContextMenu`), the second class of
  `C:\xp\bin\linuxcols.dll` (`xp-explorer/helpers/linuxcols.c`), registered by `w4w extras` under
  `ContextMenuHandlers` of `Directory`, `Drive` and `Directory\Background`. So it is on a folder or drive (in a folder window,
  the Folders tree, the desktop and the File menu), and on the background of a folder window or the desktop, for that folder.
  It starts `linux-launch.exe --terminal "PATH"`.
- **Where it is missing**: anything but one directory on a drive (a file, several items, My Computer and the other virtual
  folders), and `/proc` and `/run/user/*/gvfs`, where asking could hang the menu (the [Linux columns](#linux-columns-in-xps-folder-windows-xp-explorerhelperslinuxcolsc)'
  rule). The check opens the drive's root and asks for the folder's attributes.
- **Once per menu**: with a folder selected, XP's File menu asks the handler for the selection and then, into the same menu,
  for the window's folder, so the handler adds nothing to a menu that has its item.
- **The folder reaches the terminal as its working directory only.** Wine changes to `CreateProcess`'s current directory before
  it runs the Unix program, so no folder name is ever part of a command line or read by a shell.
- **No terminal in another directory.** The launcher shows a message box instead for: a path without a drive letter
  (`\\server\share`); a path that is not a directory; a name that ends with a dot (or the path with a space), which Wine would
  strip from the working directory; and a folder that may not be entered, where Wine would silently keep its own directory.
  The last is found by looking a name up in the folder (`FindFirstFile`): opening the folder succeeds for one that may be
  listed but not entered.
- **The environment** is the session's, without `WINEDEBUG` and `FONTCONFIG_FILE`. `WINEPREFIX`, the `PATH` with the session's
  Wine, `WIN4WINE_*` and `WINEDLLOVERRIDES` stay, so `wine notepad` typed there opens Notepad in the session with its XP frame
  (without them its frame is broken). Linux programs do not read them.
- **Copy and paste**: xterm (and `uxterm`, `lxterm`) uses only X's `PRIMARY` selection, which Wine neither reads nor sets, and sends
  Ctrl+Shift+C on as Ctrl+C. So the supervisor adds `*VT100.translations` to the X resources at logon (`session/dpi.c`):
  Ctrl+Shift+C copies to `CLIPBOARD`, Ctrl+Shift+V and Shift+Insert paste from it. Selecting text alone leaves the clipboard as it
  is, and the middle button still pastes `PRIMARY`. A user's own `XTerm*VT100.translations` (`UXTerm*` for `uxterm`) in
  `~/.Xresources` wins.

## Disc images (`session/iso-mount.c`)

A double click on an `.iso` file mounts it on the Linux side, and it becomes a CD drive in My Computer (the first free letter
from `D:`) with the disc's label. Linux does the mounting (the kernel's loop device and iso9660 or UDF driver, through
UDisks2); Wine does not read the file.

- **The association** is written by `w4w extras`: `.iso` becomes the class `win4wine.isoimage` ("Disc Image File",
  the icon [resources/iso-disc.ico](../resources/iso-disc.ico)) unless a program has given it a class of its own. Its default verb, **Mount**, runs
  `linux-launch.exe --mount-iso "PATH"`.
- **The work** is done by `C:\xp\bin\iso-mount` (`session/iso-mount.c`), which the launcher starts from beside itself with the
  Unix names of the image and of a result file. A result file, because Wine gives a Windows program neither the exit status of
  a Unix program nor its output through a pipe: the program writes `ok`, the device and the mount point, or `error` and a reason, and the launcher waits for that file
  (up to a minute) and shows an error in a message box.
- **The program** attaches the image to a loop device read-only and without partitions (`udisksctl loop-setup -r
  --no-partition-scan`; a hybrid image would otherwise become several drives) and mounts it (`udisksctl mount`, at
  `/media/USER/LABEL`). polkit allows both without a password to the user of the active local session. An image that already
  is on a loop device is not attached again, and a lock keeps two double clicks from making two drives. A file that is not a
  disc image leaves no loop device behind.
- **The drive letter** comes from Wine's own `mountmgr.sys`, which follows UDisks2: an iso9660 or UDF block device becomes a
  CD or DVD drive, and goes when the device does. `mountmgr` only follows UDisks2 if the service is there when it starts, so
  after installing `udisks2`, log off and on. The launcher asks `mountmgr` for up to 5 s which letter has the device
  (`IOCTL_MOUNTMGR_QUERY_UNIX_DRIVE`) and opens it; without one it opens the mount point through `Z:`. It starts
  `xp-explorer.exe` with the path for that: opening a folder as a document goes over DDE, which fails from another program.
  For a disc mounted just now it leaves that to [AutoPlay](#autoplay-and-autorun-xp-explorerhelpersautoplayc) when
  `xptray.exe` runs; without it, it waits 3.5 s first: a window asked for before Explorer has taken the new drive in is
  titled `D:\`, without the label, and its address bar stays empty.
- **Eject** is XP's own, on the drive's menu and in My Computer's task pane. XP's shell32 sends `IOCTL_DISK_EJECT_MEDIA` to
  the volume, with no lock or dismount before it, and patch 0164 makes `mountmgr` unmount the image and delete its loop device
  (`udisksctl`, which needs no password for a device the user set up). The drive goes with the device (0163 tells Explorer).
  Only loop devices that are CD or DVD drives are deleted. USB sticks and memory cards are ejected as
  [Removable drives](#removable-drives-sessionremovablepy) says. In a real CD or DVD drive UDisks2 unmounts and ejects the disc, and the
  drive keeps its letter (L0114); not while a program has the drive itself open, as one that writes a disc does.
- **Eject with a window open** (L0113): Explorer watches each folder it shows, and the wineserver keeps the folder open for that. For an unmount
  `mountmgr` has the server close such folders, if nothing else is open on the drive, and open them again when the unmount
  fails. A file or a working directory on the drive, of a Windows or a Linux program, still stops the eject;
  only the current directory of a Windows program on a disc does not, as Wine does not keep it open there. XP's shell ignores the answer for a
  CD, so `mountmgr` broadcasts `DBT_DEVICEQUERYREMOVEFAILED` and `xptray.exe` shows XP's own "is currently in use" (shell32's text).
- **Arrivals**: `mountmgr` announces a drive once, when it can be read, as a new drive (0163): Explorer adds it to My
  Computer and opens nothing; [AutoPlay](#autoplay-and-autorun-xp-explorerhelpersautoplayc) takes it from there, also for an
  image mounted from Linux, and runs its `autorun.inf` (XP's Explorer does not read it). It is listed under Safely Remove
  Hardware too. Unmounting from Linux (`udisksctl unmount`) leaves the drive with nothing in it; it goes when the loop
  device does.
- **Floppy disks' images** (`.img`, `.ima`, `.vfd`; class `win4wine.floppyimage`, icon [resources/floppy-image.ico](../resources/floppy-image.ico)) open the same way, read-only,
  as A: or B: (Wine L0028): FAT on at most 2.88 MB. `iso-mount` refuses other images, as `.img` is often a hard disk's. There is no AutoPlay for them, so the launcher opens the
  window, after 3.5 s (Explorer needs that long to know the drive). XP's menu has no Eject for A: and B:, so `linuxcols.dll` adds one for an image, which has `xptray.exe` eject it.
  Saving to one fails with "Access is denied. Make sure the disk is not full or write-protected". Each image has a device of its own, so the danger of
  [real disks](#floppy-disks) does not exist here. A third image gets no letter: its folder opens through `Z:`.
- **Images stay mounted across a log off**, like a disc left in a drive. A restart of the machine clears them.

## Removable drives (`session/removable.c`)

A USB stick or memory card becomes a **Removable Disk** in My Computer, under "Devices with Removable Storage", with its
label and XP's icon, and XP's **Eject** switches it off. Linux mounts it, at `/media/USER/LABEL`, so Linux programs see the
files too; Wine never reads the block device. Linux and Windows are linked only by what `mountmgr.sys` announces.

- **Mounting** is `session/removable.c`'s (in Python until 2026-12-06), which the supervisor starts with the XP shell
  (setting `removable`, default on). Debian's session has no automounter. It follows UDisks2's object manager on the system
  bus, so it sleeps while nothing happens, and 0.3 s after a change (2 s at most) it looks at the devices; it calls UDisks2's
  Mount, Unlock, Unmount and Lock itself. A file system of a removable drive that UDisks2 does not mark `HintIgnore` or `HintSystem` is mounted once,
  when it appears (also one that was there at logon). One that was ejected and stays (a card in a reader that cannot be
  powered off) is left alone until it goes and comes back. polkit allows mounting without a password to the active local
  session. A file system that cannot be mounted is told with `xptray.exe --not-formatted E:`. Nothing but a mount is
  asked of a stick, except of an encrypted one.
- **The drive** is Wine's: `mountmgr.sys` follows UDisks2 and gives each partition with a file system a letter, the first
  free one from `D:` (0168). It is `DRIVE_REMOVABLE`; its storage descriptor
  (`IOCTL_STORAGE_QUERY_PROPERTY`) has the bus, vendor, product and UDisks2's drive ID as the serial number. A whole disk
  with a partition table and an empty card reader get no letter. FAT and exFAT show as FAT32 with their volume serial
  number. Letters are freed with their drives (0170).
- **Eject** (0169): XP's shell locks the volume, sends it `IOCTL_STORAGE_MEDIA_REMOVAL` and `IOCTL_STORAGE_EJECT_MEDIA`;
  `mountmgr` then unmounts every partition of the drive and powers it off (`udisksctl`). A partition in use fails the
  eject, and the others are mounted again. The lock fails while anything but a watched folder is open on the drive (L0113): XP then says that it
  is in use. Its Continue asks for a dismount, which is refused as well: nothing is unmounted by force. With nothing mounted Eject does not fail: the letters go also when the drive cannot be powered
  off, is gone already, or a program holds what was detached from it. It runs in a thread of its own and keeps the drive's device until the request is
  answered: the server fails a request whose device is deleted, and XP then reported an error for a drive that was gone.
- **A drive that appears before its mount** (for under a second) has no label yet. A folder window opened or refreshed in
  that moment keeps showing "Removable Disk" until it is refreshed again.
- **Internal disks** are not added, as before: only drives UDisks2 reports as removable.

### Floppy disks

A USB floppy drive is A: (B: for a second one), "3½ Floppy" with XP's icon ([plans/floppy.md](../plans/floppy.md)). Disks are mounted as they
are put in and need no eject: UDisks2 unmounts a disk that was taken out. `removable.c` treats the drive differently from a stick:

- **UDisks2 does not say whether there is a disk**: it always reports size 0 and a `Filesystem`. A file system (`IdUsage`) means there is one.
- **A disk is mounted only once nothing uses the one before it.** The kernel keeps a disk's file system as long as a program has a file
  or its current folder on it, also after the disk was taken out, and would "mount" that same one for the next disk in the drive. What is then
  written to the new disk is lost, without an error (`tools/floppy-vm.sh` shows it). So the user's processes are searched in `/proc` for the
  device; while one is found, the disk waits, and after 3 s `xptray.exe --disk-in-use` names the program. It is looked at again each second, only while a disk waits.
- **A disk changed within one poll** (the kernel looks every 2 s) leaves the last one mounted: `removable.c` unmounts it first.
- **Mounted with `flush`, not `sync`**: written at once after a file is closed, so the copy dialog closes a little before the drive is done. Wait for its
  light. With `sync`, 192 KB took 74 s instead of 4 s on a virtual drive as slow as a floppy.
- **The drive is there without a disk.** mountmgr announces A: as the drive is plugged in (Wine L0026), and a path on it then fails with
  `ERROR_NOT_READY` (L0027: a device link `a::` in `dosdevices` without a root link `a:`), so Explorer asks for a disk.
- **`xptray.c` treats a removable A: or B: as a floppy drive.** Only the drive itself has a sound, Found New Hardware and a line in Safely Remove
  Hardware. A disk that comes or goes has none of these, and no AutoPlay.
- **Format is XP's own dialog.** XP's shell32 shows it only if it can load `diskcopy.dll` (from the XP CD, put in by `w4w extras`) and `fmifs.dll`, which formats.
  That one is ours (`xp-explorer/helpers/fmifs.c`): XP's writes to a raw volume, which Wine lacks. It runs `C:\xp\bin\floppy-format` (`session/floppy-format.c`),
  which has UDisks2 make the file system (`mkfs.fat`, package `dosfstools`) and counts the sectors written for the progress bar. Quick Format skips the zeroing.
- **Only floppy disks can be formatted.** The same menu entry is on C:, H: (the home folder), Z: (all of Linux) and sticks. The DLL passes on A: and B: only, and the helper
  then checks the device itself, whatever the letter: UDisks2 must call it a removable floppy drive and the kernel must say that the disk has at most 2.88 MB.
- **A blank disk is not offered for formatting** when it is opened, as XP did: until it is mounted, a good disk looks the same, and the user could be asked to erase it.

### Encrypted drives (LUKS)

A LUKS partition (or disk) on a removable drive is asked for with a password dialog, once per appearance; with the right
password it becomes a Removable Disk like any other, with Found New Hardware the first time, AutoPlay and Safely Remove
Hardware. Cancel leaves it locked.

- **`removable.c` asks and unlocks.** For each new locked container it runs `xptray.exe --unlock NAME BYTES` (`--quiet`
  for one that was there at logon), one at a time, and waits on its output beside UDisks2's signals. They talk in
  lines: the dialog writes `passphrase:...` for each try and reads `ok`, `wrong`, `failed`, `gone` (pulled out) or `held:PROGRAM` (below). Closing
  it without a line (exit code 1) is Cancel. The dialog stays open while unlocking ("Unlocking..."), as LUKS2's key
  derivation takes seconds on a slow computer, and a wrong password costs no new Wine process.
- **The password goes through a pipe and D-Bus only**: from the dialog's output to UDisks2's Unlock, as `keyfile_contents`,
  the bytes as they are (UTF-8, no newline). It is never in a command line (readable in `/proc`), a file or the log.
- **The dialog** is XP's "Unlock Computer" (dialog 1950 of `msgina.dll`, loaded as data from `C:\xp\native`) without the
  user name, domain and Options, with msgina's key icon and a "Show password" box of ours; a wrong password gets msgina's "The password is incorrect..."
  (string 1553) under its title "Logon Failed". Without `msgina.dll`, `xptray.rc` has a template of the same layout.
- **Sounds**: "hardware inserted" plays as the dialog opens. The dialog tells the running `xptray.exe` (`WM_UNLOCKING`)
  that the drive about to arrive is the one just unlocked, so it makes no second sound.
- **UDisks2 gives the unlocked device (`dm-N`) no drive** and so calls it a system device. `removable.c` and `mountmgr`
  (0168) both follow its `CryptoBackingDevice` and take the drive and the hints from there. Mounting it needs no password
  for the user who unlocked it. When the encrypted device goes (pulled out), `mountmgr` drops the letter; UDisks2 unmounts
  and closes the mapping itself.
- **Eject** (0169) unmounts, locks (`udisksctl lock`), then powers off: UDisks2 refuses to power off an unlocked drive.
- **Pulled out while a program uses it** (a command prompt in one of its folders is enough), the mapping cannot be closed: `dm-N` stays, on a
  device that is gone, and UDisks2 says nothing of it. `mountmgr` drops the letter as the encrypted device goes. When the stick is back, unlocking
  fails with "File exists", as the mapping's name (`luks-UUID`) is taken. UDisks2 tries to close it after each failed try, so `removable.c` tries a second time;
  if it is still there, it looks for the program in `/proc`, as for a floppy, and sends the dialog `held:PROGRAM`. The dialog names it and keeps the password for the next try.
- **At the end of the session** the supervisor stops `removable.c` after Wine, which holds files open; it unmounts and
  locks what it unlocked, so the next visitor does not find a stick open. What another program unlocked is left alone.
- **Only LUKS.** `udisksctl` passes a key file to LUKS only, so BitLocker To Go and VeraCrypt are left alone. So is what
  holds LVM or RAID inside: it unlocks, and nothing can be mounted.

### XP's hotplug UI (`xp-explorer/helpers/xptray.c`)

`xptray.exe`, which already stands in for XP's `systray.exe`, also does what XP's PnP manager and `stobject.dll` did. It
follows `WM_DEVICECHANGE` and uses Windows APIs only, so it treats sticks, cards and disc images alike. A drive is a
**stick** (real hardware) if its storage descriptor says removable media on a USB or SD bus; everything else that is
`DRIVE_CDROM` is a disc image to it.

- **Sounds**: `DeviceConnect` when a drive arrives and `DeviceDisconnect` when its letter goes, from XP's sound scheme
  (Sounds control panel), once for the partitions of one stick. Drives there at logon are silent, also
  those `removable.c` mounts just after it.
- **Found New Hardware**: for a stick seen the first time, XP's two balloons. Seen serial numbers are kept in
  `HKCU\Software\win4wine\Hotplug\Seen`.
- **Safely Remove Hardware**: the icon shows while a stick (also one that something else unmounted) or disc image is in. A click lists XP's "Safely remove USB Mass
  Storage Device - Drive(E:)" (partitions of one stick in one entry; "SD Storage Device" for a card on an SD bus, "Disc
  Image" for an image). Choosing it sends the volume `IOCTL_STORAGE_EJECT_MEDIA`, as XP's Eject does, from a thread of its
  own. A busy drive gets XP's "Problem Ejecting" message. Before it ejects, it closes the folder windows that show the drive
  (asking the shell's ShellWindows for `file:///E:/...`), as XP does: a window's change notification kept the folder open and
  UDisks2 could not unmount it. Only sticks and disc images are listed, not the computer's own CD drive (Wine 0211 reports a
  disc image's bus type as `BusTypeFileBackedVirtual`).
- **"Safe To Remove Hardware"** also after XP's own Eject: a stick that was unmounted before its letter went was ejected,
  one whose letter goes while mounted was pulled out. A card whose reader cannot be powered off stays; the balloon comes 3 s
  after it was unmounted.
- The icons and texts are XP's, from `stobject.dll`, `hotplug.dll` and `newdev.dll` in `C:\xp\tray`. It sets timers only
  while a balloon is up, so an idle session wakes it no more than before.

### AutoPlay and AutoRun (`xp-explorer/helpers/autoplay.c`)

`xptray.exe` starts `autoplay.exe E:` for each drive that arrives. XP's own AutoPlay is the Shell Hardware Detection
service (`shsvcs.dll`), which hears of drives through volume device interfaces; Wine's `mountmgr` publishes none of those, so it
would hear nothing. Ours is built to look like it.

- **AutoRun**: a disc image or CD with an `autorun.inf` runs its `open=` or `shellexecute=` line from its root, with no
  dialog. **Never from a stick or card** (anything whose media is removable on USB or SD), also not from a hybrid live
  stick that is a CD drive. A stick that presents itself as an optical drive (U3)
  counts as a CD. Shift held while the drive arrives skips AutoRun and AutoPlay.
- **The files** are looked at two folders deep, for at most 0.7 s, hidden and dot files left out. Only pictures, only music
  or only video give XP's dialog with "Always do the selected action"; anything else, or nothing, gives "This disk or device
  contains more than one type of content." A disc with nothing to play or show opens in a window.
- **The dialog** is XP's: templates 1121 and 1120 of the user's `shell32.dll`, loaded as data, with its texts and icons.
  The list is a list box drawn as XP's two-line tiles, in place of the template's list view.
- **Actions**: for pictures XP's slideshow (Picture and Fax Viewer, then F11); for music and video the program the type
  is associated with, else Windows Media Player, else `xdg-open`; "Open folder to view files"; "Take no action".
- **A window** of the drive is asked for 3.5 s after it arrived: earlier, XP's Explorer shows "E:\" without the label (on
  the bench 2.6 s were too short).
- **"Always do the selected action"** is kept where XP keeps it
  (`HKCU\...\Explorer\AutoplayHandlers\UserChosenExecuteHandlers`, one value per content type). With
  `"removable": {"forget_autoplay": true}` the session forgets it at each logon.
- **A blank disc** (`--blank`, from `xptray.exe --blank-disc D:`) has XP's dialog for a "Blank CD", with "Open writable CD folder". XP's
  shell would open D: by itself some seconds later, whatever is chosen; it asks the running object table first
  (`IQueryCancelAutoPlay`), so ours says no there for this drive. Ours asks the same table and the window in front, as XP's does:
  the CD Writing Wizard waits for a disc without an AutoPlay window over it.
- `autoplay.exe PATH [--disc]` tries a folder as a stick (or a disc).

### Writing CDs (`xp-explorer/helpers/imapi.c`, `session/disc-burn.c`)

XP's own CD Writing Wizard, the folder "Files Ready to Be Written to the CD" and "Erase this CD-RW" ([plan](../plans/disc-burning.md)).
XP's shell is only a client of the COM interface IMAPI 1, and Wine has no server for it. Ours burns with Debian's `xorriso`:

```
XP's shell ── IMAPI ──► C:\xp\bin\imapi.exe ── request ──► disc-burn ──► xorriso ──► /dev/sr0
     ▲                                                          └──────► UDisks2 (unmount, eject)
     └── WM_DEVICECHANGE ◄── xptray.exe --disc, --blank-disc, --no-disc ◄── removable (watches UDisks2)
```

- **Which drive writes** the shell finds out by itself, at logon and when a drive arrives: it lists the device interface
  `{1186654D-47B8-48B9-BEB9-7DF113AE3C67}`, which XP's driver `imapi.sys` gives to burners. Wine's `mountmgr` makes it for drives that
  UDisks2 calls writing (Wine L0101). The shell keeps the answer in the registry under the volume's GUID, so a burner's volume has a
  GUID of its own. Without a burner no server is started. `w4w stage` forgets the noted burner before each logon
  (`ForgetRecorder`): one that was missing at a logon would else be no burner when it is plugged in later.
- **The drive is there without a disc**, and stays when one comes out (Wine L0100).
- **Discs**: Wine tells programs of discs with files only. `session/removable.c` sees every change in a burner and has `xptray.exe` send
  the shell the message; 5 s later the shell asks the server what disc it is.
- **The server** starts with the first call and ends 10 s after its last client. The files are copied to `~/.cache/win4wine` first, as
  XP copies them, and only then is the disc touched.
- **`disc-burn`** checks for itself that the device is a CD drive, for the kernel and for UDisks2. It keeps the computer awake while a
  disc is written or erased, also with the lid closed (logind's `Inhibit`), and reads the disc again afterwards.
- **What waits** is in XP's place, `Local Settings\Application Data\Microsoft\CD Burning`. Files that come from the same drive letter are
  hard links there, so they need no room; the wizard's last page empties the folder. Send To, Copy and Paste, and
  dragging copy. For a drag from drive C: Wine sees to that: the shell would move the file, as the folder is on C: too, but it first asks
  the folder's `desktop.ini` for `DefaultDropEffect`, and Wine answers "copy" for this folder without such a file (Wine L0102). A drag
  with Shift moves. What a real XP does is [not verified](../plans/disc-burning.md#dragging-onto-the-cd-drive-copies).
- XP's last page says "CD software developed under license from Roxio, Inc.". That is XP's text; nothing of Roxio's writes here.

## Network drives and browsing (`xp-explorer/helpers/lunaticnp.c`, `session/net-connect.c`)

XP's **Map Network Drive** and **Disconnect Network Drive** connect `\\SERVER\share` to a letter ([plan](../plans/samba.md)),
and so folders of [WebDAV, NFS, SFTP and FTP servers](#servers-that-are-not-smb).
The dialogs are XP's own: Wine's `mpr.dll` hands them to XP's `mprui.dll` (patch 0172), which shows `netplwiz.dll`'s.

```text
XP's dialogs ─► mpr WNetAddConnection3W ─► lunaticnp.dll ─► net-connect ─► gvfs smb://SERVER/share
                                              │               └─► dosdevices/unc/SERVER/share ─► gvfs's FUSE folder
                                              └─► mountmgr: Y: ─► unc/SERVER/share, a network drive

XP's folders ─► mpr WNetOpenEnumW ─► lunaticnp.dll ─┬─► computers.txt (session/network-shortcuts.c): the workgroup
                                                    └─► net-connect ─► gvfs smb://SERVER/: its shares
```

- **The provider** is `C:\xp\bin\lunaticnp.dll`, registered as "Microsoft Windows Network" in
  `HKLM\System\CurrentControlSet\Control\NetworkProvider\Order`, before the four of the other protocols. XP's own, `ntlanman.dll`, talks to the LanMan
  redirector, which Wine does not have. Every process that loads `mpr.dll` loads it, so it imports only `kernel32`.
- **The helper** runs on the Linux side, since the shares are mounted with **gvfs** (no root; passwords go to the keyring).
  Wine gives a Linux program no standard input or exit status, so the request, with the password, is a file in
  `/run/user/UID`, deleted as soon as it is read, and the answer another. A mounted share is linked into the prefix only once
  it answers: for about 2 s after a share was unmounted, gvfs's folder gives I/O errors for a new mount of it.
- **Passwords**: an interactive connection that fails to log on asks with XP's "Connect to SERVER" dialog (Wine's `credui`),
  and "Connect using a different user name" opens XP's "Connect As" (patch 0173).
- **At logon** `xptray.exe` drops the drives whose mount is gone and reconnects those of `HKCU\Network` (patch 0171), in a
  thread of its own. If one fails, XP's "Could not reconnect all network drives" balloon says so. Opening a disconnected
  drive tries again, and a failure shows "Restoring Network Connections".
- **A computer that goes away** (switched off, out of the Wi-Fi's reach) would otherwise freeze things: every access to its
  gvfs mount blocks for 20 s before it fails. Wine looked at every drive whenever it turned a Linux path into a Windows one,
  so no program started at all (patch 0174). What touches the drive itself still blocked, 40 to 100 s a call, so
  `session/netdrive-watch.c` asks each server's port of the protocol every 5 s and takes the share's link away while they do not
  answer: calls then fail at once, XP says "Disconnected Network Drive", and the link comes back with the server. It takes
  about 15 s to notice. A server it has never reached (a name only NetBIOS resolves) is left alone.
- Linux programs see the same files, at `/run/user/UID/gvfs/smb-share:server=…,share=…`.
- Wine's `net use` only lists.

### Servers that are not SMB

The Folder box of Map Network Drive also takes `sftp://user@host/path`, `https://host/dav` (WebDAV), `ftp://host/pub` and
`nfs://host/export` ([plan](../plans/network-folders.md)). gvfs mounts them all; what differs is in two places:

- **One provider for each protocol**, as Windows has them: `lunaticnp.c` built five times (`-DPROTOCOL=`), as "Microsoft
  Windows Network", "Web Client Network" (XP's name for WebDAV), "NFS Network" (Services for UNIX's), "SFTP Network" and "FTP
  Network". Each answers for its own names only (`protocol_of`), and mpr asks the next one; Wine patch L0094 keeps the
  answer of the one that knew the name.
- **UNC names**, since Windows programs need them. WebDAV's are Windows' own, the others follow their pattern:

  | Address | UNC name |
  |---|---|
  | `https://host:8443/dav` | `\\host@SSL@8443\DavWWWRoot\dav` |
  | `http://host/dav` | `\\host\DavWWWRoot\dav` |
  | `sftp://user@host:2222/srv/files` | `\\host@SFTP@2222\srv\files` |
  | `sftp://user@host` | the user's home folder, `\\host@SFTP\home\user` |
  | `ftp://host/` | `\\host@FTP\FtpRoot` (SFTP: `SftpRoot`) |
  | `nfs://host/export` | `\\host@NFS\export` |

  Only `net-connect` translates; the providers pass on what was typed and get `unc/…` back. `HKCU\Network` keeps the UNC name
  (Wine patch L0097), as the shell names a remembered drive after it.
- **Links** in `dosdevices/unc` are as deep as the mount: an SFTP or FTP server is mounted whole, so `unc/nas@SFTP/srv` is a
  link; WebDAV and NFS serve a folder, so `unc/nas@SSL/DavWWWRoot/dav` is. Several links and drives share one mount, which
  ends with the last of them.
- **Who the server is**: an unknown SSH key, or a certificate that no known company issued, is error 1397 with its
  fingerprint. The provider asks with a "Security Alert" (No is the default) and sends the request again with `trust=` and
  that fingerprint, so nothing else can be accepted by it. Without a user to ask, at logon, the drive stays disconnected. `ssh`
  keeps its keys, and `net-connect` the certificates, in `~/.config/win4wine/trusted-certificates`. A changed SSH key is refused.
- **Entire Network** shows a network for each provider. The others than SMB have no workgroup: they hold their servers
  (`C:\xp\network-places\sftp.txt` and so on), and those the folder they announced; an SFTP server is asked for its folders.
- **The first folder stands for those below it**: XP's shell takes a server's first folder for its share and connects to that
  only (a "share" of two names in a list even crashed it when it could not be connected). But a WebDAV or NFS server may serve nothing
  there, only `DavWWWRoot\dav`. So a request for `\\nas@SSL\DavWWWRoot` connects the folders below it that `net-connect` knows: those
  that are announced and those that were connected before, which it keeps in `~/.config/win4wine/network-folders` (100 at most).
- **The user** is in that file too, since a UNC name has no place for one: a drive that reconnects at logon and a shortcut go to
  the server as the user it was connected as last, and the password box starts with that name (`op=user`). An address without
  a user is taken as it is.
- **Upper and lower case**: XP's shortcuts keep a share's path in capitals, and the shell then writes `\\Nas@ftp\ftproot`, while NFS
  and WebDAV servers tell the cases apart. `net-connect` takes the spelling of the folders it knows (`op=spell`, asked by
  `NPGetResourceInformation`). An address (`nfs://…`) goes to the server as it was typed.
- **Addresses in Run and in the address bar**: `w4w extras` registers `sftp`, `ftp`, `nfs`, `dav` and `davs` with
  `linux-launch.exe --open-folder ADDRESS`, which connects without a drive letter, asks what there is to ask, and opens the UNC
  folder. The address bar needs Wine patches L0095 and L0096 for it. `nfs://host` alone opens the list of what the server
  announced. `http(s)://` stays the browser's.

### Browsing

XP's own network folders show it all: **View workgroup computers** in My Network Places, **Entire Network → Microsoft Windows
Network → Workgroup** in the Folders tree, `\\SERVER` and `\\SERVER\share` in Run or the address bar, and **Browse** in the
Map Network Drive wizard. Wine patch 0175 passes the shell's questions to the provider.

- **The lists** are the provider's (`NPOpenEnum`): the network holds one workgroup, "Workgroup" (as Wine's
  `NetGetJoinInformation` names this computer's). Its computers are those that announce `_smb._tcp`, read from
  `C:\xp\network-places\computers.txt`, which [My Network Places](#my-network-places-sessionnetwork-placesc-sessionnetwork-shortcutsc) writes: no
  second scan, and none with it switched off. XP shows each with its comment, "Visitor's laptop (laptop)".
- **A computer's shares** come from gvfs's own browsing (`smb://SERVER/`), through `net-connect`, with each share's comment
  and without hidden ones (`$`). gvfs has the keyring and the same logon as the mounts. It offers no anonymous logon there and
  takes no empty password, so a computer that asks is told a user it does not know, which Samba ("map to guest = Bad User")
  and Windows with its Guest account take for a guest.
- **A computer that refuses guests**: XP's shell then connects to `\\SERVER` without a drive letter, and the provider asks
  with "Connect to SERVER". The password is kept for the session (or in the keyring, with "Remember my password"), so the
  computer's shares open without asking again.
- **Opening a share** connects it the same way, without a letter (`WNetUseConnection`, which XP's shell calls), and links
  `\\SERVER\share`, so every program can use that path from then on. It stays connected until the session ends.
- **Limits**: a path *into* a share that has not been opened (`\\SERVER\share\folder`, or a shortcut to a file there after a
  new logon) is not found: Wine answers it with "bad device type", on which XP's shell connects nothing. Opening the share
  once helps. Windows computers announce themselves with WS-Discovery, not mDNS, so they are not in the workgroup list; typed
  as `\\NAME` they open. gvfs lists the shares of a computer that has just left from its memory; opening one then fails after
  about 20 s. Errors show as "Network error (53)" where XP says it in words.

## Sharing folders (`xp-explorer/helpers/lunaticshare.c`, `session/smb-share.c`)

XP's **Sharing** tab of a folder's or drive's Properties, "Sharing and Security..." on its menu and "Share this folder" in
the task pane share it with the network, and XP's hand marks its icon ([plan](../plans/samba.md)). The tab is XP's own,
`ntshrui.dll`, as XP Professional shows it with Simple File Sharing: "Share this folder on the network", a share name and
"Allow network users to change my files".

```text
ntshrui.dll ─► netapi32 NetShare* ─► lunaticshare.dll ─► reads /var/lib/samba/usershares
              (Wine patch 0176)             └─► smb-share ─► net usershare add/delete
                                                    └─► systemctl start/stop smbd nmbd
```

- **A share is a Samba usershare**, a file that Samba reads as it changes; no root is involved. `lunaticshare.dll` lists
  them by reading the files, since the shell asks for every folder it shows; only a change starts `smb-share` (through
  `linuxhelper.h`, as the network provider starts its helper). A share made on the Linux side (`net usershare add`) shows in
  XP too.
- **Paths**: a usershare names a Linux folder. The Windows path it was shared by is kept in
  `HKLM\Software\win4wine\Shares`, since XP finds a share by its path and several can lead to one folder.
- **Samba runs only while something is shared**: started with a share, stopped with the last one, and started at logon if
  there are shares. It keeps running after a log off, as XP's shares stay.
- **Every visitor acts as the account `lunatic-net`** (`force user`), a guest and one who logs on with an account's password
  alike, so that a folder that is private on the user's side is closed to the visitors too (plans/acl-overhaul.md,
  decision 1). `samba-setup` makes the account, a system account with its own group only. XP's Simple File Sharing also
  treats every visitor alike. The forced user is never Samba's `guest account` as well: Samba would then take the guest's
  files for the forced user's, and nobody could overwrite a file. Reading only, unless "Allow network users to change my
  files" is ticked; the folder's Linux permissions still apply. Names Samba refuses, among them any Linux user's, get XP's
  error.
- **Visitors pass through the folders above a share by an entry for `lunatic-net`** (`smb-share`, task 9 of
  plans/acl-overhaul.md): execute only, on each folder above the share that they cannot pass already. A folder that is private,
  or belongs to another user, is refused instead (`ACCESS_DENIED`). The entries are kept in
  `~/.local/state/win4wine/share-entries.json` with the shares that need them: a delete takes away what nothing needs, and logon
  puts back what is missing (after a `chmod 700` of the home folder, say) and takes away the entries of folders that have become
  private, with a line in `shares.log`.
- **The home folder is never shared**, nor a folder it is in (`smb-share`): keys and passwords are in it. My Documents is
  that folder, so XP says "Access denied" there; folders in it can be shared. A share of it made before is named in
  `shares.log` at each logon, and can still be removed. The tab gives Everyone rights on a folder even when its share is
  refused; Wine patch 0185 keeps it from doing that to the home folder. **Names that start with a dot are out of visitors'
  reach** in every share (`veto files`), and a folder with such files in it cannot be deleted by a visitor.
- **The set-up** (`.local/bridge/samba-setup`, `session/samba-setup.c`, run by `scripts/setup.sh` with sudo once the bridge is built): Samba's `[homes]`, `[printers]` and
  `[print$]` off, every visitor as `lunatic-net` (the script makes that account if it is missing), visitors cannot set extended attributes (so none can store an access list for Wine), dot files hidden, a polkit rule that lets the active local session start and stop `smbd` and `nmbd`, and
  neither at boot. `--undo` takes it back.
- **What the tab needs before it offers anything** (`w4w extras`): `ForceGuest` (Simple File Sharing), a firewall
  service that answers (Wine patch 0177), guests allowed (`Shell.LocalMachine`, which `lunaticshare.dll`
  provides in place of XP's `shgina.dll`), and read access as a new share's default (`LanmanServer\DefaultSecurity`). The
  box "Allow network users to change my files" reads a share's access with `GetEffectiveRightsFromAclW` (0178). The tab
  also asks for the Server service (Wine's `LanmanServer`), but works whether it runs or not.
- **The firewall** ([below](#windows-firewall)): the tab reads whether it lets file sharing in (L0042) and says "will be configured" if
  not. XP's tab leaves the change to the share itself, so `lunaticshare.dll` opens it once a folder is shared.
- **Limits**: the tab's links to help open nothing. "Allow
  network users to change my files" does not reach files that were closed on Linux, dot files and files with several hard
  links. In a writable share, visitors can rename a private folder, although they cannot open it, which XP does not allow.
  A folder reached only through a network drive cannot be shared. Windows 10 and later refuse guests
  unless told otherwise: their users log on with an account made in XP's User Accounts ([below](#accounts-xp-explorerhelperslunaticaccountsc-sessionaccountc-sessionaccount-rootc)).
  A folder on a stick or disc cannot be shared if udisks2 mounted it below `/media/USER`: that folder belongs to root, and
  visitors cannot pass through it. Copy the folder into My Documents and share the copy.

## Linux Services (`xp-explorer/helpers/lunaticsvc.c`, `session/linux-services.c`)

XP's own Management Console shows systemd's services, and starts, stops and restarts them ([plan](../plans/mmc.md)).

```text
Linux Services.lnk ─► C:\xp\mmc\mmc.exe /32 linux-services.msc ─► lunaticsvc.dll (the snap-in)
                                                                    └─► linux-services ─► systemctl ─► polkit ─► the permission prompt
```

- **MMC itself comes from the CD** (`w4w extract` group `mmc`: `mmc.exe`, `mmcbase.dll`, `mmcndmgr.dll`, `mfc42u.dll`, and the
  snap-ins and `aclui.dll` of the [next section](#xps-own-consoles-shared-folders-event-viewer-and-services)) and is in a
  folder of its own, `C:\xp\mmc`, with `duser.dll`. Wine's system DLLs stay as they are. `mmcndmgr.dll`'s registration starts `mmc.exe -32 -RegServer` and does not wait for it, so extras waits for
  the wineserver to end before it writes the `.msc` file type, which that program would overwrite. `/32` keeps MMC from looking
  for a 64-bit one first.
- **`linux-services.msc` is written by hand.** A console saved by MMC holds image lists, which Wine's comctl32 cannot
  read (`ImageList_ReadEx`), so one must not take its place.
- **Linux services are not Windows services.** Nothing of them is in Wine's service manager, where every Windows program
  could list and stop them, and the snap-in calls none of its functions.
- **The helper** lists what systemd has loaded (`list-units`, 0.07 s on the EeePC) and the installed services that it has not
  loaded. For those and for the Startup Type it reads systemd's unit folders itself, since `list-unit-files` took 4 to 9 s
  there. Automatic is a service that another unit's `.wants` or `.requires` folder names or that has an alias in
  `/etc/systemd/system`; the EeePC's 26 `enabled` services all come out as Automatic, its `disabled` ones as Manual. Templates and
  masked services are left out.
- **Properties** (double click) and the toolbar's Start, Stop and Restart are the snap-in's too (`IExtendPropertySheet`,
  `IExtendControlbar`). MMC runs each Properties window in a thread of its own, so a page tells the console through a message
  window to read the list again. The page reads one service with the helper's `op=show`.
- **Who may change a service is polkit's decision**: an administrator's password, each time, and LunaticOS adds no rule for it.
  Only the three commands may ask; every other call has `--no-ask-password`. The list `PROTECTED` in the helper is only there
  against one wrong click: the session and the prompt (`lightdm`, `dbus`, `polkit`, ...), systemd's own parts, the text
  consoles, `debug-shell`, and `smbd` and `nmbd`, which go with XP's shares. The helper checks every name of a service, aliases
  included. Its commands are greyed, and its Properties say why.
- **Cancel in the prompt shows no error, a wrong password does.** systemd says "Access denied" for both, so the polkit agent
  leaves a file when the user cancels (`$XDG_RUNTIME_DIR/win4wine-permission-cancelled`), and the helper answers 1223.
- **MMC keeps painting while a command runs**: the helper is asked in a thread behind a small "Service Control" window as XP's, for
  up to 400 s. Refresh changes the rows in place, so the selection and the scroll position stay. If the list cannot be
  read, the old one stays, since MMC offers Refresh only while something is selected.
- **The page Log** shows the service's newest 200 messages (`linux-events`, `op=unit`). Who is in neither `systemd-journal` nor
  `adm` reads the missing group and the command that adds them there instead.
- **Limits**: the startup type is shown but cannot be changed; protected services that systemd has not
  loaded are missing; the list does not refresh by itself. `mmc` typed into Run says first that the 64-bit one cannot be started.

## XP's own consoles: Shared Folders, Event Viewer and Services

Three of XP's own snap-ins are in Control Panel's Administrative Tools ([plan](../plans/mmc.md), tasks 12 to 15), and open by
the names they have on XP: `fsmgmt.msc`, `eventvwr.msc`, `services.msc`.

```text
Shared Folders ─► filemgmt.dll ─► netapi32 (0176, L0034) ─► lunaticshare.dll ─► smb-share ─► pkexec win4wine-shares ─► smbstatus
Event Viewer   ─► els.dll ─► advapi32 (L0035) ─► lunaticevents.dll ─► linux-events ─► journalctl
Services       ─► filemgmt.dll ─► Wine's own service manager (L0032, L0033, L0036)
```

- **The `.msc` files are ours.** `w4w extras` makes them from `linux-services.msc` with another snap-in's ID, since XP's own
  hold image lists that Wine cannot read. They are in `system32` and `syswow64`: MMC turns the redirection of 32-bit programs
  off. Snap-in extensions are off, which takes away the Services console's Extended tab: it stays blank here.
- **Sessions and Open Files** come from `smbstatus`, which only root may ask. `win4wine-shares`, installed as root's copy by
  `account-setup`, does two things: print that list, and end the `smbd` process of one visitor, after checking that it is one.
  Members of `sambashare`, who may share folders and stop Samba anyway, need no password for it (the rule of `samba-setup`).
  Samba cannot close a single file, so Close Open File says "not supported"; Close Session ends every connection of that
  user from that computer.
- **Share Permissions**: a usershare knows Everyone, for reading or for all. `lunaticshare.dll` refuses any other list ("not
  supported"), since saving part of it could let in more people than the list says; Administrators may be in it, as the
  console's wizard adds them. The page is XP's `aclui.dll`, for `mmc.exe` and `shrpubw.exe` only: Wine's draws no check boxes and
  changes nothing.
- **New File Share…** runs XP's `shrpubw.exe` by its path in `system32`. The one there is a starter of ours
  (`xp-explorer/helpers/beside.c`): XP's own is in `C:\xp\mmc`, beside the `aclui.dll` that it needs, and the starter waits for
  it, as the console does for the starter. What the wizard asks netapi32 is in Wine L0043. "Other users have no access" cannot be
  kept by a usershare, so the wizard ends with "Request not supported" and shares nothing.
- **Who may read the journal is Linux's decision**: members of `systemd-journal` or `adm`. No root helper, no password, and
  setup adds nobody. Others get "Access denied" for System and Security; Application holds the user's own programs and is open
  to its user. `linux-events` checks the group first, since `journalctl` only prints a hint and an empty list.
- **An event** has the journal's identifier as its source, a type from the entry's priority, the number 1 and one string, its
  text. The Event Viewer looks up each source's message file in the registry, so the provider writes a volatile key for each
  source when a log is read, gone with the session. It takes a log's newest 2000 entries when the log is opened, and keeps
  them for 3 s, as the viewer opens a log several times in a row. Clearing and saving a log is refused.
- **Services shows Wine's services**, not Linux's. Those that everything rests on, `RpcSs` among them, accept no stop (L0033),
  as on Windows. A service's Properties lack XP's Dependencies tab (cause unknown), and Log On lists no hardware profiles.

## XP's Certificates console and Linux's certificates

Administrative Tools' **Certificates** (`certlm.msc`) is XP's snap-in `certmgr.dll` on the certificates of the computer, and its Trusted
Root Certification Authorities are those that Linux trusts, `/etc/ssl/certs/ca-certificates.crt` ([plan](../plans/certificates.md)).
`certmgr.msc`, by name in Run as on XP, is the current user's: what is imported there counts for that user's Windows programs
only. It lists the computer's certificates too, and deleting one of those there goes the same way as in the other console.

```text
console (import, delete) ─► crypt32 (L0082) ─► lunaticcerts.dll ─► certificates ─► pkexec win4wine-certificates ─► update-ca-certificates
Linux (a terminal, apt)  ─► update-ca-certificates ─► the bundle ─► Wine reads it when a program starts or the console is refreshed
                                                   └► its hook lunaticos-chromium ─► win4wine-certificates follow ─► Chromium's policy
```

- **Debian's own mechanism does the work.** An imported certificate is a file `lunaticos-SHA1.crt` in `/usr/local/share/ca-certificates`. One of
  Debian's is switched off by `!` in `/etc/ca-certificates.conf`, which package updates keep, and on again by importing it. A deleted file that
  somebody else put there moves to `/var/lib/lunaticos/removed-certificates`. When `update-ca-certificates` fails, the change is taken back.
- **Only a person in the console changes Linux.** `crypt32` calls the provider in processes that have loaded `certmgr.dll` or `inetcpl.cpl`
  (Internet Options). An installer that adds a root certificate changes Wine alone, and brings up no prompt.
- **Order**: Linux first, then Wine's registry. When the prompt is cancelled, neither has changed, and the console says so.
  When Linux already is as asked, there is no prompt.
- **Chromium has a list of its own**, so the hook writes the differences into the policies `CACertificates` and
  `CADistrustedCertificates` (`/etc/chromium/policies/managed/lunaticos-certificates.json`). A running Chromium takes them over by itself. Without
  a difference there is no file; with one, Chromium says that it is managed by an organization.
- **Limits**: Firefox keeps its own list. The roots of Microsoft's that Wine brings cannot be deleted. The other stores, such as Untrusted
  Certificates, hold for Windows programs only. The console's view of physical stores, its Help and "Connect to another computer" do not work.

## Cameras

The camera in My Computer, its folder with the live picture and the Scanner and Camera Wizard are XP's own (Windows Image Acquisition),
unmodified (`w4w extract`, group `camera`; `w4w extras`, [plan](../plans/webcam.md)). The picture comes from Linux: Wine's DirectShow reads
`/dev/video*` through libv4l2 (L0060, L0062).

- XP's service `StiSvc` runs in a 32-bit `svchost.exe` in place of Wine's of that name, since XP's files are 32-bit. It starts when My Computer is
  opened. A prefix update sets Wine's path back; extras, which run again after one, set XP's.
- The service looks for devices of the Image class, which XP's setup writes when a camera is plugged in. Wine's `setupapi` writes one for
  each Linux camera when that class is listed (L0068).
- The service reads its list of devices only at its start. `xptray.exe` watches `/dev`, and when a camera comes or goes it sends the service
  the documented control `STI_REFRESH` (128) and refreshes the open My Computer windows, through `ShellWindows`.
- COM, threads and property sets needed fixes that hold for every program: L0063 to L0067, L0069, L0075 and L0076. `tests/wia-needs.c` checks them
  without a camera.
- The pictures lie in `C:\ProgramData\Microsoft\WIA` until they are deleted in the camera's folder.

**Limits:** a camera that another program has open shows XP's "Video Preview Failure". Video for Windows (`avicap32`) only names
the cameras.

## Scheduled Tasks

Control Panel's Scheduled Tasks and its wizard are XP's own `mstask.dll`, unmodified (`w4w extract`, group `tasks`; `w4w extras`).
It lies beside Explorer as `C:\xp\mstask.dll`, and only Explorer and Backup (below) load it: the DLL of that name in the system directory
stays Wine's, with the API (`ITaskScheduler`) that other programs use. The API's classes are registered without a path, so that each
program gets the one it finds first. It goes there because Control Panel's categories ask for the
folder's icon as `mstask.dll,-100`, without a path. The classes it registers are those of the CD's `MSTASK.INF`, without the API's.

- A task is a `.job` file in `C:\windows\Tasks`, in Windows' format. Wine's Schedule service (`schedsvc.dll`) watches that folder and
  starts what is due. L0029 made its times right and lets the service start with the system once there is a task.
- The wizard sets a user for each task, through the interface `sasec` (L0030). The user of the session is accepted, others are refused.
  No password is stored, because every task runs as that user anyway.
- The service gives the programs the session's environment (L0031), so they have XP's frame and a taskbar button. A Linux program is
  its Start menu link: `linux-launch.exe` with the program's name.
- With no task due, the service does not wake up (bench, 2026-12-25: 0 wakeups in 12 s).

**Limits:** the service runs in the session's prefix, so tasks run only while the user is logged on. One that was missed
starts at the next logon, which is Wine's own idea. Not handled: starting when idle, stopping after a time, the battery options, and
deleting a task that is done.

## Backup

Backup is XP's own `ntbackup.exe`, unmodified (`w4w extract`, group `backup`; `w4w extras`, [plan](../plans/control-panel.md), task 7).
It writes Windows' `.bkf` files.

- **It lies in `C:\xp\backup`**, with the XP DLLs that only it may load: `comctl32` (with Wine's list view its wizard hangs), `mstask`
  (whose tasks bring the Schedule page of a job; Wine's have none), `mfc42u` and `ntmsapi`. `ntbackup.exe` in the system directory is a starter
  of ours (`xp-explorer/helpers/beside.c`): a drive's Backup Now, Control Panel and Backup's own scheduled jobs run that path.
- **What Wine lacked** is in L0046 to L0051: the backup streams, a folder for Administrators only that is the user's all the
  same, a leaked error, functions for short names, quotas and freezing, and tasks without a folder to start in.
- **What it leaves out**, whatever is ticked, is in `HKLM\System\CurrentControlSet\Control\BackupRestore\FilesNotToBackup`, as on XP:
  temporary files, `/proc`, `/sys`, `/dev`, `/run`, and the checkout's `.local`, whose prefix has the whole system in it again as `Z:`.
- **Permissions** come back with "Restore security settings", as far as an XP list can say them: the right to execute is lost.
- **Limits**: no shadow copies, so a file that a program has locked is skipped, as the report says. No system state and no Automated
  System Recovery. "My documents and settings" is the profile in `C:\users`, but My Documents is the Linux home folder (`H:`): what lies
  directly in it is left out, as on XP when My Documents was moved. Help and Support says to tick Documents.

### System Restore

XP's `rstrui.exe` works only with Windows' own restore points. Ours, in its place, opens Timeshift, which keeps snapshots of the Linux
system ([plan](../plans/control-panel.md), task 8):

```
restore\rstrui.exe (restore.c) ─► system-restore (session/restore.c) ─► pkexec win4wine-restore (session/restore-root.c) ─► timeshift-gtk
```

- **The icon** is XP's: `w4w extras` copies it from the CD's `rstrui.exe` into ours (`rstrui.exe /icon`). Without it the link has none.
- **`win4wine-restore`** is what the permission prompt asks for. The first time, it writes Timeshift's settings, so that snapshots go to the
  system's own disk and none is made by itself; Timeshift would open its wizard, which ticks a daily one. And it gives Timeshift a style
  sheet (`XDG_CONFIG_HOME` in `/run/win4wine-restore`), as its wizard and settings are 625 pixels high otherwise, more than the netbook has.
- **What it restores** is the system without the home folders (Timeshift's own rule): packages, `/etc`, the kernel. The Wine prefix is
  in the home folder, so Windows programs and the registry stay as they are.
- Timeshift's own Start menu entry is left out (`session/linux-apps.c`).

## Windows Firewall

XP's `firewall.cpl` works only with XP's own firewall service. Ours has its name and draws XP's dialogs, texts and icons, which it takes from
the CD's `xpsp2res.dll` at run time. Behind it is UFW, Debian's own front end to netfilter
([plan](../plans/control-panel.md), task 5).

```text
firewall.cpl (lunaticfw.c) ─► firewall (session/firewall.c) ─► pkexec win4wine-firewall (session/firewall-root.c) ─► ufw
XP's Sharing tab ─► Wine's hnetcfg (0177, L0042) ─► FirewallProviderGetService in firewall.cpl ─► the same
```

- **Setup installs UFW and leaves it off**, as Debian does. Restore Defaults goes back there.
- **The root helper takes fixed words only** (`on`, `off`, `block`, `allow:sharing`, `open:tcp:PORT:NAME` ...), checks every one before it
  does anything, and never runs a shell. It reads `/etc/ufw` itself, and changes it only through `ufw`.
- **Two polkit actions**, told apart by the helper's first argument: `status` is open to everybody, `apply` asks for an administrator's
  password. OK sends all changes in one call, so there is one prompt. Cancel leaves the dialog open and the rules as they were.
- **An enabled ssh server is let in before UFW is switched on**, in the same call, on the ports that `sshd -T` names, unless its tick
  was taken away on purpose. Otherwise a computer without a screen would be out of reach.
- **"Don't allow exceptions"** takes the rules' effect away and keeps them for later.
- **A port whose tick is taken away** has no rule in UFW. The dialog remembers it in `HKCU\Software\win4wine\Firewall`, so that it stays in
  the list. Rules made in Linux are listed as well.
- **Discovery** goes on with the firewall on: UFW's own rules let mDNS in, both ways.
- **Limits**: no exceptions for a program, since netfilter knows ports only; no scope, ICMP settings, log or notification (greyed).
  A router's answer to the search for UPnP devices goes to a port that UFW blocks, so a router may show up in My Network Places
  only with its next announcement (from the code, not measured).

## Security Center

The window is XP's own `wscui.cpl`, unmodified. It knows nothing by itself: it asks XP's service `wscsvc` over local RPC, and that service
rests on parts of XP that Wine does not have. So a `wscui.cpl` of ours stands in the system directory, answers those calls and opens
XP's file from `C:\xp\wsc` ([plan](../plans/control-panel.md), task 6).

```text
rundll32: our wscui.cpl (lunaticwsc.c) ─► XP's wscui.cpl ─► RPC, in the same process ─► our answers
          answers ─► security (session/security.c) ─► /etc/ufw/ufw.conf, apt-config dump, ClamAV
          "Enable now" ─► firewall (above) ─► administrator's password ─► ufw
          "Turn on Automatic Updates" ─► security ─► administrator's password ─► win4wine-updates (session/updates-root.c)
our wuaucpl.cpl (lunaticwu.c), with the page of XP's ─► security, as above
xptray.exe: the red shield and its balloon ─► the same helper "security"
```

- **No service**: the answers come from the window's own process, and nothing is in memory while it is closed.
- **The calls** are listed at the top of `lunaticwsc.c`. They were seen in Wine's RPC trace and by trying answers. The window asks
  everything again when its event is set: every two seconds ours looks at the time stamps of `ufw.conf` and `apt.conf.d`.
- **Firewall** is UFW's switch. **Automatic Updates** is what APT's timers do by themselves (`APT::Periodic`): nothing, look, download, or
  install with `unattended-upgrades`. Setup installs that package switched off. The switch is the package's own file,
  `/etc/apt/apt.conf.d/20auto-upgrades`, with the same bytes as `dpkg-reconfigure unattended-upgrades` writes, so that the package keeps
  the choice when it is updated. Its service, which makes a shutdown wait for a running update, runs only while the updates are on.
- **The Automatic Updates applet** (`wuaucpl.cpl`) shows the page of XP's own file, read from `C:\xp\wsc`, and none of its code runs.
  Automatic and Off can be chosen. The two choices between them are grey: nothing here would tell anyone about new updates.
- **Virus Protection** is ClamAV: on while `clamonacc` runs, up to date for a week.
- **Alerts** are off until someone ticks them (`HKCU\Software\win4wine\Security`), unlike on XP: a fresh LunaticOS has a reason for each of the
  three. With no tick `xptray.exe` starts nothing.
- **"Manage security settings for:"** lists the Control Panel items of category 10 (`w4w extras` writes XP's values). XP's shell32 gives
  no categories under WOW64, so the window's process is not told of it (L0044).
- **It runs in the system directory's `rundll32.exe`**, with Wine's Common Controls 6: with XP's, beside `C:\windows\rundll32.exe`, its buttons
  crash. Ours starts the other one when needed. Wine's links learned to take the window's colors for it (L0045).
- **XP's Help links** run `C:\windows\pchealth\helpctr\binaries\helpctr.exe`: ours is there too, and opens the page Security Center.

## Access lists and Linux permissions (Wine 0120, 0185 to 0190)

XP's access lists (DACLs) reach Linux in two parts. The **Linux permissions** (the mode and POSIX ACLs) are what the kernel
checks, for Windows programs, Linux programs and Samba alike. The XP list itself is kept in the extended attribute
`user.wine.dacl` (patch 0120), so that XP shows the list it wrote.

- **The Linux permissions decide.** When a Windows program sets a list, Wine works out the mode and the POSIX ACLs from it
  (patch 0187) and stores the list. Nothing checks the stored list when a file is opened: it is for showing.
- **Writing a list back unchanged changes nothing**: not the mode, the POSIX ACLs or the stored list (0187).
- **Generic rights** (`GENERIC_ALL` and the others) are stored as the file rights they stand for, as on NTFS, except in
  entries that are only passed on (0187). XP's tab needs it: it writes `GENERIC_ALL` and reads the list back.
- **Names.** How XP's names map to Linux (patch 0187; the rows for other accounts and for `users` come later):

  | In XP's list | On Linux |
  |---|---|
  | the owner | `user::`, not the group's bits |
  | Everyone | `other::`, and at least as much for the owner and the group |
  | the file's Linux group | `S-1-22-2-<gid>`, shown when its rights differ from Everyone's, so writing the list back keeps them |
  | SYSTEM | nothing: root always gets in |
  | Administrators | nothing: members of `sudo` can become root, so the group gets no Linux rights |
  | other Linux users and groups | `S-1-22-1-<uid>` and `S-1-22-2-<gid>`, shown and kept |
  | CREATOR OWNER | the owner, in the default ACL only |
  | Deny | taken off what is allowed, where Linux can express it. Otherwise the result gives less, never more |

  Folders get `x` with `r`. On files a list never adds `x`: a file keeps the `x` it has, for the classes that may read it.
- **Inheritance.** A list set on a folder writes its inheritable entries as the folder's **default ACL**. The kernel applies
  that to every new file and folder, whichever program makes it. Folders without a list keep following the umask.
- **What XP shows** (0189). A stored list is shown only while it still gives the rights the file has; an entry that only
  lets the visitors pass through does not count. Otherwise a file or folder that has just what its folder passes on shows
  that, as inherited. Otherwise XP gets a list made from the Linux permissions, protected: after a `chmod` that closes a
  file, say.
- **A change to a folder reaches what is in it** (0190), as on Windows: when `SetNamedSecurityInfo` changes what a folder
  hands down, the files and folders in it whose lists are not protected get it. So "Allow network users to change my
  files" covers the files that are there, taking it back closes them, and unticking "private" opens them. A file that was
  closed on Linux stays closed, also after the folder was closed and shared again. Dot files and files with several hard
  links are never opened up, links are not followed, and the first failure is returned.
- **"Make this folder private"** (0188): the folder gets its list first, then everything in it, with the same rules. The
  walk does not follow links and skips mount points. It skips dot files and files with several hard links when the list
  opens them up, and other users' files, which it reports as an error. Any failure is returned to the tab: the tab never
  reports success for a tree that was only partly changed. Explorer gives a file that is moved or copied the rights the
  target folder passes on, so a file moved out of a private folder is no longer private, as on XP.
- **The home folder** (0185): a list that would open it up to the group or others is refused, and neither its mode nor its
  stored list changes. A share below it makes it 0710, which lets visitors pass through and keeps the group out
  (`sshd` accepts that, see [the set-up](#sharing-folders-xp-explorerhelperslunaticsharec-sessionsmb-sharec)).
- **Limits**: a file closed on Linux inside a folder that is already closed looks like any other file in it, so sharing
  the folder opens it, as XP would. Passing rights on takes a moment in a big folder. On ext4 without `ea_inode`, a stored
  list over about 4 KB cannot be kept, and the rights are set without it.

## Accounts (`xp-explorer/helpers/lunaticaccounts.c`, `session/account.c`, `session/account-root.c`)

XP's **User Accounts** (`netplwiz.dll`, `control userpasswords2` in Run) lists the computer's accounts, adds and removes
them, changes their full name and type, and resets their passwords. They are Linux users with Samba accounts.

Control Panel's **User Accounts** and the user picture in the Start menu open the same dialog. XP opens its HTML panel there (`nusrmgr.cpl`), which does not work
here ([plans/samba.md](../plans/samba.md), part C), so `w4w extras` puts a `nusrmgr.cpl` of ours in the system
directory (`xp-explorer/helpers/lunaticusers.c`): an applet with the name, description and icon of XP's `shell32.dll` that
starts `rundll32 netplwiz.dll,UsersRunDll`. What the caller asks for beyond that is ignored. The applet then takes the
dialog's **Advanced** tab away (stored passwords, the .NET Passport wizard, Local Users and Groups, Ctrl+Alt+Delete at
logon: none of them does anything here): it waits for the dialog's window and posts it `PSM_REMOVEPAGE`, since the dialog
has no setting for its tabs. `control userpasswords2` in Run starts the dialog without the applet, so it keeps the tab.

```
netplwiz ─► netapi32 NetUser*, NetLocalGroup* (0179) ─► lunaticaccounts.dll ─┬─ reads Z:\etc\passwd and Z:\etc\group
         └► advapi32 LookupAccountSid, Name (0181) ───────────┘              └─ changes: account ─► pkexec ─►
                                                                                /usr/local/libexec/win4wine-account (root)
```

- **Wine**: `control.exe` knows `userpasswords2` (0182). In the XP shell's processes netapi32 passes the local computer's
  account calls to the DLL that `HKLM\Software\win4wine\AccountProvider` names (0179), and advapi32 asks it for the names
  of accounts (0181). The wizard's password page needed two ntdll functions (0180).
- **An account** is a Linux user with a uid from 1000 to 59999 and a login shell, or `nologin`'s. Its SID is Wine's
  computer SID with the uid; the session's user is always `-1000`, as Wine's token says. Names have no case in XP, so one
  typed into the wizard becomes the Linux user in lower case.
- **Groups**: Administrators are the members of `sudo`. XP's "Standard user" (Power Users) and "Restricted user" (Users) are
  both `users`. netplwiz takes an account out of every group before it adds it to one, so the shared group does no harm.
- **New accounts are for sharing only**: their shell is `nologin`. They open the shared folders with their password, but
  cannot log on at the logon screen (which leaves them out), over SSH or on a console, since an account of its own has no XP
  desktop yet ([plans/samba.md](../plans/samba.md), decision 12).
- **The root helper**: pkexec runs only a root-owned copy of `.local/bridge/win4wine-account` (`session/account-root.c`, built
  with only the C library and hardened; `.local/bridge/account-setup`, `session/account-setup.c`, installs it with its polkit
  action, and with it `win4wine-network`, the root helper of XP's Network Connections' Repair, which LunaticOS does not use yet). polkit runs it only for the active local session and only after an administrator's password,
  which the [permission prompt](#administrator-permission-sessionpolkit-agentc-greeterxp-permissionpy) asks for. It checks every name and argument, runs no shell, takes passwords on stdin (from the DLL they
  travel in a file in `/run/user/UID`, deleted as it is read), and refuses to remove the account in use or the last
  administrator who can log on.
- **One password for a wizard**: every change is an `account` (`session/account.c`) of its own, and polkit asks each new parent of pkexec
  again, while XP's Add wizard makes five calls at Finish. So the first `account` forks a **keeper**, which runs pkexec for
  all of them, one at a time; the action is `auth_admin_keep`, which polkit remembers for one parent for a while. The
  others hand their request over on a socket in `/run/user/UID` (mode 0600, made under a lock file; the keeper checks the
  caller's uid and the request itself) and wait, so that one can say that the change may have been made if the keeper dies.
  A request that was taken is never sent again, and one that was not taken has not been run. The keeper ends 10 s after its
  last request, at most 60 s after its first (that one's own time not counted), and at once after a refusal, a cancelled
  prompt or an error ("in the group already" and "not in the group" are none, as XP counts them as success). The keeper calls its process "User Accounts", which the prompt
  shows as the program. **While it runs,
  any program of the user can make account changes through it without another prompt, for at most those 60 s**: the price of
  one prompt for a wizard. A cancelled prompt is XP's "Operation canceled by user" (`pkexec` exit status 126), and XP then
  makes no further calls. The provider waits 420 s for a change, as a prompt may be open meanwhile.
- **Limits**: a user name cannot be changed, and a password cannot be empty. A "Restricted user" shows as Power Users once
  the dialog is opened again, and Users, Guests and Backup Operators list nobody (the last two refuse changes). An account made on the
  Linux side gets its Samba entry at its next password change. XP's HTML User Accounts panel is not built, so a user
  picture cannot be changed.
- **Tests**: `tests/account*.py` (the Linux side, with stand-ins), `tests/accounts-provider.c` (the DLL) and
  `tests/accounts.c` (through netapi32 and advapi32); the last two make real accounts, so on the bench only.

## Printers

XP's **Printers and Faxes** is XP's own, with CUPS behind it ([plans/printers.md](../plans/printers.md)). It lists CUPS's
printers, marks the default and follows CUPS while it is open, and Windows programs print to them. A printer's Properties,
Printing Preferences and test page work, and so do the queue window and its pause, resume and cancel.

- **XP's `printui.dll` and `compstui.dll`**, unmodified, native in `xp-explorer.exe` only (`w4w extract`'s group `print`,
  `w4w extras`). Shell32 calls 12 functions of `printui.dll` that are stubs in Wine, with undocumented parameters, so
  we do not write them: the first, `RegisterPrintNotify`, crashed the shell. With Wine's `compstui.dll`, a printer's
  Properties opened nothing (tried with a prototype). **Wine's `winspool.drv` stays**: it is what talks to CUPS.
- **No Add Printer wizard.** It stops because Wine's `ntprint.dll` lacks `PSetupFreeMem`, and XP's would install Windows
  drivers, which cannot print here. XP's policy `NoAddPrinter` takes "Add a printer" out of the task pane. File → Add
  Printer is still there and answers with XP's "Restrictions" message.
- **CUPS** comes from `scripts/setup.sh`: the printer `PDF` (`cups-pdf`, files in `~/PDF`), the user in `lpadmin`, and no
  `cups-browsed`. CUPS is the truth about printers.
- **Properties and Preferences** (Wine patches 0194 and 0195): XP's windows ask `winspool.drv` for their pages. The paper
  page is the driver's (`wineps.drv`), from the printer's PPD, and what is chosen there is kept in the prefix, not in CUPS.
  Properties' own page, Device Settings, only says to use Print Settings (Linux). The Ports tab does not list the printer's
  CUPS port ([plans/printers.md](../plans/printers.md), task 7b).
- **The import** (Wine's `winspool.drv`) copies CUPS's printers into the prefix's registry, which is what Windows programs
  read. It runs when the first process loads `winspool.drv` (in a session, not before something asks for printers). When CUPS
  does not answer, it changes nothing; Wine on its own deleted every printer then.
- **Following CUPS** (Wine patch 0193): while a program waits for printer changes, as the open folder does, a thread of that
  process asks CUPS every 3 s over a connection of its own with a 2 s limit. Only when a name, comment, place, state or the
  default differs does it import again and signal, and XP then lists everything anew. With the folder closed, nothing asks.
  A connection with no peer (libcups takes a full backlog for a connection in progress, and then loops at 100% CPU) counts as
  CUPS out of reach (0193), and the import asks for the jobs first, so that a timeout makes one request and no reconnect (0196).
- **Changes go to CUPS** (Wine patch 0197): Pause, Resume and Cancel All Documents of a printer, and a document's Pause, Resume
  and Cancel, are one request each, from the Unix call `cups_request`: an operation from a fixed list, over a connection of its
  own that is closed afterwards and never asks for a password. The user is in `lpadmin`, or CUPS says no and XP shows an error.
  XP changes nothing before CUPS has said yes, and the following thread looks at once instead of after up to 3 s.
- **The default printer** (Wine patch 0198) is CUPS's. XP's own Set As Default Printer (`printui.dll`) writes the registry
  value itself, so the following thread notices a default that differs from the one it wrote and sends it to CUPS; if CUPS
  refuses, the next import puts CUPS's default back. `SetDefaultPrinterW` sends it too (programs). `lpadmin -d` reaches XP.
- **Adding printers** is the Linux program's job: Print Settings (`system-config-printer`), in the Start menu under All Programs
  → Settings → Print Settings (Linux), with an XP frame. It needs no password for a user in `lpadmin`, and the open folder
  shows what it adds without F5. XP's Add Printer wizard is not used (no `ntprint.dll`).
- **Delete** (Wine patch 0199): XP opens `\\COMPUTER\Lab`, which Wine now takes for `Lab`, and `DeletePrinter` first deletes the
  queue in CUPS (one that is already gone counts), then the registry part. The import deletes only the registry part, for
  queues that CUPS no longer has, so it never sends a request of its own.

## Scanners

A program that scans (TWAIN) reaches Linux's scanner drivers, SANE, inside its own process ([plans/twain.md](../plans/twain.md)):
the program calls the TWAIN manager (Wine's `twaindsm.dll`, for 32-bit programs through `twain_32.dll`), which loads every source
`*.ds` in `C:\windows\twain_32` (64-bit: `twain_64`). The only one is Wine's `sane.ds`, whose Unix half `sane.so` calls `libsane`.
There is no service between them, and nothing runs while no program scans.

- **SANE loads all its drivers and searches** when the program first asks for the scanners. The list is then kept until the
  program ends, so a scanner that is plugged in later shows after the program is started again.
- **Nine drivers would search the network**, one after the other, and hold the program up for 8.4 seconds. `session/scanners.c` leaves two of them,
  airscan (driverless scanners) and HP's: about 2 seconds. At the start of the session (and in `win4wine-wine`) it copies the settings concerned from `/etc/sane.d`, changed, to
  `$XDG_RUNTIME_DIR/win4wine-sane`, and `SANE_CONFIG_DIR` names that directory before SANE's own. `/etc/sane.d` is not touched, and an address
  entered there (`net 192.168.1.5` in `epson2.conf`, say) counts from the next logon. A `SANE_CONFIG_DIR` that is set already is left alone.
- **The build** needs `libsane-dev`; `wine/build.sh` stops without it, and `scripts/setup.sh` builds a Wine again that has no `sane.so`. Setup also
  installs `sane-airscan` (driverless scanners on the network), `libsane-hpaio` (HP's printers with a scanner) and `sane-utils` (`scanimage -L` lists what SANE finds, without Wine).
- **The scanner's window** is built from the options its SANE driver has, a tab for each group (Wine L0073). What is chosen there is kept in
  `HKCU\Software\ScannersSettings`, under the scanner's model (L0074).
- **Programs check TWAIN's version.** Office XP's Photo Editor looks at `twain_32.dll` and `twain.dll` (Wine L0077) and at `twunk_16.exe` and `twunk_32.exe`, XP's
  helpers for the other kind of program, which nothing runs here: they come from the XP CD (`w4w extract`, group `scan`).
- **Not supported:** 16 bits per colour, scanners that read the three colours one after the other, and WIA, through which XP's own Scanner and
  Camera Wizard scans.

## Bluetooth

[plans/bluetooth.md](../plans/bluetooth.md). BlueZ (`bluez`) is the stack; Wine's own `winebth.sys` talks to it over
D-Bus. Headphones and speakers play through the sound server's Bluetooth part (`pulseaudio-module-bluetooth` or
`libspa-0.2-bluetooth`, whichever `scripts/setup.sh` finds the server for).

- **Controllers that do not start** (`session/bt-retry.c`, installed as `/usr/local/libexec/win4wine-bt-retry` by
  `.local/bridge/bluetooth-setup`, `session/bluetooth-setup.c`, which `scripts/setup.sh` runs as root): some modules miss
  their first command after a power-up (the EeePC 1015PEM's Broadcom one at about one boot in two: `hci0: command 0x1009
  tx timeout`), and the kernel then leaves the controller without an address, so BlueZ shows none. A udev rule starts
  `win4wine-bt-retry@hciN.service` for every controller the kernel adds (at boot, after a resume, when plugged in); it
  asks the kernel (`HCIGETDEVINFO`) until the controller has an address, has failed for 2 s, or 30 s have passed, and on
  a failure unbinds and binds its USB interface to `btusb`. At most twice per interface and boot (counted in
  `/run/win4wine-bt-retry/`), since each bind adds the controller again, under the next free number (`hci1`).
  `win4wine-bt-retry --force hciN` does the same by hand.
- **Bluetooth Devices** (`xp-explorer/helpers/lunaticbt.c`, built as `bthprops.cpl`): XP's own Bluetooth UI needs XP's
  private bthport driver interface, which `winebth.sys` does not have, so this applet builds XP SP2's pages from
  `xpsp2res.dll` (dialogs, strings, bitmaps, the flashlight AVI) and `irprops.cpl` (device pictures, in `C:\xp\tray`)
  on Wine's public Bluetooth API: Devices and Options tabs; a device's Properties, with the General page (its name can be
  changed: `BluetoothUpdateDeviceRecord`, BlueZ's `Alias`) and the Services page (`BluetoothEnumerateInstalledServices`,
  each with a check box: `BluetoothSetServiceState` connects or disconnects the profile now; BlueZ has no switch to keep
  one off); and the Add Bluetooth Device Wizard (search; pairing with Wine's agent by just works, numeric comparison (our
  Yes/No question on XP's passkey page), a PIN from XP's passkey choices, or a passkey shown or typed; then
  `BluetoothSetServiceState` for an audio device's or a peripheral's profiles, which BlueZ's `Pair` leaves unconnected).
  The names of services are our own table: BlueZ passes on only their UUIDs. Its `.def` forwards the Bluetooth API that Wine's own 32-bit
  `bthprops.cpl` gives programs. `w4w extras` copies it into `syswow64` with `bthprops.cpl` = `native,builtin`.
  `control bthprops.cpl,,add` runs the wizard on its own, `,,1` opens the Options tab.
- **The notification icon** (`xptray.exe`): XP's icon while Wine has a radio (`BluetoothFindFirstRadio`, again on each
  arrival or removal of `GUID_BTHPORT_DEVICE_INTERFACE`, no polling) and Options' check box allows it; XP's menu 2140.
- **Wine patches:** L0006 (the radio's address), L0007 (a crash when a radio goes), L0008 (`BluetoothRemoveDevice`),
  L0009 (pairing requests in 32-bit programs), L0010 (`BluetoothSetServiceState` through BlueZ's `ConnectProfile`),
  L0011 (PIN and passkey requests from BlueZ reach the program), L0012 (a device's installed services, its name from
  `Alias`, renaming; names as UTF-8).
- **The bench** has no radio: `tools/bench/bluez-mock.py` stands in for `bluetoothd` on the system bus (`bench.sh bt`).

## IPX and DirectPlay

For network games of the 1990s against real Windows 9x machines ([plans/ipx.md](../plans/ipx.md); for users: [ipx.md](ipx.md)). Only with
`scripts/setup.sh --ipx`, except DirectPlay, which every install has.

- **The kernel module** (`third_party/ipx`, GPL-2.0): Linux dropped IPX in 4.18. Wine's IPX sockets sit on the kernel's, so with
  the module they work without a patch. `session/ipx-setup.c` (`.local/bridge/ipx-setup`, run as root) installs the source for
  DKMS, which builds it for each kernel with headers, and for new ones. The kernel loads it at the first IPX socket.
- **The binding** (`session/ipx-bind.c`, `win4wine-ipx.service`): IPX has to be bound to a card with a frame type. The service binds
  **one** card, the wired one with a cable, because the module has one primary network and a program that names no network
  uses only that. The module drops the binding when the card goes down, so the service waits for the kernel's messages
  about cards (rtnetlink) and binds again; it does not poll, and needs no IP address. It holds only `CAP_NET_ADMIN`.
- **DirectPlay**: Wine's cannot create a session and has no IPX, so `w4w extras` puts XP's (`dplayx.dll`, `dpwsockx.dll`,
  `dplaysvr.exe` and the modem and serial connections) into `syswow64`, native for every 32-bit program.

## The Eee PC's special keys

Only with `scripts/setup.sh --eeepc` ([plans/acpi.md](../plans/acpi.md)). Linux's `eeepc-wmi` driver, which reports the Eee PC's Fn keys and has the
switches (rfkill) for Wi-Fi and Bluetooth, refuses to load on the 1015PEM: it takes the firmware's old interface for active although
the firmware has turned it off. `third_party/eeepc-wmi` is that driver with the check corrected, and with two keys on codes that X passes on
(it has none above 255): the touchpad key and the screen-off key. With the driver loaded the firmware leaves turning the screen off to the
system. What the keys do is under [Keyboard](#keyboard).
`session/eeepc-setup.c` (`.local/bridge/eeepc-setup`, run as root) installs its source for DKMS, whose module comes before the kernel's own.

It shares structures with the kernel's `asus-wmi` module, so `dkms.conf` limits it to the kernel series that were compared
([ORIGIN.md](../third_party/eeepc-wmi/ORIGIN.md)); on any other the kernel's own driver stays. What both this and IPX need for DKMS is in
`session/dkms-setup.h`.

## The Eee PC's Wi-Fi

Also with `scripts/setup.sh --eeepc`, where there is a Broadcom BCM4313 ([plans/wifi.md](../plans/wifi.md)). Linux's `brcmsmac` does not tell the rate control about frames that
got lost, so it stays at the fastest rate when the connection gets worse. `third_party/brcmsmac` is that driver with a fix, for kernels 7.3
([ORIGIN.md](../third_party/brcmsmac/ORIGIN.md)). `session/wifi-setup.c` installs it the same way.

## The Recycle Bin

XP's own shell32 does all of it: a deleted file moves to `RECYCLER\<user SID>` on its drive under a new name (`D`, the drive's
letter, a number), and the index `INFO2` there keeps where it came from and when. XP trusts a bin only if the folder still has
the owner and access list it was made with. Wine on its own makes an access list up from the Unix mode, so Wine 0120 keeps the
one XP set in the extended attribute `user.wine.dacl`.

The prefix's registry profile (`w4w/internal/registry`) adds what XP's setup registers for the bin and Wine's prefix lacks: the
bin's own context menu and property sheet handlers (Empty Recycle Bin, its settings) and the `empty` and `full` icons that
the shell switches the desktop icon between.

- Drive H: is the home folder, which Wine reports as a fixed drive, so files deleted there (My Documents) go to `~/RECYCLER`,
  visible from Linux. That keeps such a delete on one file system.
- A copy of the prefix or the home folder without extended attributes (`cp` without `--xattrs`) loses the access list. XP then
  asks once to empty that bin, and Yes makes it again.

## Outlook Express and Microsoft Outlook XP

Outlook from Office XP starts only where Outlook Express is installed, and reads mail with its `inetcomm.dll`, whose Wine counterpart is
mostly stubs. `w4w extract` therefore takes Outlook Express and the Address Book from the XP CD, and `w4w extras` (`installMail`) installs
them the way their `MSOE50.INF` and `WAB50.INF` say, as 32-bit programs (`X86` in `w4w/internal/xpcomponents`: no `RunOnce`, no
`StubPath`, so nothing runs at a logon). [plans/outlook.md](../plans/outlook.md) has the background.

- `inetcomm` and `msident` are XP's for every program. For `outlook.exe` and `msimn.exe` alone XP's HTML engine is on, which is off
  elsewhere (`"mshtml"=""`); `outlook.exe` also gets Office's own `riched20`. **Not XP's `wininet`:** `OUTLCM.DLL` does not load with it.
- `msimn.exe` gets XP's shell32 and the DLLs around it (its menu bar is a shell32 class) and XP's common controls 6 beside it (Wine 0022;
  with Wine's the toolbar stays empty in the Inbox).
- `MIME\Database\Content Type\text/html` names the HTML engine. Without it the browser in Outlook Today passes `outlook:today` to the
  shell, which starts Outlook, which opens the page: a new window every tenth of a second.
- Outlook Express's defaults for a new user (`Default Settings`) are ours in three points: it opens the Inbox (its start page stays white here), it does
  not ask to be the default mail program (mail links go to Linux's), and its window starts high enough for the account wizard on 600 lines.
- Outlook writes mail in its own editor: `EditorPreference` is set where the user has not chosen one, as it cannot reach Word.
- Wine L0079 is a fix in `rpcrt4` for the crash at Send/Receive.
- Outlook Today's lists come from a control in the page. XP's mshtml asks Wine's `urlmon` and `shlwapi` whether it may run and Outlook
  itself for the page's security manager; Wine L0085 to L0087 answer and pass that on.

## MIDI (`xp-explorer/helpers/lunaticsynth.c`, Wine 0207)

XP plays MIDI (Media Player, Pinball's music, the MCI sequencer, games of the time) through its "Microsoft GS Wavetable SW
Synth". Wine has no software synth for `midiOut`: its MIDI devices are the ALSA sequencer's, and a netbook has none.
[plans/accessories.md](../plans/accessories.md) has the background.

- `lunaticsynth.dll` (built by `bridge-wm/build.sh`, installed to `C:\xp\bin` by `w4w extras`) is a winmm MIDI driver
  (`DriverProc`, `modMessage`) named "GS Wavetable SW Synth" (`MOD_SWSYNTH`). It plays through DirectMusic: Wine's `dmsynth`
  with DirectMusic's default GM collection, which `HKLM\Software\Microsoft\DirectMusic\GMFilePath` points at XP's own
  `gm.dls` (extracted from the CD into `.local/assets/midi`, copied to `system32\drivers` and `syswow64\drivers`).
- Wine 0207 has winmm load the drivers of `Drivers32`'s `midi`, `midi1` to `midi9` values, as Windows does; setup writes
  `midi1`. `MIDIMap`'s `CurrentInstrument` makes the MIDI Mapper use it.
- The driver downloads an instrument to the port when a channel first selects it (piano and the drum kit at open); a GS
  variation bank that `gm.dls` lacks falls back to bank 0. SysEx goes to the port, but `dmsynth` ignores it. One client at a
  time; opening takes 160–180 ms on the bench (loading `gm.dls`).
- 32-bit programs only: a 64-bit process finds the driver but cannot load it, and has no software synth.
- `.mid` and `.rmi` files (XP's `MIDFile` class, with `MPlayer` and `AVIFile`, from HIVECLS.INF) play in Media Player 5.1
  (`mplay32.exe /play /close`), since Windows Media Player 9 does not start here. Media Player 5.1 checks its classes at
  every start and offers to repair them when they are missing.
- `tests/midi-synth.c` checks it (PASS or FAIL, also on a real XP).

## The Compatibility tab (`xp-explorer/helpers/lunaticcompat.c`)

The Compatibility tab in the Properties of a program and of a shortcut to one is ours and holds the settings for that program
([plan](../plans/compatibility-tab.md)): the version of Windows that it finds, from Windows 95 to 11, whether it gets a
window as its screen, whether it has the classic look instead of the visual style, whether it runs on only one processor, and whether instructions that the processor lacks are emulated for it. It takes the place of XP's own tab of that name (`slayerxp.dll`), whose list is fixed in Microsoft's DLL, ends at Windows 2000, and which drops the settings that
it does not know when it saves.

- `C:\xp\bin\lunaticcompat.dll` is a 32-bit property sheet handler for `exefile` and `lnkfile`, registered by `w4w extras`. A
  shortcut's settings are its target's; a shortcut to anything but an `.exe` has no such tab, and neither have several files at once.
- Programs in `C:\xp` have none either: they are ours, and most are the copies of `linux-launch.exe` that start Linux programs. The settings do
  nothing for a Linux program, except one processor, which it would inherit, and a window, which would be an empty desktop.
- It keeps them in `HKCU\Software\win4wine\Compatibility`: a value named by the program's full path, with words in it, the form
  of Windows' own `AppCompatFlags\Layers`. Words that it does not know are kept. A setting that the user's `Layers` has is shown too,
  and is taken out there when the page saves.
- "Learn more" opens Help and Support at its page about this (`compat.htm`), which links to one on the emulated instructions
  (`processor.htm`).
- Programs that call Windows' own functions for this still find them (`GetPermLayers` and `SetPermLayers` in Wine's `apphelp.dll`,
  patch L0016); they write to `Layers`.

When a program starts, ntdll (`version_init`, patches L0017 and L0018) takes its Windows version from the first of these that names one:

1. `HKCU\Software\win4wine\Compatibility`, the tab's (`WIN98`, `WIN7RTM`, `WIN10RTM` …);
2. `HKCU\Software\Microsoft\Windows NT\CurrentVersion\AppCompatFlags\Layers`, then the same key of the machine (`HKLM`);
3. the variable `__COMPAT_LAYER`, only for a program with no entry in 1 and 2. A program with an entry gets it set to its layers, so
   the programs it starts inherit them (an installer's second process);
4. Wine's own: `HKCU\Software\Wine\AppDefaults` by file name, then the prefix's version (XP).

The word `DESKTOP=640x480` (patches L0022 and L0023; any size) gives the program a desktop of its own, a window of that size, for games
that want the whole screen.

- ntdll names the desktop in the process parameters before win32u connects to one: `Compat 640x480 game.exe`. Wine's `explorer.exe`,
  which win32u starts for a desktop without a window, takes the size and the title from the name. Wine's own setting per program
  (`Explorer\Desktop`) has no effect here, as XP's Explorer hands its own desktop on to what it starts.
- What the program starts is on the same desktop. Programs of the same file name share one, so that a second start finds the first.
- The window cannot be resized or maximized. Closing it asks the programs on it to close. Its icon is that of its first program, its title
  "game.exe - Virtual Desktop". Wine's icons for the shortcuts on the user's desktop are left out: they were drawn over the game.
- A game may hold the mouse. Alt+Tab (the WM's), the Windows key, Ctrl+Esc and Ctrl+Alt+Del lead out: for the WM the window is a Linux window, so
  it takes the keys and the proxy enters them with `SendInput`. Wine takes those only for the desktop that has the input, which is the game's
  while it holds the mouse, so the proxy calls `SwitchDesktop` for its own first. Wine does not tell the game that it lost the focus.
- The tab offers only sizes whose window fits beside the taskbar: on 1024x600 that is 640x480. A larger one from the registry is cut
  off at the bottom.
- A mode that the program sets, from 320x200 up, changes its window only. The displays of such a desktop are kept apart from the real ones: in the
  registry below `HKLM\System\Wine Desktops` (volatile), in the wineserver with the desktop.
- The wineserver ends the desktop one second after its last program, however that ended.

The word `DISABLETHEMES` (patch L0024), Windows' own, takes the visual style from the program: Wine's uxtheme answers it that none is
active, so its title bar, menus, scroll bars and controls are the classic ones. The colours and sizes stay those of the style, as they are the
system's. uxtheme finds the word in `__COMPAT_LAYER`, and goes on doing so when the style is changed while the program runs.

The word `SOFTDRAW` (patch L0025) makes wined3d use the renderer that its own setting `renderer=gdi` stands for: DirectDraw's surfaces are in
memory, the processor draws and GDI brings the picture to the window. It is for 2D games. A program that uses Direct3D, any version, does
not start with it; OpenGL is not changed; WPF draws by itself then. It wins over `HKCU\Software\Wine\Direct3D`, and a renderer in
`WINE_D3D_CONFIG` wins over it. On the EeePC it helps a program that copies many small pictures (12 times less CPU in a probe) and slows
down one that draws its whole picture itself, such as Age of Empires II (71 instead of 114 screen updates a second).

The word `ONECPU` (patch L0019) limits the program to the first processor it may use, before its own code runs. The wineserver applies
that to all its threads and to the programs that it starts, as Set Affinity in the Task Manager does.

The word `CPU=v2` (patch L0021) gives a 64-bit program the instructions that .NET 11 asks for and the EeePC's Atom N550 lacks: SSE4.1,
SSE4.2 and `POPCNT`. It does nothing on a processor that has them, and the box on the tab is grey there and for 32-bit programs, with
the text below it.

- The processor traps on such an instruction. ntdll's signal handler does its work with older instructions (`unix/emulate_v2.c`) and
  goes on behind it.
- A program asks for these features with the instruction `CPUID`, which does not trap. ntdll therefore replaces it with an undefined
  instruction of the same length in the program's own modules when it loads them, in memory only, and answers in the same handler. It
  changes the two bytes only where they are an instruction, not inside another one or in data (`cpuid.c`).
- `WINEDEBUG=+cpuemu` says what was replaced and emulated. `tools/bench/old-cpu/old-cpu.sh` starts Wine on an emulated PC without
  these features, as a newer development machine never uses any of this.

XP's own programs, such as Solitaire, are 32-bit: XP's Explorer shows them in `C:\windows\system32`, and so the tab saves that path,
but Wine runs them from `C:\windows\syswow64`. A program there therefore also has the entry of its `system32` path.

### Limits

Measured on the bench, 2026-12-23:

- **XP's "Run in 256 colors" is left out.** A game that sets 256 colors itself with DirectDraw works. A program that wants the screen to have
  them already, or a palette in GDI, does not find them (`tests/colors-256.c`; task 4b of the plan). XP's "Run in 640 x 480 screen resolution" is the window of that size here: the
  real screen's mode is not changed.
- A version for a program in the machine's `Layers` (`HKLM`) is not shown on the tab. A version chosen there wins over it, but it
  cannot be switched off there.
- **An entry belongs to the path, not to the file.** The same program started through another drive letter (`Z:\home\…` instead of
  `H:\…`) does not find it. Upper and lower case, and the short (8.3) name, make no difference.
- **Batch and PIF files have no tab**, unlike on XP. Wine runs them with `cmd.exe`, and an entry for the batch file is not looked at.
- **Only the version changes that a program is told.** What a newer Windows has and XP lacks is not added.
  Paint.NET 5.1.12's installer is the example: as on Windows 10 it gets past its version check, .NET 9 and Direct2D start, and then it
  stops with "Class not registered", because it uses `Windows.System.DispatcherQueue`, one of the modern Windows classes that Wine does
  not have.
- With one processor a program still reads the computer's real number of processors from `GetSystemInfo`. A program that starts one
  thread for each gets them all, on one processor.
- A program started by one that is limited to one processor is limited too, even if its own entry does not say so.
- **An emulated processor is slow where it is used much.** An instruction costs about 8 µs on the EeePC instead of a nanosecond. .NET 11
  uses about 1,600 of them to start, which is nothing; a program that counts bits in a loop all the time becomes very slow.
- Emulated are SSE4.1, SSE4.2 and `POPCNT`, for 64-bit programs. A program that needs AVX does not run. `CPUID` in code that a
  program makes while it runs, or in a function that its exception table does not list, still gives the real processor's answer.
  Floating point exceptions that a program switched on are not raised by an emulated instruction.
- Windows NT 4.0 is the one with Service Pack 6a; XP's tab had Service Pack 5.
- A program with an entry of its own takes nothing from the program that started it, not even settings its entry does not mention.
  Whether Windows does the same was not measured.

## Help and Support (`xp-explorer/helpers/helpctr.c`, `xp-explorer/help/`)

XP's Start menu (Help and Support), F1 on the desktop or in a folder window and a folder's Help » Help and Support Center
all run `"C:\windows\system32\helpctr.exe" -FromStartHelp` (syswow64 for the 32-bit shell). XP's own Help and Support
Center is not installed; in its place:

- `helpctr.exe` (built by `bridge-wm/build.sh`, put in syswow64 by `w4w extras`, `SYSTEM_HELPERS`) brings an open
  "Help and Support Center" window forward, or starts XP's `mshta.exe` (from the CD's `ie` group, beside IE6's engine in
  `Program Files\Internet Explorer`, with the same native DLL overrides as `iexplore.exe`) on `C:\xp\help\helpctr.hta`.
  Its arguments are ignored, except for the topics that our own parts name (`compatibility_tab`, `linux_services`): a new
  window then starts on that page.
- The pages are ours, in `xp-explorer/help/` (copied to `C:\xp\help`): plain HTML and CSS that IE6 shows. The HTA holds
  the banner and a Back, Forward and Home bar; the pages are in its iframe (`application="yes"`, so "Pick a task" may use
  `Shell.Application` to open Control Panel items). A link in the HTA itself would open in Internet Explorer, and the
  iframe's own history does not move in an HTA, so the frame keeps its own list of pages.
- The start page's "Did you know?" shows one item of the list in `trivia.js`, a random one first; Next goes through the
  others. It is the only place for trivia: the topic pages say how to use things (CLAUDE.md, "Help and Support explains
  how to use it").
- The icon is ours, `resources/help.ico` (drawn by `resources/help-icon.py` after the icon guide).

## Search and the Search Companion

Start » Search, F3 and a folder's Search button show XP's Search Companion with Rover the dog
([plan](../plans/search-companion.md)), all XP's own files, unmodified, from the CD:

- **File search itself** needs three keys that XP's shell32.dll writes in its own REGINST: the Search Results folder
  `{e17d4fc0-5564-11d1-83f2-00a0c90dc849}` and `{1f4de370-d627-11d1-ba4f-00a0c91eedba}` under `Desktop\NameSpace`, and
  `Explorer\FindExtensions`. `w4w extras` takes them from shell32's REGINST and imports them on the 32-bit side. Without
  them neither the Search Companion nor the older search pane finds anything.
- **The Search Companion** (`w4w extract` group `search`): `srchui.dll` and its XML and XSL pages, installed where XP's
  `srchasst.inf` puts them (`C:\windows\srchasst`), and turned on by its own `DllInstall` (`regsvr32 /n /i`), which writes
  the `FileFindBandHook` and `WebFindBandHook` values in HKCU. Without them the shell shows its older pane. Its pages are
  WD-xsl, which only XP's `msxml3.dll` runs, so that one is native in `xp-explorer.exe` only (staged from `C:\xp\native`,
  `builtin` everywhere else). Its controls ask oleacc for `CreateStdAccessibleProxyW` (Wine 0245).
- **Rover** is a Microsoft Agent character (`w4w extract` group `agent`, in `C:\windows\msagent`): extras registers it as
  XP's setup does, `agentsvr.exe /regserver` first and then `regsvr32` of its DLLs (`agentctl.dll` is left out, since it
  cannot register and is not needed). It is drawn in the shell's own process, inside the band, so there is no `agentsvr.exe`
  process and no window of its own for the WM.
- Without the files in the extraction, extras leaves all of it out, and the older pane is shown (and it finds files).

## The login screen (`greeter/`)

- `greeter/xp-greeter.c` (`.local/bridge/xp-greeter`, installed as `/usr/local/libexec/win4wine-xp-greeter`) is a LightDM greeter, drawn on its own X window without GTK. It reads images and strings as PE resources from the user's XP logonui.exe, msgina.dll,
  winlogon.exe and others (no code is run). `greeter/welcome.c` draws the screen with cairo and Pango, as for the lock screen
  and the logon and log-off screens; nothing in `greeter/` is Python any more.
- If needed files are missing, it switches to the ordinary greeter (lightdm-gtk-greeter) before connecting to LightDM.
- XP's screens while logging on and logging off are shown inside the session by `.local/bridge/xp-splash` (`greeter/xp-splash.c`). Until the shell has started it is
  the screen with just the large "welcome" that XP shows while starting. When the logon first has to bring the prefix up to date (`update_prefix()`;
  [development.md](development.md), "Updating an existing setup"), it says that LunaticOS is being updated, with XP's own "Installing update 3 of 20..."
  (`xpsp2res.dll`) below, also where `welcome_screen` is off. Without the greeter installed, it draws from this checkout's
  `.local/assets`.
- `greeter/cursors.c` (`.local/bridge/cursor-theme`) makes XP's cursors into an X cursor theme (`win4wine-xp`) from the
  user's user32.dll. The session hands it to Linux programs in `XCURSOR_THEME`, and to GTK also through XSETTINGS (`session/xsettings.c`,
  `Gtk/CursorThemeName`): GTK prefers a cursor theme in the user's `~/.config/gtk-3.0/settings.ini` (KDE Plasma and others
  write one) over `XCURSOR_THEME`, but XSETTINGS over that. If another XSETTINGS manager runs, it is left to that one.
  The supervisor also puts the theme's arrow on the root window (`xsetroot -cursor_name left_ptr`) before it starts the WM,
  and then starts the WM with `--keep-root-cursor` each time: the root's cursor shows wherever an X window has none of its own,
  and the WM's own root cursor, the core cursor font's black arrow, would replace XP's arrow, also when the WM is started again.
  The theme is looked for only where Debian's libXcursor looks: `~/.icons` and `/usr/share/icons`.

## DPI

- As in XP, DPI is set by `HKCU\Control Panel\Desktop\LogPixels` in the prefix (`w4w display --dpi`).
- The XP shell and Wine apps draw at that DPI themselves (patch 0061 makes them system DPI aware).
- The supervisor passes the same value to Linux apps (`session/dpi.c`): `Xft.dpi`, fontconfig's dpi, `XCURSOR_SIZE`, and at 192 and
  above GTK's `GDK_SCALE`.
- The Welcome screen's accounts scroll when there are more than fit between its two bands (five or more at 1024x600): Luna's
  scroll bar, the wheel and the arrow keys, as upstream measured them on XP SP3. A name that is too long ends in "...".
- "Turn off computer" on the Welcome screen has Hibernate in place of Stand By while Shift is down, as XP's has, where LightDM says
  that the computer can hibernate (`lightdm_get_can_hibernate`, which asks logind); H does it without Shift. Where it can hibernate
  but not stand by, the button is always Hibernate.
- The Welcome screen's DPI is set by `dpi` in `/etc/win4wine/greeter.json` (in XP, too, it is a machine-wide setting).

## Font smoothing (ClearType)

- XP's "Standard" and "ClearType" for "Use the following method to smooth edges of screen fonts" are set by `FontSmoothing` and
  `FontSmoothingType` (1 or 2) in the prefix's `HKCU\Control Panel\Desktop` (`w4w display --font-smoothing`). The default is
  "Standard", as in XP.
- With ClearType, patch 0062 draws the XP shell's and Wine apps' text the same way XP does.
  Sizes with embedded bitmaps, such as MS UI Gothic's (up to 22 pixels), do not get ClearType, as in XP.
- The supervisor also tells Linux apps to draw with RGB subpixels (`session/dpi.c`: `Xft.rgba`, fontconfig's `rgba`).
  Wayland apps (GTK and others) follow their own settings (GNOME's `font-rgba-order` and the like).
- The Welcome screen does not change.

## WPF programs

- .NET programs with WPF draw with Direct3D, as on Windows. On the EeePC's GMA 3150 their text and buttons come out in black
  boxes. `scripts/setup.sh --wpf-rendering software` (or `w4w display --wpf-rendering software`) makes them draw in software:
  `DisableHWAcceleration`=1 in `HKCU\Software\Microsoft\Avalon.Graphics`, Microsoft's own switch. It is off unless asked for;
  the prefix keeps it, and `hardware` turns it off again. Nothing but WPF reads it.

## The Wayland session (`wayland/`)

- `wayland/session.sh` creates the IPC directory (`WIN4WINE_IPC`), starts the patched labwc and runs the supervisor inside it (labwc's
  `-S`; when the supervisor exits, so does labwc).
- labwc takes the WM's role; the IPC files and proxy.exe are the same as in the X11 session. The supervisor does not start the WM; it
  sets the outputs' scale and position with `wlr-randr` and writes the primary monitor's name to `primary` in the IPC directory.
- Wine and the XP shell stay X11 clients of Xwayland. labwc shows Xwayland the outputs in real pixels, so the XP shell, drawn at its DPI,
  is shown one pixel per pixel even on an output scaled 1.5. Wayland apps draw at each output's scale.
- Details are in [wayland.md](wayland.md).
