# Taking in upstream win4wine

LunaticOS is a fork of [mikuta0407/win4wine](https://github.com/mikuta0407/win4wine) (remote `upstream`). Nothing goes back
there from here, but upstream imports our work and builds its own, and we take its work in from time to time. How: the skill
`upstream-sync` (`.claude/skills/upstream-sync/SKILL.md`). This file is its record.

## Merges

Each sync ends with a merge commit of `upstream/master` (`git merge -s ours`: the tree stays as ported), so that the next
`tools/upstream-sync.py list` starts after it. Newest first.

| Date | Upstream's `master` taken up to | What came in | Plan |
|---|---|---|---|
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
0369 → 0234, 0372 → 0235, 0375 → 0236, 0376 → 0237, 0377 → 0238, 0378 → 0239, 0340 → 0240, 0333 and 0343 → 0241, and in the follow-up 0296 (with the parts of 0211 and 0274 it needs) → 0242. Since then as U IDs: on 2026-12-17 their 0381–0390 → U0001–U0010, 0391 → U0011, 0223 (of 2026-12-17) → U0012.
