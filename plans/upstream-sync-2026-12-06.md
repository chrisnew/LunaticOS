# Taking upstream win4wine's own work into LunaticOS

Status (2026-12-06): tasks 1–5 and 7 done (bench; merge mark of upstream `9989e4f`), task 6's EeePC part: deployed 2026-12-06 (checkout `89e4850`, Wine digest d4a2960d…, `scripts/setup.sh --media … --greeter` without errors, lightdm restarted, LOG.md entry). **Waiting for the user to log on** at the EeePC; then check the session (only C helpers, their RSS), `explorer C:\`, `control`, Display Properties (desk.cpl crashed on the bench in comctl32 ImageList) and 0212's Luna colours.
The user said on 2026-12-06 that the EeePC is back online and that the result may be built and deployed there once finished.
Decided by the user on 2026-12-06: task 5 taken whole (wm.py retired, CLAUDE.md's rule changed with it) and task 7's merge
mark recorded at the end. Also asked on 2026-12-06: the sync as a skill (`upstream-sync`, with `tools/upstream-sync.py` and
the record docs/upstream-sync.md, mentioned in CLAUDE.md): done.

## Why

Asked by the user on 2026-12-06. Upstream ([mikuta0407/win4wine](https://github.com/mikuta0407/win4wine), remote
`upstream`) took all our patches and features into its `master` (merges of `lunatic/*` branches, 2026-12-02 to 12-05).
The user wants the other direction too: what upstream built itself, in LunaticOS.

## What upstream has (read 2026-12-06, `upstream/master` = `a539582`)

- Merge base with our `master`: `45d7286` (2026-10-23). Since then 310 commits on their side, 383 on ours.
- **180 of their 310 are ours**, replayed with "Imported from LunaticOS" and **renumbered**: our patches 0158 to 0207 are
  their 0158 to 0204 in another order (e.g. our 0200 `user32-hung-windows` is their 0164). Every commit subject checked
  against ours: all are in `master`. Nothing to take from them.
- **83 commits are their own** (mikuta0407 63, masonbramer 14, tslmy 3, Wynton 2, already in ours as `353a9ba`,
  `16d248b`). Their commit messages and comments use **their** patch numbers.
- Their new Wine patches have **no `Upstream:` line**; our pre-commit hook needs one, so each gets our verdict.

### Patch numbers: theirs and ours

| Theirs | File | Ours |
|---|---|---|
| 0158–0204 | our 0158–0207 in another order | (already ours) |
| 0205 | `ntdll-external-xp-no-stream-files` | 0208 |
| 0206 | `localspl-cups-job-title-length` (+ `ef481ad`'s change to it) | 0209 |
| 0207 | `ntdll-mountmgr-drive-device-eject` (ReactOS's Eject) | skipped |
| 0208 | `control-external-shell-folders` | 0210 |
| 0209 | `mountmgr-disc-image-bus-type` | 0211 |
| 0210, 0211 | Windows 7 Start menu keys, Devices and Printers | skipped |
| 0212 | `uxtheme-theme-sys-metrics-of-handle` | 0212 |
| their 0196 | `winspool-property-sheets` | our 0194 |

When porting, rewrite every number in their messages, patch headers, comments and docs to ours (table above, and for
0158–0204 look the file name up in `wine/patches/`).

## Skipped, and why

- **ReactOS and Windows 7 shells**: LunaticOS removed them (`2fc82b8`), and Arch and `xp.sh` (`75527dd`). Skipped:
  `a63ebd8 50fed57 856804c 7031f72 2acf82f 7e9d5b1 e010246 1872fd6 b728a8a 94fafa4 6bd66eb 6abc602 2092c77 64e2e74
  e30d9b0 9adb270 087b8ee 7441638 79fcb19` (their 0094 NdrStubCall3, 0207, 0210, 0211, the shells' session parts).
- **ARM64 / Box64** (`f41b38f db97745`): not the EeePC; uses `xp.sh`, which we removed.
- **Their naming and import bookkeeping**: `e431ce8 8b9f042 85df1c1 3a5e1e7 5439444 9bafbfe 7f20226 ad99bbb f9f21fa
  ff1208e 42331f3 383eb0e 0c1f59f 1717c02 b8c7360` (names back to win4wine, their patch counts, INSTALL wording).
- **`e81e247`** (XP's padlock in place of our shield in the permission prompt): our own design choice (plans/uac.md).
- **`a5b340e 058744c`** (wm.py takes over when wm.c ends): superseded by `83e4411` if task 5 is taken.

## Tasks

Each task: cherry-pick with `git cherry-pick -x <hash>` (or apply by hand where it conflicts), renumber, add the
`Upstream:` verdict to new patches (rules: last section of docs/patches.md), update docs/patches.md's table, then the
checks named. One commit per upstream commit where possible; the message keeps their text, with our numbers, and ends
with `(cherry picked from commit …)` and `Co-Authored-By: <their author>`.

| # | What | Upstream commits | Check | Status |
|---|---|---|---|---|
| 1 | Small session and bridge fixes | `ae6ee9f 3f3e1d6 d101ed7 15278e6 ff2ac3a`(XP greeter + welcome.py only) `cae5410 7370974 70928a8 abf30ae 57824e1 a5cbe6e da24ff2 2d8ca19 8ad5e9f cb60745` | `bridge-wm/build.sh`, `tests/wm_parity.py`, the tests the files have; bench session starts | open |
| 2 | Changes to existing Wine patches | `c14d817`(0049, 0153) `a8c4589`(0094's desktop.c hunks after 0049) `d4204d5`(0090 header) `9dc21cd`(their 0196 = our 0194) `1be1479 e0953b6`(0152) `424688d 84f7dc4`(0102) | series applies (`wine/patch-edit.py`), Wine builds (`wine/container-build.sh`) | done 2026-12-06 (series applies). Docs rows written in English by hand; verdict lines added to the headers of 0049, 0090, 0094, 0102, 0152, 0153, 0194 (the hook needs them) |
| 3 | New Wine patches 0208–0212 | `16d948e` → 0208, `3cbf6c4 ef481ad` → 0209, `831d4f9` → 0210 (+ `session/wineenv.py`), `d5629eb` → 0211 (+ xptray.c), `bb4b1b4` → 0212 | Wine builds; bench: Run `explorer C:\` opens XP's Explorer, `control` opens XP's Control Panel, Display Properties Classic → Windows XP gives Luna colours | committed 2026-12-06; bench check with task 6. 0211 defines `is_disc_image` itself (theirs takes it from their 0207, skipped). `WIN4WINE_FOLDER_SHELL` set in `session/wineenv.py` (ours has no SHELLS flags) |
| 4 | Our words in the XP's language | `ca7398a` without `shell_verbs.py` (we have none) | tests/network_places.py; English session unchanged | done 2026-12-06 (bench: tests/network_places.py, tests/permission_prompt.py). Our shield kept in the prompt |
| 5 | Python → C for the resident helpers | `83e4411`(wm.py retired) `d39c748`(tray.c) `5cc404e 8e98c2b dc37ebe 5d35ad4 51f4ae7 ecec4e9 c2e9b4c 5e12c74 a539582` | before each: `git diff <hash>^ master -- <the .py file>` and carry our later fixes into the C file (drift measured 2026-12-06: tray.py 22 lines, linux_apps.py 53, polkit_agent.py 6, removable.py 7, network_places.py 30, the rest 0); the commit's tests; bench session; EeePC memory before/after (skill `eeepc`) | done 2026-12-06 (bench). Each port's tests pass: wm_steps (record made again from our wm.c = our last wm.py, upstream's came from their WM), tray_host, logind_watch, netdrive_watch, linux_apps, polkit_agent (34) + polkit-test.sh (33/33, real polkit), removable (28), network_places, lock_render, screen_guard. Bench tools agent-mock.py and polkit-test.* follow the C agent. Packages in setup.sh and tools/bench/Dockerfile |
| 6 | Bench: whole session, then EeePC deploy (Wine + relogin), measure RSS of the session's helpers | — | skill `bench`, skill `eeepc`, LOG.md entry | bench done 2026-12-06 (container w4w-cpl, new Wine): session up, only C helpers resident (tray 6 MB, watches 3–6 MB, xp-lock 17 MB RSS); `explorer C:\` opens XP's folder window, `control` XP's Control Panel. **0212 not checked:** `desk.cpl` crashes rundll32 in builtin comctl32 v6 `ImageListImpl_GetCallback` on the bench, also with the Wine of 2026-12-01 (not from this sync); check Display Properties and 0212 on the EeePC. EeePC: deployed 2026-12-06, setup ran clean; waiting for a logon to check |
| 7 | Mark upstream as merged | `git merge -s ours upstream/master` with a message that lists what was skipped | `git log master..upstream/master` is empty | done 2026-12-06: merge of upstream `9989e4f` (its PR #24 merge, same tree as `a539582`), row in docs/upstream-sync.md; next: task 6 on the EeePC |

## Decisions (2026-12-06, the user)

1. **Retire wm.py and move the helpers to C (task 5)?** Upstream's `83e4411` deletes wm.py and replaces
   `tests/wm_parity.py` by `tests/wm_steps.py` + a recorded `tests/wm_steps.txt`; the supervisor restarts a crashed wm.c
   up to three times a minute. tray.py, the watches, the polkit agent and the lock screen become C (their measurement:
   the waiting lock screen takes a third of the memory). This changes our rule in CLAUDE.md ("a WM change goes into
   both wm.c and wm.py"). Chosen: (a). Options were: (a) take all (recommended: less RAM on the 2 GB EeePC, one WM to maintain);
   (b) take the C helpers but keep wm.py; (c) skip task 5.
2. **Record a merge at the end (task 7)?** A `-s ours` merge of `upstream/master` after the ports keeps our tree but
   tells Git their 310 commits are in ours, so the next sync's `git log master..upstream/master` lists only new work.
   It also hides the skipped commits from that list (they are listed in this plan and the merge message).
   Chosen: (a). Options were: (a) yes (recommended); (b) no, keep cherry-picking and compare by hand.
