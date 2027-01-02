# Taking in upstream win4wine

LunaticOS is a fork of [mikuta0407/win4wine](https://github.com/mikuta0407/win4wine) (remote `upstream`). Nothing goes back
there from here (the shared Wine repository has rules of its own, `CLAUDE.md`), but upstream imports our work and builds its own, and we take its work in from time to time. How: the skill
`upstream-sync` (`.claude/skills/upstream-sync/SKILL.md`). This file is its record.

## Merges

Each sync ends with a merge commit of `upstream/master` (`git merge -s ours`: the tree stays as ported), so that the next
`tools/upstream-sync.py list` starts after it. Newest first.

**Behind the mark of 2027-01-02, still open:** eleven rows of commits from the sync of 2026-12-26 that were neither taken nor turned down. `list` does not show them any more; they are in
[that plan](../plans/upstream-sync-2026-12-26.md#left-over-when-the-merge-mark-was-set-2027-01-02). They are worked on in
[plans/upstream-leftovers.md](../plans/upstream-leftovers.md).

Taken by itself, outside a sync: 0dce7650 of [win4wine/wine](https://github.com/win4wine/wine)'s `win4wine-12.0` (the taskbar's restore plays XP's
animation) as Wine U0088, 2027-01-01.

| Date | Upstream's `master` taken up to | What came in | Plan |
|---|---|---|---|
| 2027-01-02 | `4046453f` (Merge pull request #221 from win4wine/readme-english) | Three syncs, 325 of upstream's own commits read. 2026-12-26: fixes for the shell and the session, the Command Prompt's window (up to U0044). 2026-12-31: release builds that share their DLLs, sound and video files, Linux programs from Run and `.desktop` files, XP's own Task Manager, the speed work's first part (U0045–U0088). 2027-01-02: the ISO read in place, XP's other wallpapers, dialogs and menus as on XP (U0089–U0103), touchpads in Mouse Properties (0221), XP's own Command Prompt properties with Paste, Scroll and Find (U0104–U0111), "What's This?" in dialogs, the user's own classes (U0112–U0124), the speed work's second part (U0125–U0137, our L0129), a cheaper WM, the Welcome screen's scroll bar and Hibernate, `w4w` on Go's standard library. Not taken: Windows 7, 2000, ReactOS, Wayland, other distributions, the installation for all users, the shell's DPI, their compositor, the border that follows the pointer | [2026-12-26](../plans/upstream-sync-2026-12-26.md), [2026-12-31](../plans/upstream-sync-2026-12-31.md), [2027-01-02](../plans/upstream-sync-2027-01-02.md) |
| 2026-12-23 | `8936c41c` (Merge branch 'explorer-redraw') | Two syncs, 47 of upstream's own commits read. 2026-12-20: hooks removed in their chain, tooltips over Linux windows, the size grip, windows refitted to a new style, caption buttons, tool windows and frame hit regions as XP's, INF registry views (U0013–U0020; parts of 0056 and 0138), Print Screen. 2026-12-22: cheaper resizing (U0021, U0022), monitors plugged in or out (U0023–U0028), the session's PATH (U0029), file dialogs and registry tables (U0030, U0031), XP's own list of the most used programs, Linux programs with their own title bar, modern .NET programs. Not taken: 120 DPI Large Fonts, the tear-free compositor, portrait screens, Windows 7 and 2000, ReactOS, Wayland, their renumberings. Not tried on real hardware: a second monitor | [plans/upstream-sync-2026-12-20.md](../plans/upstream-sync-2026-12-20.md), [plans/upstream-sync-2026-12-22.md](../plans/upstream-sync-2026-12-22.md) |
| 2026-12-17 | `b9f0097` (Merge branch 'xp-dpi-fonts', v0.20.0) | 61 of upstream's own commits read; ported (33): the foreground and Show Desktop fixes in the X11 session (their Wine 0381–0390 as our U0001–U0010, 0388 and 0389 rewritten for our 0029, the proxy's and WM's parts, their 0089 change), their 0391 and 0223 as U0011 and U0012, XP's maximized captions, Display Properties' sample, dialog frames and 120 DPI fonts (0061, 0073, 0083, 0086, 0140, 0212), polkit 126's helper socket, wheel and standard users in the accounts, a sound server where there is none, UDF media, small build fixes. Not taken: other distributions, Wayland, ReactOS (their 0380), Windows 2000 and 7, their renumberings. Upstream PR #45 (notifications) reviewed alongside, to be taken in its own plan | [plans/upstream-sync-2026-12-17.md](../plans/upstream-sync-2026-12-17.md) |
| 2026-12-13 | `c64de10` (Install instructions name v0.19.0) | 152 of upstream's own commits read; ported (57): the session, the Welcome screen, the lock and permission prompts and the other helpers in C (Python gone from the session), the tools in Go (`w4w`, built from source with Debian's golang-go, in place of the Python scripts), their Wine changes as our 0043 and 0229–0241 (sounds, list views, icons, gradients, the classic caption, system colours across processes, pointer schemes), XP's own Command Prompt and small fixes. Not taken: the Windows 2000 shell, Windows 7 and ReactOS work, their release downloads. Taken afterwards in [plans/upstream-followup-2026-12-13.md](../plans/upstream-followup-2026-12-13.md): the Hardware tabs (their 0296, XP parts only, as our 0242), Wine built with GStreamer (only plugins base and good) and with XComposite | [plans/upstream-sync-2026-12-13.md](../plans/upstream-sync-2026-12-13.md) |
| 2026-12-08 | `ce8cfd6` (Merge pull request #34 from mikuta0407/settings-parity) | 46 of upstream's own commits read; ported: XP's settings applets reaching Linux through `session/settings.py` (Date and Time, Mouse and Keyboard, Power Options, Sounds, Display, System Properties, TCP/IP Properties, Internet Time; their Wine 0213–0218, 0237, 0245, 0292 as our 0220–0228), Folder Options' Advanced lists, GTK's cursor theme, small fixes. XP's Network Connections (`6ba4a55`) later | [plans/upstream-sync-2026-12-08.md](../plans/upstream-sync-2026-12-08.md) |
| 2026-12-06 | `9989e4f` (Merge pull request #24, light-helpers; same tree as `a539582`) | 83 of upstream's own commits read; ported: small session and bridge fixes, changes to Wine 0049, 0094, 0102, 0152, 0153, 0194, new Wine 0208–0212, our words in the XP's language, wm.py retired, the tray, the session's watches, the polkit agent and the lock screen in C | [plans/upstream-sync-2026-12-06.md](../plans/upstream-sync-2026-12-06.md) |

## Not taken

Upstream keeps parts LunaticOS removed or does not want. Their commits are read and left out, with the reason in the merge
message:

- **The Windows 2000 shell** (added upstream in December 2026; the user's choice on 2026-12-13), like the ones below.
- **The ReactOS and Windows 7 shells** (removed in `2fc82b8`), and their prefixes, greeters, extraction and Wine patches that only
  they use (their 0207, 0210, 0211 on 2026-12-06). A commit that also fixes something in the XP session is taken in part.
- **Arch Linux, `xp.sh`, ARM64/Box64** (removed in `75527dd`; not the EeePC).
- **Their names and bookkeeping**: renames back to win4wine, their patch counts and import notes, the Japanese README and docs
  (ours are in English; their text is written into ours by hand), `.github/readme/`.
- **Their release downloads**: `w4w` and Wine binaries from upstream's releases. Ours differ (our patches, only XP's commands),
  so setup.sh builds both from this checkout.
- **Our own design choices** where they chose otherwise, e.g. their padlock in the permission prompt (we keep the shield).

## Patch numbers

Since 2026-12-14 IDs are fixed ([patches.md, "Patch IDs"](patches.md#patch-ids)): a new patch of upstream's is taken with
`tools/upstream-sync.py take upstream/master THEIRFILE --after ID` as the next free `U` ID under its own name, and its upstream
number goes into the commit body and the sync's row below. A patch of ours that comes back from upstream (`numbers` marks it
`[ours, taken]`) is not taken again; only its changes are folded in, as for any shared patch.

Up to 0250 upstream numbered our patches in its own order, so the same patch has two numbers. `tools/upstream-sync.py numbers`
lists every patch whose number differs, matched by the name after the ID. Before 2026-12-14 their new patches got the next free
numbers here, in the order they came, and their commit messages, headers and comments were rewritten to our numbers. On 2026-12-06: their 0205 → 0208, 0206 → 0209,
0208 → 0210, 0209 → 0211, 0212 → 0212; their 0196 is our 0194. On 2026-12-08: their 0213–0218 → 0220–0225, 0237 → 0226,
0245 → 0227, 0292 → 0228. On 2026-12-13: their 0293 → 0229, 0320 → 0230, 0201 (part) → 0231, 0366 → 0232, 0368 → 0233,
0369 → 0234, 0372 → 0235, 0375 → 0236, 0376 → 0237, 0377 → 0238, 0378 → 0239, 0340 → 0240, 0333 and 0343 → 0241, and in the follow-up 0296 (with the parts of 0211 and 0274 it needs) → 0242. Since then as U IDs: on 2026-12-17 their 0381–0390 → U0001–U0010, 0391 → U0011, 0223 (of 2026-12-17) → U0012. On 2026-12-20: their 0225 → U0013, 0246 → U0014, 0224 → U0015, 0374 → U0016, 0227 → U0017, 0343 → U0018, 0209 → U0019, 0398 → U0020. On 2026-12-23: their 0411 → U0021, 0412 → U0022, 0406 → U0023, 0243 → U0024, 0408 → U0025, 0410 → U0026, 0232 → U0027, 0233 → U0028, 0401 → U0029, 0228 → U0030, 0231 → U0031. Upstream gave its numbers up on 2026-12-27 (`FOLDER/NAME.patch`): since then a patch is found by its name, which is the same here (U0046–U0080 on 2026-12-31).
**U0047 is not used**: their `winex11-wm-state-deleted` was ported and left out again, as its fault did not show here (plans/upstream-sync-2026-12-31.md, 2.5). U0081–U0086 (Task Manager) and U0087 (their `user32-wineboot-external-ask-before-session-end`, `f15f1380`, after the sync of 2026-12-31 had been read) were taken on 2027-01-01. U0089–U0103 were taken on 2027-01-02 under upstream's names; U0097 and U0100 are adapted to our patches (their commits say how). U0104–U0137 (2027-01-02, later) have upstream's names too; U0105, U0106, U0119, U0120, U0121, U0123, U0124, U0130 and U0134 differ from theirs (their headers and commits say how).
