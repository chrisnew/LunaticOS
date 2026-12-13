# XP's Search Companion with Rover

Status (2026-12-13): **finished**; on the EeePC since 2026-12-13 (repo e52e215, Wine 0245, extras 63). D2 answered by
the user (2026-12-13): **A, keep Rover on**, as XP's default. Follow-ups, not started: why idle Rover costs a fifth of one
CPU (likely Wine's, see "Task 7 results"; the user wants it looked at in a fresh session, as `plans/rover-idle-cpu.md`),
and "Local Hard Drives" without Z: (only if the user asks).

Start » Search (and F3, and the toolbar's Search button) shows XP's **older search pane** ("Search for Files and Folders",
"Containing text", "Search Options >>": the Windows 2000 look), not XP's **Search Companion** with Rover the dog, its
"What do you want to search for?" links and its balloon. The goal: the Search Companion as on a real XP, with Rover, on the
EeePC, fast enough to show at the event.

## Findings (2026-12-13)

- The EeePC's screen (Search open in the shell) shows the older pane. XP's own `shell32.dll` draws it; Wine draws none of
  it. Real XP shows the same pane when the Search Companion is turned off (`HKCU\Software\Microsoft\Windows\CurrentVersion\
  Explorer\CabinetState`, `"Use Search Asst"="no"`).
- The Search Companion is not part of shell32. XP's setup installs it separately, and **none of it is in the prefix**: the
  EeePC's live prefix (`~/win4wine/.local/prefix`) has no `C:\windows\srchasst`, no `C:\windows\msagent`, and no registry
  entry that names `srchasst`, `srchui` or `agentsvr`. `w4w extract` takes none of these files.
- Not checked yet: by which class or setting shell32/shdocvw decide between the two panes. Task 2 finds it with traces.
  The working assumption: the Search Companion's class cannot be created, so XP falls back to the older pane.

What XP's setup does, from the SP3 CD (`en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso`, on the
EeePC in `~/Images`; its INFs were unpacked into the scratchpad on 2026-12-13 and are not kept):

| Part | INF | What it does |
|---|---|---|
| Search Companion files | `SRCHASST.INF` `[DefaultInstall]` (SYSSETUP.INF runs it: `srchasst.inf,DefaultInstall`) | Copies `msgr3en.dll`, `nls302en.lex`, `srchctls.dll`, `srchui.dll` to `%windir%\srchasst\`; `courtney.acs`, `earl.acs`, `rover.acs` to `%windir%\srchasst\chars\`; 30 `.xml`/`.xsl` files (`[SearchAssistantCacheFiles]`: `balloon.xsl` … `lcltechy.xml`) to `%windir%\srchasst\mui\0409\` (the folder is the LCID, `[Strings] LCID`) |
| Its registration | `SYSSETUP.INF` line 1151: `25,%SRCHASST%,srchui.dll,2` | Flag 2 = `DllInstall` only (no `DllRegisterServer`), in `%windir%\srchasst` |
| Microsoft Agent (Rover is an Agent character) | `SYSSETUP.INF` lines 1179–1186 | `DllRegisterServer` of `agentctl.dll`, `agentdp2.dll`, `agentdpv.dll`, `agentmpx.dll`, `mslwvtts.dll`, `agtintl.dll`, `agentsr.dll`, `agentpsh.dll` in `%windir%\msagent`. `AGTINST.INF` (Agent's own, older) also runs `AgentSvr.exe /regserver` |
| MUI entries | `HIVESYS.INF` 8136, 9072 | `Nls\MUILanguages\RCV2\srchui.dll` and `agentdpv.dll`: resource checksums, probably not needed |

Files on the CD (`I386/`, compressed `*.XX_`, LAYOUT.INF names): `SRCHUI.DL_` (726 KB unpacked), `SRCHCTLS.DL_`,
`MSGR3EN.DL_` (3.1 MB), `NLS302EN.LE_` (4.4 MB), `ROVER.AC_` (1.9 MB), `COURTNEY.AC_`, `EARL.AC_`, `SRCHASST.IN_`, the
30 XML/XSL files (for example `INTRO.XM_`, `BALLOON.XS_`), `AGENTSVR.EX_`, `AGENTCTL.DL_`, `AGENTDP2.DL_`, `AGENTDPV.DL_`,
`AGENTMPX.DL_`, `AGENTANM.DL_`, `AGENTSR.DL_`, `AGENTPSH.DL_`, `AGTINTL.DL_`, `AGTCTL15.TL_`. `mslwvtts.dll` was not found
in LAYOUT.INF: task 1 checks.

What the Search Companion needs at run time (to be confirmed in tasks 2 and 3):

- IE6's HTML engine in the shell: already there. `w4w/internal/extras` `ieEngineHosts` gives `xp-explorer.exe` IE's
  `mshtml`, `jscript` and the rest natively since plans/mshtml.md.
- An XML parser with XSLT: its pages are XML turned into HTML with XSL. Wine's builtin `msxml3` first; XP's `msxml3.dll`
  (`MSXML3.DL_`, `MSXML3R.DL_`) is on the CD as a fallback for `xp-explorer.exe` only.
- Microsoft Agent for Rover: `AgentSvr.exe`, an out-of-process COM server, draws the character in a shaped window without a
  frame. The WM and proxy must leave that window without an XP frame and off the taskbar.

## Risks

- A crash in srchui, mshtml or msxml inside `xp-explorer.exe` ends the whole shell (the supervisor restarts it, closing
  every folder window).
- Speed: the Search Companion was slow to open even on real XP hardware. On the Atom N550, with Wine's XSLT, it may take
  seconds. Measured in task 7.
- Agent's animation costs CPU while Rover idles (he scratches, sleeps, wags). Measured in task 7.
- Wine bugs in msxml3's XSLT or in shaped windows would need Wine patches (skill `wine-patch`).

## Decisions

### D1: if the Search Companion works but Rover does not

Answer (user, 2026-12-13): **C, patch Wine** until Rover works. No time box was set: there is no fall-back to A or B
without asking the user again.

| Option | What it means |
|---|---|
| A. Search Companion without a character | XP's own setting "Without an animated screen character" (Change preferences); setup turns it on. Looks like XP, no Agent |
| B. Keep the older pane | `"Use Search Asst"="no"`; no change visible |
| **C. Patch Wine until Rover works (chosen)** | Task 4: Wine patches (and WM rules) until Rover shows as on XP |

### D2: EeePC speed

Answer (user, 2026-12-13): **benchmark it, then the user decides** after trying it on the EeePC: ship it as it is, ship it
without the character (D1 A), or keep the older pane. No numeric limits decide it; task 7 measures (open time, CPU with
Rover idle, shell RSS), writes the numbers here, and then asks the user to try Search on the EeePC and make the call.

## Tasks

| # | Task | Status | Where |
|---|---|---|---|
| 1 | Fetch the files from the CD on the EeePC into `.local/search-research/` (read only there) | done 2026-12-13 | here + EeePC (read only) |
| 2 | Bench by hand: Search Companion files and `srchui` `DllInstall` in a bench prefix; does the pane show? Find out what shell32 asks for | done 2026-12-13 | bench |
| 3 | Bench by hand: Microsoft Agent; does Rover show, framed or not, on the taskbar or not? | done 2026-12-13 | bench |
| 4 | Fixes the tasks 2–3 found (Wine patches, WM/proxy rules), each its own commit | done 2026-12-13: Wine 0245 (oleacc) | bench |
| 5 | Into setup: `w4w extract` groups `search` and `agent`, `w4w extras` installs and registers them, `Version` raised | done 2026-12-13: extras 62 (file search) and 63 | bench |
| 6 | Showcase: bench pictures, `docs/showcase.md` section | done 2026-12-13; EeePC pictures since task 7 | bench, EeePC |
| 7 | EeePC (ask the user first): `setup.sh`, open time, CPU with Rover idle, shell RSS; EeePC pictures replace the bench ones | done 2026-12-13 (EeePC); D2: A, keep Rover on | EeePC |

### Task 1: the files from the CD

The XP CD is only on the EeePC. Reading it there changes nothing (no question to the user needed). `7z x -so` streams one
file to stdout.

```sh
cd ~/Work/private/win4wine            # the checkout
mkdir -p .local/search-research/cd
ISO='~/Images/en_windows_xp_professional_with_service_pack_3_x86_cd_vl_x14-73974.iso'
ssh 192.168.1.9 "7z l $ISO" | grep -i -E 'I386/(SRCHUI|SRCHCTLS|MSGR3EN|NLS302EN|ROVER|COURTNEY|EARL|SRCHASST|AGENT|AGT|MSLWVTTS|MSXML3)' \
    | awk '{print $NF}' > .local/search-research/cd-list.txt
for x in BALLOON.XS_ BAR.XS_ CHARCHSR.XM_ CHARCTXT.XM_ ERROR.XM_ FINISH.XM_ INDXSVC.XM_ INETFIND.XM_ INETOPTS.XM_ \
         INETPREF.XM_ INETSRCH.XM_ INTENTS.XM_ INTRO.XM_ LCLADV.XM_ LCLADVD.XM_ LCLADVDF.XM_ LCLADVMM.XM_ LCLCOMP.XM_ \
         LCLDATE.XM_ LCLDOCS.XM_ LCLKWRDS.XM_ LCLLOOK.XM_ LCLMM.XM_ LCLMODE.XM_ LCLOTHER.XM_ LCLPROG.XM_ LCLRFINE.XM_ \
         LCLSIZE.XM_ LCLSRCH.XM_ LCLTECHY.XM_; do echo "I386/$x"; done >> .local/search-research/cd-list.txt
wc -l .local/search-research/cd-list.txt
while read -r f; do
    ssh -n 192.168.1.9 "7z x -so $ISO '$f'" > ".local/search-research/cd/$(basename "$f")"
done < .local/search-research/cd-list.txt
ls -l .local/search-research/cd | awk '$5 == 0 {print "EMPTY:", $NF}'
```

Expected: about 52 lines in `cd-list.txt` (AGENT* nine, AGT* two, SRCH* three, MSXML3* two, three characters, MSGR3EN,
NLS302EN, 30 XML/XSL), no `EMPTY:` line. If a name in the 30 is missing on the CD (empty file), note it here and go on.
Note here whether `MSLWVTTS` is on the CD.

Unpack them (the bench image has `cabextract`; files that are not compressed are copied as they are):

```sh
mkdir -p .local/search-research/files
docker run --rm -v "$PWD/.local/search-research:/r" w4w-bench:trixie sh -ec '
    cd /r/cd; for f in *; do cabextract -q -L -d /r/files "$f" 2>/dev/null || cp "$f" /r/files/$(echo "$f" | tr A-Z a-z); done'
ls -ln .local/search-research/files | head -70
```

Expected (sizes from LAYOUT.INF): `srchui.dll` 726078, `srchctls.dll` 58434, `rover.acs` 1861820, `agentsvr.exe` 256512,
`agentctl.dll` 214016, `intro.xml` 563, `balloon.xsl` 34671. Owned by your user; if root, `sudo chown -R "$USER"
.local/search-research`.

**Done when** the files are there with these sizes. Nothing to commit (`.local/` is not in Git); update this plan
(`plans: search companion task 1, the CD's files`).

**As built (2026-12-13):** the CD lists 73 matching names, not 52: `AGT*` also holds the Agent's language DLLs and their
help (`AGT0401.DL_` … `AGT0C0A.HL_`, 50 files; `AGT0409.DL_` is the English one), `AGTCORE.JS_`, `AGTSCRP*.JS_` and
`AGTINST.IN_`. **`MSLWVTTS.DL_` is on the CD.** All 30 XML/XSL names are there. `HIVECLS.INF`, `HIVESFT.INF`,
`HIVEDEF.INF` are not compressed on the CD (`.INF`, not `.IN_`); they, `SYSSETUP.IN_` and `LAYOUT.INF` were fetched too.
Instead of one `ssh` per file, one `7z x` into `/tmp/srchcd` on the EeePC, piped back with `tar` and removed there. In
rootless Docker the unpacking must run as the container's root (not `-u $(id -u)`), which maps to the host user. 108 files
in `files/`; the sizes match LAYOUT.INF (`srchui.dll` 726078, `rover.acs` 1861820, `agentsvr.exe` 256512 …).

### Task 2: the Search Companion pane on the bench, by hand

1. A fresh container: `tools/bench/bench.sh up w4w-search`, then `tools/bench/bench.sh start w4w-search`. Before anything
   else, a reference picture: Start » Search (or `drive w4w-search key F3` with the desktop focused, then shot). Expected: the
   older pane, as on the EeePC.
2. Copy the files into the prefix as SRCHASST.INF does. `docker cp` the files in, then in `bench.sh sh w4w-search`:

   ```sh
   docker cp .local/search-research/files w4w-search:/tmp/srch
   tools/bench/bench.sh sh w4w-search <<'EOF'
   S="$P/drive_c/windows/srchasst"
   mkdir -p "$S/chars" "$S/mui/0409"
   cp /tmp/srch/srchui.dll /tmp/srch/srchctls.dll /tmp/srch/msgr3en.dll /tmp/srch/nls302en.lex "$S/"
   cp /tmp/srch/rover.acs /tmp/srch/courtney.acs /tmp/srch/earl.acs "$S/chars/"
   cp /tmp/srch/*.xml /tmp/srch/*.xsl "$S/mui/0409/"
   ls -R "$S" | head -50
   EOF
   ```

3. Registration, with a registry diff so that task 5 can write it as static entries:

   ```sh
   tools/bench/bench.sh stop w4w-search
   tools/bench/bench.sh sh w4w-search <<'EOF'
   cp "$P/system.reg" /tmp/system-before.reg; cp "$P/user.reg" /tmp/user-before.reg
   WINEDEBUG=+ole "$W" 'C:\windows\syswow64\regsvr32.exe' /n /i 'C:\windows\srchasst\srchui.dll' 2> /tmp/regsvr.log; echo "exit $?"
   "$S" -w
   diff /tmp/system-before.reg "$P/system.reg" | grep '^>' | head -100
   EOF
   ```

   Expected: exit 0 and new `CLSID` keys whose `InprocServer32` is `srchui.dll`. If regsvr32 fails, look at
   `/tmp/regsvr.log` (the last `err:`/`fixme:` lines) and note it here; then try `xpreg.Reginst` as `wizards()` does for
   photowiz (srchui may carry a `REGINST` resource): `7z l /tmp/srch/srchui.dll` in the container lists its resources
   (a `.rsrc/REGINST/…` line if there is one).
4. `tools/bench/bench.sh start w4w-search '+ole,+msxml'`, open Search as in step 1, shot.
   - **Search Companion shows** (a blue pane with "What do you want to search for?" and links): note what works (click
     "All files and folders", type a name, Search; results appear?). Go to task 3.
   - **The older pane still shows**: find what shell32 asked for. In the shell's log (`tools/bench/bench.sh logs w4w-search`,
     or the file under `~/.local/state/win4wine/` in the container) look for `CoCreateInstance` of a class that fails
     (`ole:...CoGetClassObject ... class {…} not registered` or `0x80040154`) right when Search opens. Note the CLSID here and
     search for it in `system.reg` and in the CD's INFs (unpack `HIVECLS.IN_` and `HIVESFT.IN_` as in task 1). Also check
     the prefix has no `"Use Search Asst"` value: `grep -n 'Search Asst' "$P/user.reg"`.
   - **A blank or broken pane, or the shell crashes**: note the last `err:` lines and the `+msxml` messages (XSLT faults show
     there). Then try XP's msxml3 for the shell only: copy `msxml3.dll` and `msxml3r.dll` to `C:\windows\syswow64`?
     **No**: that replaces Wine's for every program. Instead put them in `C:\windows\srchasst\` and set
     `HKCU\Software\Wine\AppDefaults\xp-explorer.exe\DllOverrides` `msxml3`=`native,builtin`; note the result.
   - **Stop and write down** what was found in "Task 2 results" below, if the cause is a Wine bug (an `err:`/`fixme:` that
     names a missing function or a refused argument) or if nothing above explains it. Fixing Wine is task 4.

**Done when** "Task 2 results" says which pane shows, with a picture in the scratchpad named here, what the registration
added, and, if it does not work, the cause or the last thing seen. Commit the plan (`plans: search companion task 2 …`).

### Task 3: Microsoft Agent and Rover on the bench, by hand

Only after task 2 shows the Search Companion.

1. Copy the Agent files: `mkdir -p "$P/drive_c/windows/msagent"`, copy every `agent*.dll`, `agentsvr.exe`, `agtintl.dll`,
   `agtctl15.tlb` (and `mslwvtts.dll` if task 1 found it) there.
2. Register, again with a registry diff (as task 2 step 3): `regsvr32` (32-bit, `C:\windows\syswow64\regsvr32.exe`) each
   of `agentctl.dll agentdp2.dll agentdpv.dll agentmpx.dll agtintl.dll agentsr.dll agentpsh.dll` in `C:\windows\msagent`,
   then `"$W" 'C:\windows\msagent\agentsvr.exe' /regserver`. Note each exit code.
3. Start the session, open Search. Expected: Rover appears at the pane's foot, animated. Check, and note each:
   - Rover's window has **no XP frame** and **no taskbar button** (`drive w4w-search windows` lists it? a shot of the
     taskbar). If it is framed or on the taskbar, note its class and styles (`xprop` on it in the container) for task 4.
   - The area around Rover is transparent (the desktop or the window shows through), not a black or white box.
   - Rover answers a click (his menu), and the pane's links still work.
   - `ps` in the container: `agentsvr.exe` runs while Search is open; note whether it ends when the window closes.
4. Rough CPU on the bench with Rover idle for 60 s: `top -b -n 2 -d 30` in the container, the `agentsvr.exe` and
   `xp-explorer.exe` lines. A hint only; the number that counts is the EeePC's (task 7).

**Done when** "Task 3 results" has the answers above and a picture. If Rover cannot be made to show without Wine or WM work,
note the cause and go on with task 4 (D1: patch Wine).

### Task 4: fixes

One commit per fix, each with its test or probe:

- Wine: skill `wine-patch` (new patch in `wine/patches/`, header with `Upstream:` verdict, row in `docs/patches.md`).
- WM or proxy (frame or taskbar button on Rover's window): `bridge-wm/wm.c` and `tests/wm_steps.py`.

D1 says patch Wine until Rover works. Stop and ask only when the cause lies in a Microsoft binary that cannot be studied
with public APIs (CLAUDE.md: no disassembly), or when the fix would need a change outside Wine and the bridge.

**As built (2026-12-13):** one fix only: **Wine 0245** (`0245-oleacc-std-accessible-proxy.patch`, appended after 0244 like
0243 and 0244; it belongs with 0001–0011), `CreateStdAccessibleProxyA`/`W` on oleacc's class table, probe
`tests/std-accessible-proxy.c` (32- and 64-bit PASS on the bench), verdict **good**. Rover needed no WM or proxy rule (task 3).
The other two causes are setup's: XP's msxml3 for the shell (WD-xsl) and shell32's namespace entries (task 5).

### Task 5: into setup

Only what tasks 2–4 proved works goes in.

1. `w4w/internal/extract/extract.go`: in `files`, with a comment that names this plan, a group `search` (`srchui.dll`,
   `srchctls.dll`, `msgr3en.dll`, `nls302en.lex`, the three `.acs`, the 30 XML/XSL files, `srchasst.inf`) and a group
   `agent` (the Agent files of task 3). Add both to `AddedGroups` and to the `checks` of `missingGroups()`
   (`"search": {"search/srchui.dll", "search/rover.acs", "search/intro.xml"}`, `"agent": {"agent/agentsvr.exe",
   "agent/agentctl.dll"}`). Better than a fixed list of the 30: read `[SearchAssistantCacheFiles]` from `srchasst.inf`, as
   `xpcomponents` reads its INFs; decide while writing it and note the choice here.
2. `w4w/internal/extras/extras.go`: a function that copies them as SRCHASST.INF does (folders as in task 2; the `mui\0409`
   folder from the media's language: `0409` for English, `0411` for Japanese), and one for Agent; the registry entries
   from the diffs of tasks 2 and 3 as static `.reg` text (the way `wizards()` writes photowiz's), so setup does not run
   regsvr32. Skip both when the extraction lacks the files, as `wizards()` does. Raise `Version`.
3. Any `AppDefaults` override task 2 needed (msxml3) next to `ieEngineHosts`.
4. Tests: `w4w/build.sh` and `go test ./...` in `w4w` (as `docs/development.md` says). Then on the bench a **fresh**
   container from this checkout with the files in `.local/assets/search` and `.local/assets/agent` (unpack as in task 1 into
   those folders): `bench.sh up w4w-search2`, open Search, the Search Companion and Rover show with no step by hand.
   Run `extras` a second time (`bench.sh prefix w4w-search2`): no error, nothing doubled.
5. `docs/design.md` (a row or line for the Search Companion) and `docs/architecture.md` if the prefix layout section lists
   folders.

**Done when** the fresh container shows it. Commits: `extract: XP's Search Companion and Microsoft Agent` and `extras: XP's
Search Companion with Rover`.

**As built, 5a** (2026-12-13, bench): file search was broken for every install (see Task 2 results), so it went in first as
its own commit: `findRegistry()` in extras takes shell32's own REGINST (`reginst()`, as other entries do) and keeps only
`Desktop\NameSpace\{e17d4fc0…}`, `{1f4de370…}` and `Explorer\FindExtensions`, imported with the 32-bit regedit (the shell
reads `Wow6432Node`); extras `Version` 62, test `TestFindRegistry`. Checked on a fresh container `w4w-search2`: F3, the older
pane, "notepad", Search Now lists eight files (before: nothing happened).

**As built, 5b** (2026-12-13, bench):

- **extract**: fixed lists, not read from `srchasst.inf`'s `[SearchAssistantCacheFiles]`. extract copies files by name from
  the CD before any INF is unpacked, as every other group does, and the list is fixed on the CD. `search` has 40 files
  (with `msxml3.dll` and `msxml3r.dll`), `agent` 14 (with the English, German and Japanese `agt0xxx.dll`). `missingGroups()`
  checks `srchasst.inf`, `srchui.dll`, `rover.acs`, `intro.xml`, `msxml3.dll` and `agentsvr.exe`, `agentdpv.dll`
  (`agentctl.dll` is not used, see below). Checked: `extract --only search --only agent` from the raw CD files of task 1
  gives the same 54 files as the hand-filled `.local/assets`, and `--missing` names both groups only where they are missing.
- **extras** `installSearch()`: copies as `srchasst.inf`'s `DefaultInstall` says (read with `xpcomponents`, folders under
  `C:\windows`), Agent into `C:\windows\msagent` (`agt0xxx.dll` in `intl`). It **runs the registrations** instead of
  static `.reg` text, unlike the plan: Agent writes about 244 keys (type libraries, proxies, its own server), and
  `srchui`'s `DllInstall` writes per-user values; running them is what XP's setup does and stays right whatever they
  write. Order: `agentsvr.exe /regserver`, then `regsvr32 /s` of agentdp2, agentdpv, agentmpx, mslwvtts, agtintl, agentsr,
  agentpsh (`agentctl.dll` fails to register, exit 5, and Rover needs it not), then `regsvr32 /s /n /i srchui.dll`.
  msxml3: staged into `C:\xp\native` with the shell's DLLs, `DllOverrides msxml3=builtin` for everything and `native` for
  `xp-explorer.exe` in `AppDefaults` (`searchRegistry()`). All of it is left out when the extraction lacks the files.
- **Checked** on a fresh container `w4w-search3`: F3 shows the Search Companion with Rover; All files and folders,
  "notepad", Search: Rover reads while it searches, 11 files found, the balloon asks "Did you find what you wanted?".
  `bench.sh prefix w4w-search3` a second time: no error, it still works. `go vet` and `go test ./...` pass.
- Seen, small: before the first search the window has no title and an empty Address bar (after a search: "Search
  Results"). Not fixed; to look at on the EeePC.
- Docs: `docs/architecture.md` "Search and the Search Companion", `docs/design.md` a row for msxml3.

### Task 6: showcase

Skill `screenshots`: a picture of Search with Rover (and one of a search's results with Rover's balloon), a section in
`docs/showcase.md`, linked from this plan. Commit with task 5 or right after it.

**As built** (2026-12-13; bench pictures, replaced by EeePC ones in task 7): [Search Companion with Rover](../docs/showcase.md#search-companion-with-rover):

<img src="../docs/images/showcase/search-companion-rover.png" alt="The Search Companion with Rover" width="400" />
<img src="../docs/images/showcase/search-companion-searching.png" alt="Rover sniffing while a search runs" width="400" />

### Task 7: the EeePC

Ask the user first: it needs `git fetch fork && git checkout -B master fork/master` and `scripts/setup.sh --media` with the
XP CD (the ISO in `~/Images`) on their live machine, and a logout/login. Then (skill `eeepc`):

1. Setup's output names `search` and `agent` in `--missing`; LOG.md entry with a "Setup:" line.
2. Open time: from the key F3 (or Start » Search) to Rover's first frame; three runs, first and later ones apart.
3. CPU with Rover idle for 60 s: `tools/eeepc/eee.sh sample` (the `agentsvr.exe` and `xp-explorer.exe` rows).
4. Shell RSS before Search and after it closed (`/proc/PID/status`, `VmRSS` of `xp-explorer.exe`).
5. EeePC pictures replace the bench ones (skill `screenshots`).

Then (D2) write the numbers into "Task 7 results", update the status line, and ask the user to try Search on the EeePC
and decide: ship as it is, without the character, or the older pane. Their answer finishes the plan (or adds a task).

## Task 7 results

EeePC, 2026-12-13, repo e52e215, Wine debug build up to 0245, extras 63. Setup (`scripts/setup.sh --media`, about 20 min,
exit 0) extracted the 54 files and installed everything; LOG.md has the entry.

**Open time**, from F3 on the desktop (`tools/eeepc/capture.py 0 0 400 600 … click 600 450 key F3`, frames of the left
400 px at 10–12 a second, so ±0.1 s; the capture itself loads the Atom a little):

| Run | Window and Rover first seen | Pane complete (balloon text) |
|---|---|---|
| 1 (first Search after logon) | 3.01 s | 3.62 s |
| 2 | 2.47 s | 2.95 s |
| 3 | 2.39 s | 2.82 s |
| for comparison: My Computer (Win+E), two runs | 2.74 s, 3.05 s (window) | |

So the Search Companion opens no slower than a folder window: the time is the shell's window, not Rover or msxml3.

**CPU** (`tools/eeepc/eee.sh sample`, link quiet; % of one logical CPU):

| State | xp-explorer.exe | wineserver | all | wakeups/s (all) |
|---|---|---|---|---|
| Search open, Rover idle, 60 s | 19.9% (591/s) | 7.2% (552/s) | 31.0% | 1217 |
| Search open, character turned off, 30 s | 3.3% (52/s) | 2.8% (115/s) | 8.0% | 194 |
| Search closed, 30 s | 2.8% (31/s) | 2.5% (96/s) | 7.1% | 148 |

**Idle Rover costs about 17 points in the shell and 4–5 in wineserver**: a fifth of one CPU while the window is open, and
~1000 wakeups/s. It ends when the window closes.

**Shell RSS** (`VmRSS` of `xp-explorer.exe`): 61.1 MB before Search, 77.6 MB with it open, 73.4 MB after closing it
(+12 MB stay). After one more Search with a long file search (stopped after 45 s): 104.3 MB, still 104.3 MB 30 s later.

**Seen:**
- "Local Hard Drives (C:;H:;Z:)" includes Z: (all of `/`): a search walks the whole Linux tree and lists files twice
  (`C:\windows` and through `Z:`, `H:` and `Z:\home\…`). It found 24 files in 45 s and was still in `Z:\lib`.
- Before the first search the window has no title and an empty Address bar (as on the bench).
- Turning the character off and on again from Change preferences works.
- The EeePC pictures replace the bench ones in `docs/showcase.md`.

**D2, for the user to decide** (after trying Search themselves):
- **A: ship as it is.** Rover as on XP; a fifth of a CPU while a Search window is open.
- **B: ship without the character by default.** The same Search Companion (balloon pane), no cost at idle; Rover can be
  turned on in Change preferences. A per-user value, set by extras.
- **C: the older pane.** Leave out the Search Companion (only file search, task 5a, stays).

**D2 answered** (2026-12-13): **A**, keep it as it is, since Rover is XP's default. The user asked whether XP had the same
cost. Not measured on XP; Microsoft Agent 2.0 was made for 1990s PCs (Pentium class), so a fifth of an Atom N550 is far more
than it was built to need. The ~1000 wakeups/s (about 590 in the shell and 550 in wineserver) point to a timer or message loop
that costs a server call every 1–2 ms under Wine. A follow-up could trace it on the bench (`+timer`, `+message`, or a perf
profile on the EeePC) and fix it in Wine.

Either way, a follow-up could be "Local Hard Drives" without Z: (a new task, if wanted).

## Task 2 results

Bench container `w4w-search` (made 2026-12-13 from this checkout). The hand steps are in `/tmp/srch-hand.sh` there (run
`P=$P W=$W sh /tmp/srch-hand.sh` in `bench.sh sh` with the session stopped; `bench.sh prefix` undoes them). Pictures in the
scratchpad of the session of 2026-12-13 (not kept).

1. **Reference:** F3 shows the older pane, as on the EeePC.
2. **Registration:** `regsvr32 /n /i srchui.dll` (32-bit) exits 0. **Run it with `WINEPREFIX=$P`**: `bench.sh sh` does not set it,
   and without it Wine makes a new `~/.wine` and hangs on the Mono dialog. The diff (`.local/search-research/srchui-regdiff.txt`):
   srchui's classes and interfaces under `Wow6432Node` (`{2AD1B782…}`, `{47C6C527…}` the control, `{68F2D3FC…}`,
   `{AC1B0D5D…}`, `{B791A095…}`, `{C2BB0409…}`, `{FFAC7A18…}`), `SrchUI.SearchAssistant`, typelib `{ECA4E801…}`, and **in HKCU**
   `Software\Microsoft\Search Assistant` `InstallDir`=`C:\windows\srchasst\` and `Explorer` `FileFindBandHook`=`{FFAC7A18…}`,
   `WebFindBandHook`=`{68F2D3FC…}`. The HKCU values are what turns the Search Companion on.
3. **With Wine's msxml3:** the band is titled "Search Companion" and is blue, but stays empty. Cause: its two stylesheets
   (`balloon.xsl`, `bar.xsl`) are **WD-xsl** (`xmlns:xsl="http://www.w3.org/TR/WD-xsl"`, MSXML 2's dialect from before XSLT 1.0),
   which Wine's msxml3 hands to libxslt: `xsltParseStylesheetProcess : document is not a stylesheet`. They use XQL operators
   (`$any$`, `$ieq$`, `context(-3)`, `index()`, `ancestor()`), `xsl:script` and `expr=` in JScript against the DOM. A WD-xsl engine in
   Wine is a large project (a second XSL processor with a script host); not attempted.
4. **With XP's msxml3 for the shell only** (XP's `msxml3.dll` and `msxml3r.dll` in `syswow64`, `DllOverrides` `msxml3`=`builtin`,
   `AppDefaults\xp-explorer.exe\DllOverrides` `msxml3`=`native`, the way XP's shell32 is handled): **the Search Companion shows**:
   "What do you want to search for?", its links, "Turn off animated character" (Agent is not installed yet), and "All files and
   folders" opens the search form.
5. **Wine gap:** `oleacc.CreateStdAccessibleProxyW` is a stub; srchui calls it for every control it makes (`SA_Button` is a
   superclassed Button), and each call raised `EXCEPTION_WINE_STUB` inside the window's creation. Implemented in the source
   (`dlls/oleacc/main.c`, not yet a patch; task 4): the stub messages are gone, and the form's expand buttons (the chevrons by
   "When was it modified?") now show.
6. **A search fails:** "Search" opens the Search Results view ("To start your search, follow the instructions in the left
   pane.") and then a message box "Unexpected Error / Action could not be completed." (srchui's strings 0x1395, 0x11a0).
   - The older pane (`"Use Search Asst"="no"`) does not search either: "Search Now" does nothing, no log line. **File search in
     XP's shell does not work in LunaticOS today**, with or without the Search Companion. Also, F3 from the desktop leaves the
     right pane empty (XP shows Search Results there).
   - Indexing Service's `{6c736db1-bd94-11d0-8a23-00aa00b58e10}` (`CISimpleCommandCreator`, query.dll) is not registered; srchui
     asks for it when the form opens (to offer "Use Indexing Service"). Probably not the cause.
   - A relay trace shows shell32 parsing `::{E17D4FC0-5564-11D1-83F2-00A0C90DC849}` (Search Results) right before srchui's message
     box, and looking for it under `Explorer\Desktop\NameSpace` in HKLM and HKCU. XP's shell32 registers it there itself (its
     REGINST, with `{1f4de370…}` Computer Search Results and the `Explorer\FindExtensions` keys); the prefix imports only the `CLSID`
     part of that REGINST. Adding both NameSpace keys and FindExtensions with the 64-bit regedit did not change the error,
     because the 32-bit shell reads HKLM\Software through `Wow6432Node`: the relay still showed both opens failing (2).
   - **Imported with the 32-bit regedit (`C:\windows\syswow64\regedit.exe`), the search works**: Search Results lists the
     files found ("Found 11 so far", progress bar, "Searching Z:\usr\lib\…"). What was imported: shell32's REGINST lines under
     `Explorer\Desktop\NameSpace` (`{e17d4fc0…}` Search Results Folder, `{1f4de370…}` Computer Search Results Folder, and My
     Documents' `{450D8FBA…}`) and `Explorer\FindExtensions` (made with a scratch script; task 5 does it with `xpreg.HiveEntries`).
     The key that matters is Search Results' NameSpace entry; whether FindExtensions is needed too was not split out.
   - So **file search was broken for every install, not only for the Search Companion**: a fix of its own (task 5a).
   - For the EeePC: "Local Hard Drives (C:;H:;Z:)" includes Z:, the whole Linux file system; a default search walks all of `/`.

**Task 2 done (2026-12-13, bench):** the Search Companion shows and finds files, with XP's msxml3 for the shell, the oleacc
fix (task 4) and shell32's namespace entries (task 5a).


## Task 3 results

Bench, 2026-12-13, container `w4w-search`, after task 2's steps.

1. Files as XP lays them out (LAYOUT.INF: dir 52 `msagent`, 24 `msagent\intl`, 53 `msagent\chars`): `agentanm.dll agentctl.dll
   agentdp2.dll agentdpv.dll agentmpx.dll agentpsh.dll agentsr.dll agentsvr.exe agtctl15.tlb agtintl.dll mslwvtts.dll` in
   `C:\windows\msagent`, `agt0409.dll` in `msagent\intl` (XP's `agt0409.hlp` goes to `help`: left out).
2. Registration: **`agentsvr.exe /regserver` first** (exit 0: `Agent.Server`, `Agent.Character.2`, `.acs`/`.acf`/`.aca`/`.lwv`,
   `{D45FD2FC…}` with `LocalServer32`, three typelibs). Then `regsvr32 /s` of `agentdp2 agentdpv agentmpx mslwvtts agtintl agentsr
   agentpsh`: all succeed. **`agentctl.dll` fails** (exit 5), also after the server's registration; its DllRegisterServer searches
   `PATH` for `AgentSvr.exe` and looks up `Agent.Server` (seen with `warn+file,+ole`). agentctl is the ActiveX control for web
   pages and scripts; the Search Companion does not need it (below). Not pursued.
   Gotchas: `bench.sh sh` runs with `set -e` (a failing regsvr32 ends the script: `|| true`), and Wine reads the rest of a piped
   script from stdin (`</dev/null` on every wine call).
3. **Rover shows**, at the pane's foot under the balloon, on a transparent background (the pane's blue shows through), with no
   frame and no taskbar button: `drive windows` lists no window of his, and **no `agentsvr.exe` runs**. The character is drawn in
   XP Explorer's own process, inside the band (on XP, too, Rover stays in the pane). So no WM or proxy rule is needed.
4. **He animates**: when a search starts he turns round, then reads a book while it runs (frames 0.7 s apart); the results
   list fills meanwhile. Clicking him was not tried.
5. CPU on the bench with Rover idle, 20 s (`top`): `xp-explorer.exe` 1.2%, `wineserver` 0.3%. A hint only (task 7 measures on
   the EeePC).
6. Still logged: Indexing Service's class `{6c736db1…}` not registered (harmless: no "Use Indexing Service"), and oleacc FIXMEs
   "unhandled window class Button/Static" (Wine's oleacc has no Button object yet; harmless).

**Task 3 done (2026-12-13, bench).** No Wine or WM fix was needed for Rover; task 4 is only the oleacc patch.


## Task 7 results

(empty)
