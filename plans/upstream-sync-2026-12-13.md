# Taking upstream win4wine's work of 2026-12-08 to 12-13 into LunaticOS

Status (2026-12-13): **finished.** Tasks 1–6 done: ported on the bench, deployed and checked on the EeePC (repo d3a65e3), merge mark ("Merge upstream win4wine up to c64de10") up to `c64de10`. Task 1b (Hardware tabs, their 0296) put off. Next sync: `python3 tools/upstream-sync.py list` starts after `c64de10`.

## Why

Asked by the user on 2026-12-13 ("Please sync LunaticOS with upstream"). How: skill `upstream-sync`, record in
docs/upstream-sync.md. Previous sync: plans/upstream-sync-2026-12-08.md (merge mark `ce8cfd6`, our merge `313ea30`).

## What upstream has (read 2026-12-13, `upstream/master` = `c64de10`, tag v0.19.0)

184 commits since the last merge mark, **152 of them upstream's own** (`python3 tools/upstream-sync.py list`). One-line list
with sizes: produced by the loop in this plan's history (`git show --shortstat` per commit). Five large movements:

1. **The session in C instead of Python** (2026-12-08/09): supervisor, keyboard, settings helper, win4wine-wine, Linux apps,
   shell verbs, My Network Places, network drives and sharing, User Accounts, Samba setup, the Welcome/logon/log-off screens,
   the permission prompt, X cursor themes. `greeter/` and `session/` have no Python left. Their supervisor takes ~4 MB.
2. **The tools in Go** (`w4w/`, 2026-12-12): one static binary `.local/bin/w4w` replaces extract/, prefix/, xp-explorer's
   scripts, check-staged, patch-state, share-rights …; 469d155 removes 14 500 lines of Python. setup.sh downloads w4w from
   upstream's releases or builds it with Go 1.24. No Python left in upstream outside `tests/`.
3. **A Windows 2000 shell** (2026-12-12, from their PR #14), next to ReactOS and Windows 7, with Wine 0353–0359 and more.
4. **Windows 7 and ReactOS** work (Personalization, themes, pointer schemes, screen savers, User Accounts, network map …).
5. **Releases**: tags v0.18.0/v0.19.0, a prebuilt Wine from GitHub Actions that setup.sh downloads, patches renumbered into
   topical groups three times (c098950, fcdaf3a, 3366325, bda8181).

How far our Python moved from theirs (diff of ours against `10cd153^`, their last Python state): our additions are small in
the session (supervisor.py +39, settings.py +32, wine.py +18, wineenv.py +15, screen.py +10) and larger in the setup tools
(prefix/extras.py +317, extract/extract.py +55, xp-explorer/scripts/prefix.py +24, registry.py +10; prefix/xp_components.py
is ours only). Everything else on the minus side is their other shells.

## Sorting

### A. Session in C — **decision D1**

Take (XP parts): `10cd153` supervisor, `bff45a3` keyboard, `11ef9ed`, `023bddc` settings helper (p8), `28ae401`
win4wine-wine, `82a8bb7` Linux apps, `cae7e1a` shell verbs (p1), `156c9c3` Network Places, `cfadf77` network drives and
sharing (p1), `ef05a47` User Accounts and Repair (p1), `a74d8a4` Samba setup, `2286891` Welcome drawing library,
`73245c3` logon/log-off screens, `3510193` LightDM Welcome, `5b2c6b4` permission prompt, `65ae129` Python prompt gone,
`0dc2cf2` cursor themes, `902a3ee` greeter without Python, `9b9efec` setup reruns move the session off Python,
`e2e4e14` setup drops Python drawing packages.
Skip (other shells / Wayland): `4925f14`, `3fc6713`, `829cd12`, `689cc15`, `63148c6`, `e85a5b0`, `29178c9`.
Our own lines to carry into the C (see "How far" above): supervisor, settings, wine, wineenv, screen.

### B. Tools in Go (`w4w`) — **decision D2**

`23cee54` `0db2e15` `a1d6011` `9fc8967` `02be92d` `571938b` `5e2d407` `2c2431a` `65c7725` `31c67e9` `16bee64` `9e627a8`
`0dd727d` `31c134b` `9d0f9fe` `2de00c6` `0632da8` `469d155` `8f3127c` `b3ca015`. Skip the other shells' ports
(`b31ec89`, `3c9fcbf`, `86f0e27`, `6069dfc`, `47be74c`, `60f4407`, `1ebf91c`, `66b6b43`) and release downloads.
Taking it means: Go in setup.sh (Debian 13 has golang-go 1.24; build from source, not upstream's release binary, since
ours differs), our extras.py/extract.py/prefix.py additions ported to Go, CLAUDE.md's "Every fix reaches a fresh install"
table, the skills and our tools (tools/bench, tools/eeepc, tools/upstream-sync.py, check-staged hook) moved to the new names.

### C. Windows 2000 shell — **decision D3** (recommended: not taken, like ReactOS and Windows 7)

`82c9db7` `bc52714` `3a74947` `ccaa73a` `7d90b02` `b1fc86f` `46e976d` `3bfa400` `f612afa` `4ee1823` `24abd76` `afa6252`
`edc9aba` `e5f62ec` `8629435` `e5ee38d` `5d4ed8a` `e55847c` `01ae8b4` `191e3a7` `ab44ee8` `35343c6` `b6ec316` `70fe254`.

### D. Wine changes that help XP too (take; each checked on the bench)

`de53211` LR_LOADTRANSPARENT on RLE bitmaps, `38f8b47` WM_SETFONT and integral-height list boxes, `6080ec7` sizing from the
pointer / taskbar pointer outside the work area, `583aca7` desktop pattern set in another process, `081aeec` icons choose
and shrink images as Windows, `88fe164` classic caption gradient, `5cbc43b` gradients step (XP part only), `c70d15a`
system colours reach other processes on XP, `d5731a1` Wine 0043 input languages without error boxes, `fd54061` Wine 0200
(bitmaps from a surrogate; compare with our 0200), `70ab276` Wine 0201 part only, `166a6bb`, `3a5664c` XP's security zone
names from the media, `b7bd464` pointer schemes on XP, `e2e907b` EUDC editor (XP part), `2f4a6a8` Mouse/Keyboard Hardware
tabs list Linux devices, `9d484a7` MessageBeep part.

### E. Small XP and session fixes (take)

`0b09111` patch-state copies binary patches' files, `3daad7f` WM full screen on its own monitor, `e1e9e51` Task Manager
keys / keyboard after a minimize / time zone kept, `60ce812` remove proxy.c.orig and wm.c.orig, `8e3275e` window snapping
on by default, `61e0a69` XP runs its own Command Prompt, `3e40053` Japanese XP's Notepad FixedSys (cheap, low priority),
`0454896` (if tests/jet.c is ours). Later, if wanted: `07ddbd7` Wine with GStreamer (may help the parked wmplayer question in
plans/p2-bugs.md task 3; costs packages and size), `6ffa1ae` XComposite.

### F. Not taken

- Windows 7 and ReactOS: `3301390` `6458fbb` `c2961d4` `8333f04` `2a3ecb4` `90b99ca` `9d6c722` `6e9c8a8` `20e927f`
  `7c78c35` `c6d917d` `438d1fe` `7d7cfd7` `ebf0ea4` `1480dc2` `453d486` `0073280` `b9bee78` `1d3d93a` `c7e7a38` `a37e96a`
  `c113b01` `1b3d5ae` `4a23e13` `8a45a53` `5563a10` `9d4838f`.
- Their numbering and bookkeeping: `c098950` `fcdaf3a` `3366325` `bda8181` (renumbering; `numbers` keeps matching by
  name), `34ad70c` (their import of our patches).
- Releases and prebuilt Wine (ours has our own patches): `ac09c13` `9bfcf97` `b201083` `bde010b` `ca60307`.
- README/INSTALL rewrites around four shells: `1c7a6a9` `d7afd60` `21d78b4` `f0a07d6` `cdf0771` `f0e0750` `ea7f333`
  `4733080` `c64de10` (read for XP facts, written into ours by hand where useful).

## Decisions (asked and answered 2026-12-13)

- **D1 — session in C (A)?** Take: lower memory and faster helper starts on the Atom (one C supervisor ~4 MB instead of a
  Python interpreter per helper), and future upstream session work lands in C; costs carrying our ~115 lines of session
  changes into C and moving our bench tools. Skip: we keep Python, and every later upstream session fix must be translated
  back from C. *Recommended: take.* **Answer: take it.**
- **D2 — tools in Go (B)?** Take: no Python at all, future syncs of extract/prefix work apply directly; costs Go in setup,
  porting ~400 lines of our setup-tool additions, and rewriting CLAUDE.md, skills and tools around `w4w`. Skip (for now):
  setup keeps Python; upstream's later prefix/extract fixes must be translated from Go. Little runtime gain on the EeePC
  (setup-time tools), except the prefix staging at login.
  **Answer: take it.** w4w is built from source here (Go from Debian), never downloaded from upstream's releases.
- **D3 — Windows 2000 shell (C)?** *Recommended: not taken*, like the other non-XP shells. **Answer: not taken.**

- **D4 — the other shells' code inside the C and Go we take.** A trial cherry-pick of `10cd153` (2026-12-13, undone) shows
  their C keeps ReactOS/Windows 7 branches throughout (supervisor.c's shell table, screen.c's Windows 7 power plans, the
  lock screens; later commits add Windows 2000), and w4w has packages per shell. Our own changes in the three Python files
  `10cd153` replaces are only that (XP only) plus reaping zombies, which their C already does.
  - (a) *Strip them*, as we did in Python in `2fc82b8`: the code stays XP-only, but every port and every later sync
    conflicts wherever they touch those branches (most of their work is on the other shells).
  - (b) *Keep their code, disable the shells*: only XP in the shell table, the other shells' w4w commands and greeters not
    built or installed; their files and branches stay as dead code. Ports and later syncs mostly apply as they are.
  *Recommended: (b)* — the sync cost of (a) repeats with every sync, and the dead code costs nothing at run time.
  **Answer: (b), keep and disable.** How it is applied: code files take their content as of the ported commit, other-shell
  branches included; commits only about other shells are still skipped, so a later conflict in a shared file is resolved
  by taking their file and putting back only our own lines. Files we had deleted that only serve other shells (xp.sh,
  prefix/reactos.py, greeter/shell-lock.py, tests/reactos_*.py) stay deleted until a port needs them.

## Progress of task 2 (group A), in upstream's order

| Theirs | Ours | Notes |
|---|---|---|
| `10cd153` supervisor in C | `4d42a54` (+ `853fdfd` bench skill) | supervisor refuses non-XP shells; install.sh points xp-shell-session at `.local/bridge/supervisor` — **an existing install needs setup.sh again** |
| `bff45a3` keyboard in C | `a9ba0e7` | |
| `11ef9ed` docs | in `a9ba0e7` | our patches.md row changed there |
| `023bddc` settings helper in C | `f3b1115` | our zone fix taken from their `e1e9e51` port now |
| `3e40053` Japanese Notepad | `674a1fb` | their Wine 0293 → our **0229** (maybe); extras VERSION 54 |
| `28ae401` win4wine-wine in C | `03a606e` | `shell_find()` finds XP only (supervisor and win4wine-wine) |
| `82a8bb7` Linux apps in C | `cc8a276` | |
| `cae7e1a` iso-mount in C | `9baccce` | shell-verbs.c kept, not built (D4); extras VERSION 55 |
| `e85a5b0` disc opens in the folder shell | `cf5808f` | taken for XP too (same linux-launch.c) |
| `156c9c3` network shortcuts in C | `438992a` | |
| `cfadf77` network drives and sharing in C | `4bfad1b` | C keeps our names (lunatic-net, lunaticos-guest, lunatic*.dll); extras VERSION 56 |
| `ef05a47` User Accounts in C | `2fa138c` | org.lunaticos.account, 50-lunaticos-accounts.rules kept; setup.sh runs `account-setup`; extras VERSION 57; polkit-test.sh builds the C helpers; win4wine-network (Repair) built but unused |
| `a74d8a4` Samba setup in C | `b7539af` | our smb.conf markers and names; setup.sh runs `samba-setup` |
| `2286891` Welcome library | `afd86ba` | |
| `73245c3` logon/log-off screens in C | `addcf91` | w7-splash.py stays deleted; Dockerfile gets imagemagick (xp_splash test) |
| `3510193` LightDM greeter in C | `bf7d1d3` | tests/greeter_session.py not taken (shell choice) |
| `5b2c6b4` permission prompt in C | `6f18d79` | **our shield** drawn in permission-xp.c instead of their padlock; render test compares with our permission.py (128 pictures pass); polkit-test.sh builds the C prompt and tells prompts apart by process (a new prompt can get the old window's X id) |
| `65ae129` Python prompt removed | `dc699fe` | C prompt draws XP only (its Python fallback for other shells removed); test taken from theirs with our shield's check instead of the padlock's; prompt-profile.py removed |
| `0dc2cf2` cursor themes in C | `da0a777` | the theme is byte for byte our cursors.py's (77 files); other shells' branches unused (D4) |
| `902a3ee` greeter without Python | `e5c5ad3` | welcome.py, xpres.py and their comparison tests removed; greeter_layout.py gives the Python version's 48 results exactly (37 of them differ from XP's measured boxes, as before) |
| `9b9efec` setup moves old installs off Python | `e824089` | `greeter/install.sh --update` for XP's greeter only, run by every setup; session/install.sh already rewrote xp-shell-session each run (ours kept); INSTALL.md says to rerun setup after a pull |
| `e2e4e14` setup drops Python drawing packages | `b7726c4` | our list trimmed the same way; greeter/xdraw.py (no users) removed; tools/eeepc/README.md: the X tools need python3-xlib (the EeePC has it); simulated install on Debian 13 resolves |

## Progress of task 1 (groups D and E), in upstream's order

Wine changes are compiled per module when ported (`patch-edit.py make`) and tried on the bench after the Wine build of task 4.
`tools/upstream-sync.py delta` (`c1936d1`) turns their change of a patch into a source diff for ours.

| Theirs | Ours | Notes |
|---|---|---|
| `2f4a6a8` Hardware tabs | — | task 1b (needs parts of their 0211/0274) |
| `d5731a1` Wine 0043 input languages | `d59f1df` | XP only; our 0043 verdict no (opt-in); bench check in task 4: Text Services and Input Languages, change the default and remove a layout, no error box |
| `0b09111` patch-state and binary patches | `8a22a8c` | |
| `3daad7f` WM full screen on its own monitor | `8f42dd5` | Windows 7's Start-button overlays not taken; libxcb-randr0-dev in setup.sh, Dockerfile, debian.sh; wm_steps passes; a two-monitor check needs the EeePC with an external monitor or a real session (Xvfb's setmonitor did not take) |
| `9d484a7` sounds (XP part) | `e91cbdb` | session: startup sound at the first logon after boot, logon sound later, SystemExit at shut down; their Wine 0320 → our **0230** (maybe); Windows 7's scheme and startup sound not taken; bench: boot-id stamp written; MessageBeep tried in task 4 |
| `e1e9e51` Task Manager keys, keyboard after a minimize, zone kept | `9d79b59` | their import of our 12ced12, 864b829, 648cc7e, eb8ee90, 9c91ef7 (all in master); only the labwc keybinds are new, with our word `ctrl-alt-del` |
| `0454896` tests/jet.c without a plan reference | — | not taken: we have plans/jet.md |
| `60ce812` remove proxy.c.orig and wm.c.orig | — | nothing to do: the .orig files came with e1e9e51, not taken |
| `fd54061` Wine 0200 (theirs): bitmaps from a surrogate, one surrogate per class | — | not taken: found with Windows 7's Personalization (thumbnails from a DllSurrogate); XP's shell makes its thumbnails in process. A general COM fix (rpcss, combase), but one hunk builds on their 0167, which we never took; take both together if an XP program ever needs it |
| `70ab276` their 0201 list view positions (0328–0330 are Windows 7's) | `f2ad610` | our **0231** (good); `tests/listview-positions.c` fails with the current Wine on the bench, to pass with task 4's build |
| `de53211` their 0366 LR_LOADTRANSPARENT on RLE bitmaps | `84305d6` | our **0232** (good); general, found with Windows 2000 |
| `3a5664c` security zones' names from the media (XP part) | `61981cd` | their 0368 → our **0233** (no, XP session only); extras VERSION 58 writes XP's urlmon REGINST names; bench: the names are in HKCU and HKLM |
| `38f8b47` WM_SETFONT fits an integral height list box | `1b4ed47` | their 0369 → our **0234** (good, every program); user32 and comctl32_v6 compile; checked on the bench in task 4 |
| `6080ec7` size windows from the pointer; the taskbar's pointer may leave the work area | `8e56948` | their 0372 → our **0235** (maybe, every program); win32u compiles; task 4: XP's taskbar unlocked, sized a row at a time both ways |
| `583aca7` their 0373: the shell's desktop shows a pattern set in another process | — | not taken: only Windows 2000's Display Properties sets patterns (XP's has none), and it builds on their desktop.c, which differs from ours |
| `5cbc43b` their 0374 Windows 2000 menu bar, 0375 gradient steps | `718e138` | 0374 not taken (Windows 2000 shell only); 0375 → our **0236** (maybe, every program); win32u compiles |
| `081aeec` their 0376 icon colour count, 0377 icon shrink by averaging | `88e6c93` | our **0237** (good) and **0238** (maybe), every program; user32 compiles; task 4: FreeCell's and Minesweeper's small icons in XP's Start menu and taskbar |
| `88fe164` their 0378 classic caption's gradient edges | `16af418` | our **0239** (good, every program); win32u compiles; task 4: a window in XP's Windows Classic style |
| `c70d15a` system colours set in one process reach the others on XP | `928a6f4` | their whole 0340 (a Windows 7 patch we never had; this commit widened it to every shell) → our **0240** (maybe), applied with fuzz, the enum entry moved before the driver range, comment about XP; win32u and user32 compile; task 4: change XP's colour scheme (Windows Classic style) and see the taskbar follow |
| `b7bd464` pointer schemes on XP | `6cbd3ba` | ACCESSOR.INF's `MousePoint` in xp_components (11 schemes, 72 cursors; the values keep XP's quotes), `banana.ani` in extract's accessories check, extras VERSION 59; their whole 0333 and 0343 (Windows 7's, which we never had) → our **0241** (no), with fuzz, Windows 2000 dropped from the check; user32 and win32u compile. ReactOS part not taken. 0240's opt-in column corrected to yes. Task 4: `extract.py --missing` on the bench, then choose Dinosaur in the Mouse dialog with Notepad open |
| `e2e907b` EUDC: the Private Character Editor (their 0379–0381) | — | not taken: end-user-defined characters serve the Far East code pages; English XP's SYSSETUP.INF takes the editor out of the Start menu (CLAUDE.md: Japanese XP is low priority), and their 0380 conflicts with our font.c. Its tooltip fix (`inf.expand`) is not needed: English XP's tips are `@shell32.dll,-N` and already work |
| `8e3275e` window snapping on by default in every shell | — | not taken: snapping is not XP's; docs/original-features.md keeps it off by default (`window_snap: true` turns it on) |
| `166a6bb` their 0252's comment names their 0251 | — | nothing to do: our 0181 already names our 0179 |
| `61e0a69` XP runs its own Command Prompt | — | moved to task 3: it changes only w4w's Go (`xpcomponents.go`, `extras.go`, `extract.go`) |

Patches a port touches get the `Upstream:` header line from their row if they lack it (197 lacked one on
2026-12-13; the hook refuses otherwise): 0162 (good), 0189 (no) so far.

Follow-ups found on the way: `tools/eeepc/login-time.py` imports the Python supervisor to time each step; it needs a new
way (status.json and log times) before the EeePC measurement in task 5.
`tools/eeepc/prompt-profile.py` profiled the Python prompt's start; it went with the Python prompt (`65ae129`), as
`prompt-time.py` (which now matches `xp-permission`) times the C one on the screen.

## Progress of task 3 (group B, w4w), in upstream's order

| Theirs | Ours | Notes |
|---|---|---|
| `23cee54` `0db2e15` `a1d6011` `9fc8967` `02be92d` `571938b` `5e2d407` `2c2431a` `65c7725` `31c67e9` `16bee64` `9e627a8` `0dd727d` `31c134b` `9d0f9fe` | `1093969` … `d83bba7` | cherry-picked; only w4w/ files. 31c134b's README section on shellprefix (Windows 7/ReactOS) left out |
| — | `4c1b7db` w4w: only XP's commands | the foundation's stubs for extract-win7/win2k/reactos and win7/reactos/win2k, and `extract-version`, removed (D4: their ports are skipped). gofmt, vet, test on amd64; 386 and arm64 build (Debian 13's golang-go 1.24.4 in image `win4wine-go:trixie`, built from a two-line Dockerfile: debian:trixie + golang-go) |
| not taken | | `b31ec89` `3c9fcbf` `86f0e27` `6069dfc` `47be74c` `5563a10` `60f4407` `1ebf91c` (other shells' ports), `b201083` (release downloads), `bda8181` (their renumbering) |
| — | (this commit) | our Python's changes since `23cee54^` ported into the Go (`git diff 23cee54^ master -- FILE`): extras (RegisteredOwner, Help and Support, ncpa stand-in, Start_ShowNetConn, sysdm.cpl, advanced_options, lunatic* names, VERSION 59; without Network Connections, device INFs, EUDC), extract (our FILES and checks), media, xp_components (MousePoint), xp-explorer prefix.py, xpreg, check-staged (our verdict checks), share/show-rights, display, stage. Then: Python and Go on two new bench prefixes, compared (files, registry) |
| `2de00c6` run w4w instead of the Python scripts | (this commit) | setup.sh builds w4w from source with golang-go (a package now, in place of python3/python3-gi/gir1.2-*), never a release download; its extract, media, create, display, extras, pins, stage and session-config calls are w4w's; the ea_inode probe after the Tools step. wine/container-build.sh's image has golang-go in place of python3, and --deploy reads the EeePC's digest through w4w. supervisor: `w4w stage`; its dead Python welcome and lock-screen paths for other shells removed. Not taken: release.sh, xp.sh (gone in ours), the other shells' greeter installs. Bench: bridge builds without warnings, the session stages through w4w and shows the desktop |
| `0632da8` tests of the Python modules to Go | `4efbad0` | ReactOS/Windows 7 tests not taken; go test passes; bench: dacl_backup 3 OK, xp_language en OK, extraction_integration PASS |
| `469d155` remove the Python scripts | `ebd4d98` | extract/, prefix/*.py, xp-explorer/scripts/, check-staged.py, progress.py, patch-state.py, share/show-rights.py and our tools/eeepc/dacl-backup.py (w4w dacl-backup) gone; the other shells' files it touched stay gone; comments name the w4w commands. Ours: w4w/build.sh builds in a Debian container (image win4wine-go:trixie) where Go is missing (this machine; about 1 s, so the pre-commit hook stays quick); bench.sh builds w4w on up and sync and runs w4w create/display/extras/pins/stage; wine/patch-edit.py runs w4w patch-state; CLAUDE.md's table and the skills (bench, eeepc, wine-patch, upstream-sync) name the w4w commands. Bench: golang-go installed by hand in w4w-sync; sync builds w4w, `prefix` and `start` work |
| `8f3127c` docs: w4w commands | `7516206` | English docs written by hand: development.md's layout (w4w/ for extract/ and prefix/*.py), build steps, `.local/bin/w4w patch-state`, test table (`go test ./...`, xp_language, extraction_integration; samefile/share_rights rows gone), stage/display/hive-to-reg; architecture/design/patches/INSTALL names; w4w/README.md notes the container build and test command; bench.sh, eeepc skill, LOG.md head, patch-edit comment. Other shells' docs and .github/readme dropped |
| `b3ca015` xp-prefix runs linux-apps | `2be647c` | as theirs; go vet/test pass. `w4w xp-prefix` (upstream's xp.sh) is not used by our setup |
| `61e0a69` XP's own Command Prompt | (this commit) | XP part only (cmd.exe in xp-components' SystemFiles and Native, the accessories check, extras `Version` 60); Windows 7's part not taken. Bench: `.local/assets` and sync-1208's brought up to date with `--missing`/`--only` (in the bench image, which has 7z), `bench.sh prefix` installed cmd.exe in system32 and syswow64 with `cmd.exe=native`; Win+R `cmd` opens XP's ("Version 5.1.2600"), `ver` and `dir C:\` work |
| next | | task 3 done; task 4 |

Building w4w here: `docker run --rm -e GOCACHE=/src/.local/go-cache/build -e GOTOOLCHAIN=local -e CGO_ENABLED=0 -v $PWD:/src -w /src/w4w win4wine-go:trixie go build -trimpath -o /src/.local/bin/w4w .` (rootless Docker: the files stay the user's). The XP ISO is here as `.local/media/xp.iso`: `extract --missing` gives the bench's assets MousePoint's cursors for task 4.

Other packages ported (2026-12-13), compared with the Python where no Wine is needed: extract (an extraction of xp.iso by both is identical, 500 files; `--missing` alike), xp-components (665 lines identical), xpreg (hive_entries on the HIVE*.INF and accessor.inf, REGINST of shell32 and urlmon identical), check-staged (10 cases, same status and messages), xpprefix (mshta.exe overrides, our patch numbers; needs Wine to compare), display (XP only), sharerights (help text), xpnetwork removed (ours has no xp_network.py). extras ported too (VERSION 59, RegisteredOwner, help, ncpa, Start_ShowNetConn, sysdm.cpl, advanced_options, lunatic* names; without Network Connections, device INFs, EUDC): registry() for en and ja and advanced_options identical to the Python. Whole w4w: gofmt, vet, test, 386 and arm64 pass; built to .local/bin/w4w. Compared on the bench (w4w-sync, ~/cmp): a new prefix made by the Python (create, display, extras, linux-apps, pins) and one made by w4w give the same output, the same files (only the shortcuts' embedded folder times differ) and the same registry (only the random MachineGuid, ContainerId and VideoID differ). Committed as "w4w: LunaticOS's changes to the Python, in the Go". media keeps their extra Windows 7 helpers (harmless); xpprefix's accessoryLink gives ours' paths on English media.

## Tasks

| # | Task | Status |
|---|---|---|
| 1 | Groups D and E: XP Wine fixes and small fixes, one commit each, bench | **done** 2026-12-13 (table "Progress of task 1"; each module compiled, the bench checks with the full build in task 4) |
| 2 | Group A: session in C, our session lines carried over, bench, tests | **done** 2026-12-13 on the bench (`4d42a54` … `b7726c4`, table above) |
| 1b | `2f4a6a8` Hardware tabs list Linux mice and keyboards (their Wine 0296): its own port | **put off** 2026-12-13, not in this sync: a trial on the tree (undone) left rejects in devinst.c, misc.c and stubs.c, because their 0296 (2444 lines) builds on about 2900 lines of their Windows 7 device patches we never took: 0211 Devices and Printers (1810, CM_Get_DevNode_Status_Ex in devinst.c, the class image lists), 0274 network components (815, class install parameters), 0221 (203) and 0265 (65), and pSetupLoadIndirectString. Worth a plan of its own (XP's Mouse and Keyboard Hardware tabs); docs/upstream-sync.md lists it as not taken yet |
| 3 | Group B: w4w, our setup-tool lines carried over, setup.sh, docs, skills | **done** 2026-12-13 on the bench (`1093969` … `686f133`, table "Progress of task 3"); w4w built from source with Debian's golang-go (`w4w/build.sh`, in a container here) |
| 4 | Wine build, bench check of new patches; showcase pictures of what is visible (pointer schemes, classic caption, gradients, icons, XP's Command Prompt) | **done** 2026-12-13 on the bench ("Progress of task 4"); 0235 and 0230 to check on the EeePC; showcase pictures to be taken on the EeePC after the deploy |
| 5 | EeePC deploy (ask first), memory/start time measured against before | **done** 2026-12-13 on the EeePC (repo d3a65e3, "Progress of task 5"): setup.sh, C greeter, session up; 0235 works (the user), the logon sound plays at 13 % volume; 10.2 s to the taskbar, 370 MB PSS (408 before); showcase pictures taken there |
| 6 | Merge mark `-s ours` up to `c64de10`, row in docs/upstream-sync.md | **done** 2026-12-13 (the merge commit, with the user's go-ahead; docs/upstream-sync.md's row, "Not taken" and patch numbers) |

## Progress of task 4 (Wine build and bench check)

- 2026-12-13: all 241 patches apply to an unmodified Wine 11.0 (`.local/bin/w4w patch-state DIR wine/patches --apply` on a
  clean worktree of `.local/wine-upstream`).
- Both extractions here (`.local/assets`, and `.local/sync-1208/.local/assets`, which the container `w4w-sync` mounts) were
  brought up to date from `.local/media/xp.iso` with `w4w extract --only` for what `--missing` listed, run in the bench
  image (it has 7z; this machine has none): MousePoint's cursors and XP's cmd.exe are in both.
- Full build: `wine/container-build.sh` (its image now has golang-go), log `.local/tmp/wine-build-sync1213.log`: **built**
  2026-12-13, exit 0, no errors, install digest d93a5fd4… = the series' (debug build). Bench image rebuilt on it and a new
  container `w4w-1213` made (`bench.sh image`, `bench.sh up w4w-1213`, log `.local/tmp/bench-up-1213.log`).
- `bench.sh start w4w-1213`: "XP shell up after 5 s", desktop and Start menu as before. A bench-driver agent is going through
  pointer schemes (0241), a classic colour scheme reaching an open Notepad and the classic caption (0239, 0240), taskbar
  resizing (0235) and XP's cmd; pictures to `.local/tmp/check1213/`. `listview-positions-test.exe` (0231) is compiled in
  the container and runs after it. `tests/build.sh` itself stops in the bench at `tests/font_parser.py`, which reads
  `.local/wine-upstream/dlls/uxtheme/msstyles.c` (the bench copy has no Wine source): an old limit, not this sync's.
- **Bench results (2026-12-13, `w4w-1213`, Wine d93a5fd4…), pictures in `.local/tmp/check1213/`:**
  - 0241 pointer schemes: passed. Mouse Properties' Pointers tab lists XP's 11 schemes (system schemes); Dinosaur applies, the
    previews show its cursors. Right after going back to "(None)" in the same dialog its previews were partly blank; opened
    again, "(None)" shows the standard pointers as with the old Wine. Minor, not followed up.
  - 0240 and 0239: passed. Windows Classic style with Rose changed an already open Notepad at once (caption, frame, taskbar);
    the active caption has its gradient left to right. Back to the XP style it all returns. The dialog's own preview drew a
    blue caption for Rose: XP's preview, not looked into.
  - 0235 taskbar resizing: **not checkable on the bench**. A drag of the unlocked taskbar's top edge with xdotool does not
    resize it, on the old Wine (`w4w-sync`, 12-08) just as on the new one: a limit of driving the bench, not a regression.
    To try by hand on the EeePC.
  - 0231: `listview-positions-test.exe` PASS (positions kept after the first paint).
  - 0233: XP's zone names are in the prefix (`Zones\0`–`4` DisplayName "My Computer" … "Restricted sites").
  - 0043: Text Services and Input Languages opens from Regional and Language Options without error boxes.
  - XP's cmd: passed (`ver`: "Microsoft Windows XP [Version 5.1.2600]").
  - 0230 sounds: the bench has no sound device; to check on the EeePC.
  - A Wine Mono prompt seen during the checks came from a `~/.wine` that a hand-run `wine` without `WINEPREFIX` made in the
    container (a second wineserver), not from the session; ended and deleted.
- Next, once it is built: a new bench container on `.local/wine-install` (`bench.sh up NAME`, or `w4w-sync` rebuilt) and the
  checks: 0043 input languages without error boxes; 0230 sounds; `tests/listview-positions-test` (0231) PASS; 0233 zone
  names; 0235 taskbar resizing; 0236–0239 icons, gradients and the classic caption; 0240 a colour scheme reaches running
  programs; 0241 a pointer scheme (Dinosaur) with Notepad open; XP's Command Prompt. Then showcase pictures (skill
  `screenshots`) for the visible ones, and push.
- Left as it is: the comments in Wine patches 0141, 0154, 0172 and 0233 still name `prefix/extras.py` (now `w4w extras`);
  changing them changes the series' digest and so forces a rebuild, so they wait for the next real change to those patches.

## Task 5 (EeePC), prepared 2026-12-13

- Read there (no change): logged off, `sudo -n` works, checkout at `eb7ee9d` (only plan commits behind `origin/master`), a
  debug Wine (digest 700fea8d…), prefix extras 53, no Go. The XP ISO is `~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso`.
- Steps, once task 4's build passes the bench: push; `wine/container-build.sh --deploy 192.168.1.9` (debug, as there); there
  `git fetch fork && git checkout -B master fork/master`, then `scripts/setup.sh --media ISO` (installs golang-go, builds
  w4w and the bridge, `--missing` extraction (accessories: MousePoint and cmd.exe), extras 60, stage, session),
  logged in LOG.md. Then the user logs on; checks: the session starts (C supervisor, C greeter), pointer schemes, cmd,
  colours; warm login time from the log files to the taskbar and `login-time.py processes` at 14.8 minutes, compared with
  tools/eeepc/README.md's table.
- `tools/eeepc/login-time.py run` imports the Python supervisor, retired in task 2 (session in C): only `copy` and `processes`
  still work. Reworking `run` for the C supervisor is left for plans/performance.md; noted there when this plan finishes.

## Progress of task 5 (EeePC, 2026-12-13)

- Pushed `b6cc31d`; the EeePC's checkout moved to it, then to `d3a65e3`.
- The first `container-build.sh --deploy 192.168.1.9` copied nothing: its remote check ran `w4w/build.sh --path` there, and
  the EeePC had no Go yet. Fixed in `d3a65e3` (the note compares git's tree of `wine/patches`, needs only git). The second
  deploy swapped in Wine d93a5fd4… (debug, as before; the previous install is `.local/wine-install-old`).
- `scripts/setup.sh --media ~/Images/en_windows_xp_…iso` started there, logged off, detached (`setsid nohup`), log
  `~/setup-1213.log`, exit status in `~/setup-1213.exit`.
- setup.sh there: exit 0 in 1348 s (`golang-go`, `libxcb-randr0-dev`, w4w built, `cmd.exe` and the pointer schemes extracted,
  extras 60, stage). LightDM restarted (no session) so that the C Welcome screen runs (`win4wine-xp-greeter`). LOG.md entry
  and its "Current state" rows (Wine, display manager, prefix, Go) written.
- **Next: the user logs on** (the session needs their password). Then: the session starts (C supervisor); sounds (0230);
  taskbar resizing by hand (0235); pointer scheme, Command Prompt; the start time from the log files to the taskbar and
  `login-time.py processes` after 14.8 minutes, against tools/eeepc/README.md's table; showcase pictures there.
- 2026-12-13, the user logged on: **no sound heard** at the logon (0230, being looked into); **taskbar resizing works** (0235,
  passed); the machine is free for the measurements and pictures (the screen saver may start); the merge mark (task 6) has
  the user's go-ahead.
- **Sound (0230):** the supervisor played `WindowsLogon` at 16:03:25 (its boot-id stamp was written then), PulseAudio had
  started at 16:03:13, and `playsound.exe WindowsLogon` run again by hand in the session's environment makes a stream that
  reaches the sink (`pactl list short sink-inputs`, the sink RUNNING). The sink's volume is 13 % (−53 dB), so the sound most
  likely played too quietly to hear. Nothing to fix in the sync; the volume is the user's.
- **Start time:** Welcome screen 16:03:15.31 (welcome.log made) to the taskbar 16:03:25.49 (`status.json` `xp-shell`):
  **10.2 s** (the warm logins before: 9.3–10.1 s). The first login after setup.sh and a LightDM restart.
- **Memory at 14.8 minutes** (16:18:13, one folder window, the screen saver kept off with a 1 px pointer move every 3
  minutes): **370 MB PSS** without `login-time.py` (408 MB at the last measurement), `free` used 654 MB (715), 40 processes,
  `AnonHugePages` 96 MB. Largest: redshift-gtk 95.8 (the user's), xp-explorer.exe 57.7, wineserver 43.9, pulseaudio 28.7,
  xptray.exe 16.0, proxy.exe 15.5, xp-lock 13.9 (C; `xp-lock.py` was 33.5), tray 9.3 (C; `tray.py` was 30.7), supervisor
  7.6. In tools/eeepc/README.md's table.
- **Showcase** (EeePC, 2026-12-13): [Mouse pointer schemes](../docs/showcase.md#mouse-pointer-schemes)
  (`pointer-schemes-list.png`, `pointer-schemes-dinosaur.png`; selected and cancelled, the user's scheme stays Windows Default),
  [Colour schemes reach open windows](../docs/showcase.md#colour-schemes-reach-open-windows)
  (`classic-scheme-running-window.png`; Windows Classic style and Rose applied, then Windows XP style and Default (blue) applied
  again, as they were), [XP's own Command Prompt](../docs/showcase.md#xps-own-command-prompt) (`command-prompt.png`).
  An Alt+F4 that reached the desktop opened Turn off computer; cancelled.
- Finding, not followed up: Display Properties' preview draws a blue active caption for the classic Rose scheme (bench and
  EeePC), while the real windows take Rose's colours. Not seen before because classic schemes were not tried; whether the
  old Wine does the same is not known.

## As built

- Differs from the plan: `container-build.sh --deploy` needed w4w on the target and was fixed during task 5 (`d3a65e3`).
- Left for later: their 0296 (Hardware tabs, task 1b); 07ddbd7 and 6ffa1ae (Wine with GStreamer and XComposite, for
  Windows 7's games); `tools/eeepc/login-time.py run`, which still imports the Python supervisor (its `copy` and
  `processes` modes work), belongs to plans/performance.md; the comments in Wine 0141, 0154, 0172 and 0233 that name
  `prefix/extras.py`; the classic Rose preview's blue caption in Display Properties.
- **User, 2026-12-13 (after the sync):** take the three left-over features too, in a plan of their own for a fresh session:
  their 0296 (Hardware tabs list Linux mice and keyboards, with the parts of their 0211, 0274, 0221 and 0265 it needs) and
  07ddbd7 / 6ffa1ae (Wine built with GStreamer and XComposite). A prompt for that session was handed to the user.
