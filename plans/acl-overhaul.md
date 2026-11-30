# Plan: access rights that hold (XP's access lists, Linux permissions and Samba)

Status (2026-11-30, after tasks 13 and 14): **tasks 1 to 11, 13, 14, 17 and 18 are built and pass on the bench**: XP's tab
makes a folder private ([pictures](../docs/showcase.md#private-folders)), and "Allow network users to change my files"
covers the files that are there (decision 8). The EeePC has the code of 2026-11-30's first deploy, **without Wine 0187's fix,
0189 and 0190**, the share helper's modules or task 18's setting. Open: the rest of task 12, and Office XP and Visual
Studio 6 (task 19, checked with task 12). To go on: [What is left, in this order](#what-is-left-in-this-order).

Goal: each sentence on XP's Sharing tab is true here, for Windows programs, Linux programs and visitors from the network:

1. **"Make this folder private"**: only the user gets in, also into what is added later, and also when a folder above is shared.
2. **"Share this folder on the network"** and **"Allow network users to change my files"** give visitors exactly those rights,
   and unsharing takes them back.
3. **No Windows program makes a file more open by accident.** Before tasks 5 to 7 one could, by only writing a list back
   unchanged.

For the demo: share Holiday Photos, make the folder Private in it private, and open the share on a visitor's laptop. Private
is not there. In a Linux terminal, `ls -l` shows `drwx------`.

Comes from [samba.md](samba.md#open) (private folders) and replaces its notes on them. This plan changes samba.md's decisions 3
and 12 (who visitors act as).

## For whoever carries this out

Read this section and [Where things stand](#where-things-stand), then do the open tasks **in the order given
[there](#what-is-left-in-this-order)**, which is not the order of their numbers. Each task names its files, says what to
change, how to test it and when it is done. Tasks 1 to 9 and 11 are kept as a record: do not do them again. The sections after
the tasks give the reasons: read them when a task points there, or when something does not fit.

### Stop and ask the user

Do nothing more on that point until they answer, when:

- a task needs the EeePC (task 12, and the media of task 19). It is the user's live machine: **ask before every change
  there**, and before killing a process.
- a test gives another result than the task expects, and the task does not say what to do then. Report the case, the
  expected and the actual result. Do not change the expected value to make it pass.
- a command in a task fails. Correct it yourself only if the mistake is in the command itself (a path, quoting, an
  option), and put the working command into this plan in the task's commit. If the program gives a wrong result, stop.
- a task needs an open [decision](#decisions). All are taken (2026-11-30), and a new question on any of them is new.
- a change would touch a file the task does not name, or a Wine file outside `server/` and `dlls/advapi32/`.

### Always

- Follow [CLAUDE.md](../CLAUDE.md): work on `master`, one commit per task (the subject is given in each task), push to
  `origin`, never to `upstream`. In the same commit, update the task's row in [Where things stand](#where-things-stand).
- A row is **done** only when everything under the task's "Done when" was seen. Otherwise it is **partly done**, followed by
  what is missing. Write down what you saw, not what should be there.
- **Some files have the user's own uncommitted changes**: `IDEAS.md`, `.claude/skills/bench/SKILL.md` and
  `.claude/skills/screenshots/SKILL.md`. `.claude/agents/` and `plans/xdg-folders.md` are the user's too, and not in Git. Never
  use `git add -A`, `git add .` or `git commit -a`. Change the first three only with `tools/stage-edit.py FILE OLD NEW` (text
  of several lines: `@FILE`), which stages that one edit. Before each commit, read `git diff --cached`.
- `BUGS.md` is not in Git: edit it, but do not commit it.
- Where a task says "the driver", give that part to the `bench-driver` agent (skill `bench`). If you cannot start agents, for
  example because you are one, do it yourself with that skill. Either way, **look at each picture before you write that
  something was seen**.
- Use the skills: `wine-patch` for every Wine change (never ship an edit of `.local/wine-upstream`; `wine/patch-edit.py`
  makes the patch), `bench` for everything that runs Windows code, `eeepc` for the EeePC, `screenshots` for pictures.
- Run tests that change folders' rights (`tests/home-rights.c`, `tests/file_acl.py`) **only in the bench container**, never
  on this machine or the EeePC.
- Never write a POSIX ACL with a mask given by hand: the code works the mask out (task 2). Never `chmod` the home folder on
  this machine or the EeePC, except where a task says so and the user agreed.
- A Wine patch's header follows [docs/patches.md](../docs/patches.md#format), and its row goes into that file's table in the
  same commit, with the count at the top ("holds N patches").

### Words

| Word | Meaning |
|---|---|
| list, entry | a Windows DACL, and one ACE in it |
| stored list | the list Wine keeps in the extended attribute `user.wine.dacl` (patch 0120) |
| list made from the mode | what Wine returns when there is no stored list (`mode_to_sd` in `server/file.c`) |
| XP session | Wine's server started with `WIN4WINE_EXTERNAL_SHELL` set and `WIN4WINE_SHELL` unset. In C: `win4wine_shell() == WIN4WINE_SHELL_XP` |
| the tab | XP's Sharing tab, `ntshrui.dll` |
| visitor | someone who opens a share from another computer |
| the user | who logs on: uid 1000, SID `S-1-5-21-0-0-0-1000` in Wine (`local_user_sid` in `server/token.c`) |
| POSIX ACL | Linux's access ACL (`system.posix_acl_access`) and, on folders, default ACL (`system.posix_acl_default`) |
| `lunatic-net` | the account visitors act as from task 9 on |

### Formats

**`user.wine.dacl`** (0120): 4 bytes of control flags (little-endian), then the ACL as Windows has it:

- ACL header, 8 bytes: AclRevision (1 byte), Sbz1 (1), AclSize (2, LE, the whole ACL with header), AceCount (2, LE), Sbz2 (2)
- each entry: AceType (1: 0 allow, 1 deny), AceFlags (1: 0x01 OBJECT_INHERIT, 0x02 CONTAINER_INHERIT, 0x04 NO_PROPAGATE,
  0x08 INHERIT_ONLY, 0x10 INHERITED), AceSize (2, LE, the whole entry), Mask (4, LE), then the SID
- SID: Revision (1, always 1), SubAuthorityCount (1), IdentifierAuthority (6 bytes, **big**-endian), SubAuthority (4 bytes LE
  each). As text: `S-1-<authority>-<sub>-<sub>...`
- Control flags stored: 0x0400 `SE_DACL_AUTO_INHERITED`, 0x1000 `SE_DACL_PROTECTED`. From task 5 on also **0x80000000, the
  mark** "written under the new rules" (see [the Recycle Bin](#the-recycle-bin-and-the-mark)).

**POSIX ACL attribute** (Linux's `posix_acl_xattr` format; written and read with Python here on 2026-11-30): 4 bytes
version (LE, always 2), then 8-byte entries: tag (2, LE), perm (2, LE), id (4, LE).

- Tags: 0x01 `USER_OBJ` (the owner), 0x02 `USER` (named user), 0x04 `GROUP_OBJ` (the file's group), 0x08 `GROUP` (named
  group), 0x10 `MASK`, 0x20 `OTHER`. Perm: 4 r, 2 w, 1 x. The id is 0xFFFFFFFF except for `USER` and `GROUP`.
- Entries sorted by tag, then by id. When there is a `USER` or `GROUP` entry, a `MASK` is required: it limits them and
  `GROUP_OBJ`, and the mode's group bits **show the mask**, not `GROUP_OBJ`.
- Measured: a 0700 folder with `USER lunatic-net --x` and mask `--x` shows **0710**. A `chmod 700` then sets the mask to 0 and
  switches the named entry off. Removing the last named entry makes the group bits `GROUP_OBJ` again.
- A default ACL exists only on folders. A new file or folder gets `mode argument & default ACL`, **whatever the umask**
  (measured: umask 077 and default `u::rwx,g::r-x,o::r-x` gave a 0644 file and a 0755 folder; umask 022 and
  `u::rwx,g::---,o::---` gave 0600). A new folder also takes the default ACL as its own default ACL.

**SIDs**: Everyone `S-1-1-0` (SDDL `WD`), SYSTEM `S-1-5-18` (`SY`), Administrators `S-1-5-32-544` (`BA`), Users
`S-1-5-32-545` (`BU`), Power Users `S-1-5-32-547` (`PU`), Authenticated Users `S-1-5-11` (`AU`), CREATOR OWNER `S-1-3-0`
(`CO`), a Unix user `S-1-22-1-<uid>`, a Unix group `S-1-22-2-<gid>`.

**Rights**: `FA` 0x1f01ff full control, `FR` 0x120089 read, `FW` 0x120116 write, read and execute 0x1200a9, modify
("Change", what "Allow network users to change my files" gives) 0x1301bf. From a mask, Linux's bits are: `r` from
`FILE_READ_DATA` (0x1), `w` from `FILE_WRITE_DATA` or `FILE_APPEND_DATA` (0x2, 0x4), `x` from `FILE_EXECUTE` (0x20), after
generic rights are mapped (`map_access` with `file_type.mapping` in the server).

### The bench for this plan

Use one container, `w4w-acl`, for all tasks (skill `bench`):

```sh
B=tools/bench/bench.sh
$B up w4w-acl && $B smb w4w-acl && $B start w4w-acl    # the session, Samba set up, and a visitor's laptop (w4w-acl-laptop)
$B sh w4w-acl <<'EOF'
chmod 700 /home/tester                                 # as on Debian 13 and the EeePC
WIN4WINE_PROBES=/tmp/probes tests/build.sh >/dev/null
EOF
```

Inside, the user is `tester` (uid 1000), the checkout is `/home/tester/win4wine`, `$P` the prefix, `$W` wine and `$S`
wineserver. Probes started with `bench.sh sh` while the session runs use the session's wineserver, which has the opt-in. A
Linux path `/a/b` is `Z:\a\b` for Windows programs. After a Wine change: `$B stop w4w-acl`, `wine/container-build.sh`,
`$B prefix w4w-acl`, `$B start w4w-acl`. After a change to `session/` or `tests/` (the container has its own copy of the
checkout): `$B stop w4w-acl`, `$B sync w4w-acl`, `$B start w4w-acl`.

Easy to get wrong (all found 2026-11-30):

- **The umask in the container is 0000**, in its shells and in the session. New files are 0666 and new folders 0777, unless
  the folder has a default ACL. Start every script that makes files with `umask 022`, or the modes in these tasks will not
  fit. The EeePC's session has 0002, which gives 0664 and 0775.
- **A program that reads its input ends a `$B sh` script early, without an error**, because it reads the rest of the script.
  `ssh`, `smbclient` and `apt-get` do this. Use `ssh -n`, and `</dev/null` for the others. End each script with `echo end`,
  and check that `end` was printed.
- **After any Wine build, run `$B prefix` before `$B start`**, even if the patches are the same. The prefix follows the date of
  `wine.inf`, and without this step Wine's classes are registered over XP's.
- The image has no `getfacl`, `setfacl`, `getfattr` or `sshd`. Use `tools/show-rights.py` (made in task 10, step 1) to see
  rights.

## Where things stand

| Task | Status |
|---|---|
| Home folder block and hidden dot files | **done, pushed** (Wine 0185 in 69d39c1, the rest in 04d4a28) |
| 1. The home folder block on the EeePC | **done** (2026-11-30): Wine 0185, the checkout, the prefix, `veto files` and the key file's mode are on the EeePC ([LOG](../tools/eeepc/LOG.md)). The visitor test passed (a normal file opens from another computer, a dot file does not); the test share was unshared, and unsharing left its folder at 770 (task 9 handles that). The home folder stays 0700 |
| 2. `posix_acl.py` and `wine_dacl.py` | **done** (`tests/posix_acl.py`, `tests/wine_dacl.py` pass here) |
| 3. The test `file-acl` | **done**: run on today's Wine, 27 of 28 cases fail (list in the commit); C26 passes without testing what it should |
| 4. The Recycle Bin, before | **done** (2026-11-30, bench, today's Wine): both runs exit 0; the baseline is below |
| 5. Wine 0120: stored lists checked and marked | **done** (2026-11-30, bench): lists of any size are read, broken ones ignored, the mark is stored. C17, C19 and C20 pass (C17 and C20 since task 7). The Recycle Bin, `inherit-source` and `netshare` pass |
| 6. Wine 0187: Linux permissions from lists | **done** (2026-11-30, bench, Wine 0187): `file_acl.py --task 6` has 0 failures; the Recycle Bin on C: and H: exits 0 and lists the earlier files; `netshare`, `inherit-source` and `home-rights` pass; the home folder is 0700. Two choices the task did not give: a named entry or the group that gets less than Everyone gives has a deny for the rest (without it Everyone adds to it), and a named entry's x on a file comes from the group's x bit. **Fixed during task 10** (2026-11-30): generic rights in a list are mapped to the file rights (W18, C28) |
| 7. Wine 0186: `SetSecurityInfo`'s protection | **done** (2026-11-30, bench, Wine 0186): `file_acl.py --task 7` and `--task 8` have 0 failures. C16 now has a private parent (0700, owner-only list), as its expectation needs; its first version had a 0755 parent, which passed on the inherited Everyone entry. `inherit-source` and `netshare` pass |
| 8. Wine 0188: `TreeResetNamedSecurityInfoW` | **done** (2026-11-30, bench): C24 and C25 pass, and the tab makes a folder private (task 10, step 4). The patch is on the EeePC |
| 9. Samba as `lunatic-net` | **done** (2026-11-30, bench): `tests/smb_share.py` (24 cases, in the bench, as this plan asks) and `tests/samba_setup.py` (12) pass. On the bench, `id lunatic-net` shows its own group only, and `testparm` says `force user = lunatic-net`. On the EeePC since the deploy of task 12 |
| 10. The demo on the bench | **done** (2026-11-30, bench, Wine 0187 as of `027a4ce`): steps 1 to 10. Finding 1 is confirmed with the tab, so [decision 8](#decisions) was asked, and tasks 13 and 14 were built. Record: [Results of task 10](#results-of-task-10) |
| 11. `tools/share-rights.py` | **done** (2026-11-30, bench): `tests/share_rights.py` (8 cases) passes; the tool asks once per share and changes nothing without a y. Its use on the EeePC is task 12 |
| 12. On the EeePC | **partly done** (2026-11-30, [LOG](../tools/eeepc/LOG.md)): the backups, the deploy of `490c2fc` with its Wine, `lunatic-net`, a new ssh login and the Recycle Bin probe. Missing: [the steps listed in the task](#task-12-on-the-eeepc-with-the-user) |
| 13. Wine 0189: lists shown while they fit, and inherited ones | **done** (2026-11-30, bench; before the event, as task 14 needs it): `file_acl.py` C26, C27 and C29 to C31 pass, and the Recycle Bin probe ends with 0 on C: and H: |
| 14. Wine 0190: a folder's change reaches what is in it | **partly done** (2026-11-30, bench): `file_acl.py` C32 and C33 pass (34 cases, 0 failures), and with the tab a visitor overwrites a file that was there. 5000 files take about 1 s on the bench. Missing: the time on the EeePC (task 12) |
| 15, 16. After the event | open |
| 17. The docs | **done** (2026-11-30, bench): all 17 rows and the error text are done. `tests/smb_share.py` (24) and `tests/samba_setup.py` (12) pass in `w4w-acl`; the grep for old wording finds nothing. Row 4's section is in [architecture.md](../docs/architecture.md#access-lists-and-linux-permissions-wine-0120-0185-to-0188); its claims were checked against patches 0185, 0187 and 0188 |
| 18. Visitors cannot set extended attributes | **done** (2026-11-30, bench): `ea support = no` is in `samba_setup.py` and tested (`tests/samba_setup.py`, 12 pass), and with a share made by the tab (task 10, step 7). The EeePC gets it with task 12, step 1 |
| 19. Office XP and Visual Studio 6 on the bench | **not done on the bench, by the user's choice** (2026-11-30): Office's key was refused and Visual Studio's setup stopped at its Java update. Both programs are installed on the EeePC, so their check is [task 12, step 6](#task-12-on-the-eeepc-with-the-user). The bench's session was stopped. Record: [Results of task 19](#results-of-task-19) |

### What is left, in this order

1. ~~**[Task 17](#task-17-the-docs)**, the docs.~~ Done 2026-11-30.
2. ~~**[Task 18](#task-18-visitors-cannot-set-extended-attributes)**, one Samba setting with its test.~~ Done 2026-11-30.
3. ~~**[Task 10](#task-10-the-demo-on-the-bench)**, the demo.~~ Done 2026-11-30, see [its results](#results-of-task-10).
4. ~~**[Task 19](#task-19-office-xp-and-visual-studio-6-on-the-bench)**.~~ Not done on the bench, by the user's choice.
5. ~~**Tasks 13 and 14**~~, moved before the event by decision 8. Built 2026-11-30.
6. **The rest of [task 12](#task-12-on-the-eeepc-with-the-user)**, with the user.

Do not start tasks 15 and 16. Until task 12, step 4
has been done, nothing in the EeePC's home folder should be shared. No share is recorded there (last checked before the
deploy).

### Found after the deploy (2026-11-30)

Task 12's deploy was done before task 10, although the plan had them the other way round. This was then found by comparing
the plan with the repo, the log and the bench, and by trying things in throwaway containers of the bench image (removed
since). The EeePC itself was not looked at. It has the same code, so findings 1 and 2 are expected to be true there too.

1. **"Allow network users to change my files" does not cover the files that are already there.** Measured with Samba and
   the settings of `samba_setup.py`, in a writable share with a 0777 folder: a guest can make files and overwrite a 0666 one,
   but overwriting the user's 0644 file gives `NT_STATUS_ACCESS_DENIED`. Before task 9, visitors acted as the user, so they
   could. Nothing gives existing files new rights when a folder is shared: only 0188 walks the tree, and only for "private"
   (*read*). So promise 2 does not hold yet. Task 10, step 6 checks this with the tab, and [decision 8](#decisions) asks
   whether task 14 comes before the event.
2. **W16 happens with a real client.** In a writable share, a guest's `setea FILE wine.dacl junk` (`smbclient`) stored
   `user.wine.dacl` on the file. Task 5 makes Wine ignore *broken* lists, but a valid planted one would be shown until task 13.
   The Linux permissions stay as they are. Task 18 stops it.
3. **Debian's `sshd` accepts more than this plan said**: a home folder of 0770 or 0775, if only its owner is in the group.
   So 0770 cannot be used to check that `sshd` is strict. The 0710 that a share gives the home folder is accepted.
   Details: [What sshd accepts](#what-sshd-accepts).
4. **A `--deploy` deletes the Wine that the undo needs.** `container-build.sh --deploy` removes `.local/wine-install-old`
   before it moves the current install there. So the undo in the log for task 1's Wine no longer works (that folder now has
   the 0185 build), and one more deploy would also break the undo of task 12. See task 12, step 1.
5. **`w4w-acl` is not ready for task 10.** It has no laptop container, its session started before the last Wine build (same
   patches: the digests match), and its prefix additions have not run since. Task 10, step 2 sets it up.
6. **Some docs are wrong or missing**, among them what decision 7 asked for: task 17.
7. **The Office XP and Visual Studio 6 check** in [Risks](#risks) had no task. It is now task 19.

### The plan and the event

Tasks 2 to 14 and 17 to 19 are the **demo path, for the event** (by the end of 2026): decision 8 moved task 14, and with
it task 13, before the event. Tasks 15 and 16 come after it. Folders made later inside a private folder are private on
Linux (by the default ACL), and since task 13 their tab shows it.

The probes and Samba scripts behind this plan's measurements were not kept, and their container was removed. Their results
are in this plan, and B's settings are [here](#the-samba-design-tried).

## Tasks

### Task 1: the home folder block on the EeePC (with the user)

Ask first, and **keep one ssh session open until a new key login has worked**. Read-only checks first (they need asking too,
but change nothing):

- the home folder's file system and mount options (`findmnt -T ~`): ext4 without `noacl` is expected
- the modes of the home folder and the folders above it (`stat -c '%a %U %n' ~ /home`), the session's umask, the user's
  groups (`id`)
- what is shared now and the modes of those folders (`net usershare info --long`, then `stat` each path): **sharing has
  already opened some to 775 or 777**, and unsharing did not close them
- which files have a stored list, their sizes, and whether the Recycle Bin is sound:
  `find ~ -xdev -print0 | python3 -c "import os,sys; [print(len(os.getxattr(p,'user.wine.dacl',follow_symlinks=False)), p) for p in sys.stdin.read().split('\0') if p and 'user.wine.dacl' in os.listxattr(p,follow_symlinks=False)]"`
- whether the home folder's ext4 has `ea_inode` (`sudo tune2fs -l DEVICE | grep features`, ask first). Without it, one
  extended attribute holds at most about 4 KB, so longer lists cannot be stored there (C17)
- `/media/cr`, where udisks2 mounts sticks and discs: `stat -c '%a %U' /media/cr` and its access ACL
  (`python3 -c "import os; print(os.getxattr('/media/cr','system.posix_acl_access').hex())"`; see decision 7)

Write what was found under [Measured on the EeePC](#measured-on-the-eeepc). Then:

1. If the group or others can write to the home folder, ask the user, then take that away (`chmod go-w ~`): Wine 0185 does
   not. If the home folder or a folder above it is shared, have the user unshare it, then check the mode again: today,
   unsharing can leave it at 775.
2. With the user logged off, install the new Wine (`wine/container-build.sh --deploy HOST`, skill `eeepc`), update the
   checkout, then run the prefix additions. The install in `.local/wine-install` was built with 0185.
3. Apply the Samba settings: `sudo python3 session/samba_setup.py --user cr`. Updating the checkout alone does not hide dot
   files. Check with `testparm -s --parameter-name="veto files"`.
4. After logging in: share and unshare a test folder in the home folder. In between, check from another computer that a
   normal file opens and a dot file does not. Read `shares.log`.
5. Check that the home folder's mode is unchanged and open a **new** ssh login with the key. Only then may the user try to
   share My Documents. After closing the error message, check the mode again, and test another new login.
6. Add the [LOG.md](../tools/eeepc/LOG.md) entry, and update this plan and `BUGS.md`. To undo it, go back to the earlier Wine,
   checkout and Samba settings **together**, and do not share the home folder after that.

Commit: `tools/eeepc: the home folder block is on the EeePC`.

### Task 2: `session/posix_acl.py` and `session/wine_dacl.py`

Two small modules without Wine or Samba, used by tasks 3, 9 and 11. Write them with their tests, and run the tests on this
machine (`python3 tests/posix_acl.py`, `python3 tests/wine_dacl.py`; the scratchpad and `/tmp` take POSIX ACLs and `user.`
attributes).

`session/posix_acl.py`, in the [format above](#formats):

```python
ACCESS, DEFAULT = 'system.posix_acl_access', 'system.posix_acl_default'
USER_OBJ, USER, GROUP_OBJ, GROUP, MASK, OTHER = 0x01, 0x02, 0x04, 0x08, 0x10, 0x20

def read(path, name=ACCESS):
    """[(tag, id, perm)], sorted. Without the attribute: for ACCESS the three entries the mode gives,
    for DEFAULT []. id is None for USER_OBJ, GROUP_OBJ, MASK and OTHER."""
def write(path, entries, name=ACCESS):
    """Drops any MASK in ENTRIES and works it out again: the OR of GROUP_OBJ, USER and GROUP perms when there
    is a USER or GROUP entry, else none. Sorts and writes. DEFAULT with [] removes the attribute."""
def set_user(path, uid, perm):
    """Adds or replaces the USER entry for UID; perm 0 removes it. Then write()."""
def can_pass(path, uid, gids):
    """Whether UID, with groups GIDS, may pass through the folder PATH (x), as the kernel decides:
    the owner by USER_OBJ; a USER entry by perm & mask; then the group class (GROUP_OBJ if the folder's
    group is in GIDS, and GROUP entries in GIDS), each & mask: x if one gives it, refused if one matched
    and none gives it; then OTHER."""
```

`session/wine_dacl.py`, for `user.wine.dacl`:

```python
ATTRIBUTE = 'user.wine.dacl'
AUTO_INHERITED, PROTECTED, NEW_RULES = 0x0400, 0x1000, 0x80000000
ALLOW, DENY = 0, 1
OBJECT_INHERIT, CONTAINER_INHERIT, NO_PROPAGATE, INHERIT_ONLY, INHERITED = 0x01, 0x02, 0x04, 0x08, 0x10

class Malformed(ValueError): ...
def parse(data):  """(control, [(type, flags, mask, 'S-1-...')]). Malformed when a size or count does not fit the data."""
def build(control, entries):  """The bytes parse() reads."""
def read(path):  """parse() of the attribute, or None when there is none. Malformed passes up."""
```

Tests:

- `tests/posix_acl.py`: a 0700 folder plus `set_user(folder, 65534, 1)` shows 0710 and reads back with a mask of 1; a
  `chmod 700` makes `can_pass(folder, 65534, [])` false; `set_user(folder, 65534, 1)` again makes it true; `set_user(..., 0)`
  leaves 0700 and no attribute; a default ACL of `[(USER_OBJ, None, 7), (GROUP_OBJ, None, 0), (OTHER, None, 0)]` gives a new
  file 0600 under umask 022; `can_pass` for owner, named user, group and other. If `os.setxattr` fails with `EOPNOTSUPP`,
  the test is skipped with that reason.
- `tests/wine_dacl.py`: `parse(build(c, e)) == (c, e)` for allow and deny entries, flags and SIDs with 1 to 5
  sub-authorities; `Malformed` for a cut-off header, an AceCount larger than the entries, an AceSize of 0, and an AceSize
  past the end.
- Add both to the table in [docs/development.md](../docs/development.md#tests).

Commit: `session: read and write POSIX ACLs and Wine's stored access lists`.

### Task 3: the test `file-acl`, before any Wine change

Files: `tests/file-acl.c` (new), `tests/file_acl.py` (new), a line in `tests/build.sh`, rows in
[docs/development.md](../docs/development.md#tests).

**`tests/file-acl.c`** (built as `file-acl-test.exe`: `compile "$out/file-acl-test.exe" -municode "$root/tests/file-acl.c"
-ladvapi32`). It reads commands from stdin, one per line, fields separated by tabs, and answers each with one line (`ok`,
`ok<TAB>SDDL` or `error<TAB>code`), with `fflush(stdout)` after each:

| Command | What it does |
|---|---|
| `get PATH` | `GetNamedSecurityInfoW(PATH, SE_FILE_OBJECT, DACL_SECURITY_INFORMATION, ...)`, answered as SDDL with `ConvertSecurityDescriptorToStringSecurityDescriptorW(sd, SDDL_REVISION_1, DACL_SECURITY_INFORMATION, ...)` |
| `set PATH HOW SDDL` | the list from `ConvertStringSecurityDescriptorToSecurityDescriptorW(SDDL)`, set with `SetNamedSecurityInfoW(PATH, SE_FILE_OBJECT, DACL_SECURITY_INFORMATION \| FLAG, NULL, NULL, dacl, NULL)`. HOW `plain`: FLAG 0, `protected`: `PROTECTED_DACL_SECURITY_INFORMATION`, `unprotected`: `UNPROTECTED_DACL_SECURITY_INFORMATION` |
| `roundtrip PATH N` | N times: `get`, then `SetNamedSecurityInfoW` with that list and `DACL_SECURITY_INFORMATION` only. Answers as `get` after the last |
| `reset PATH SDDL` | the tab's call: `TreeResetNamedSecurityInfoW(PATH, SE_FILE_OBJECT, DACL_SECURITY_INFORMATION \| PROTECTED_DACL_SECURITY_INFORMATION, NULL, NULL, dacl, NULL, FALSE, NULL, ProgressInvokeNever, NULL)` |
| `mkdir PATH`, `create PATH` | `CreateDirectoryW(PATH, NULL)`; `CreateFileW(PATH, GENERIC_WRITE, 0, NULL, CREATE_NEW, 0, NULL)` and close |
| `hold PATH`, `holdget`, `close` | open PATH with `READ_CONTROL`, all sharing and `FILE_FLAG_BACKUP_SEMANTICS` and keep the handle; `GetSecurityInfo` on that handle, answered as `get`; close it |
| `quit` | ends |

**`tests/file_acl.py PROBE [--task N]`** runs in the bench container (`$B sh w4w-acl`, with `WINE=$W WINEPREFIX=$P` set). It
starts the probe with `WIN4WINE_EXTERNAL_SHELL=1` in its environment, talks to it through pipes, and checks the results with
`os.stat`, `posix_acl.read` and `wine_dacl.read` (task 2). It needs the home folder at 0700 (exit 2 with a message otherwise).
It makes `ROOT=/home/tester/acl-test` (0755), `ROOT/p700` (0700) and `ROOT/p755` (0755) anew, and a fresh folder for each case.
Before removing them it gives the user write access to everything. In SDDL given below, `U` stands for `S-1-5-21-0-0-0-1000`.
It reads entries from an answer with `\((A|D);([A-Z]*);([^;]*);;;([^)]*)\)`, and a list is protected when the text between
`D:` and the first `(` holds `P`. Wine may write well-known SIDs and rights as letters (`SY`, `WD`, `BA`, `FA`) or as numbers:
compare both forms. It prints `PASS name` or `FAIL name: expected ..., got ...` per case, and exits with the number of
failures. `--task N` runs only the cases of tasks up to N (column "Task"). Folders and files are made in p755 unless the case
says otherwise. "Default u 7, g 0, o 0" means the default ACL's `USER_OBJ`, `GROUP_OBJ` and `OTHER` perms, with no other
entries.

| Case | Task | Set up (Python), then the probe | Expected |
|---|---|---|---|
| A | 6 | for parents p700 and p755: folders 700, 750, 755, 770, 775, 777 and files 600, 640, 644, 664, made with `chmod`; `get`, `roundtrip 1`, `roundtrip 50` | mode unchanged; no `user.wine.dacl` and no access ACL appear; the answer after 50 is the `get` from before |
| C1 | 6 | folder 755 in p755; `set protected D:(A;OICI;FA;;;SY)(A;OICI;FA;;;U)` | 0700; default ACL u 7, g 0, o 0; `get` is protected |
| C2 | 6 | file 644; `set protected D:(A;;FA;;;SY)(A;;FA;;;U)` | 0600 |
| C3 | 6 | folder 700; `set protected` with C1's entries and `(A;OICI;0x1200a9;;;WD)` | 0755; default u 7, g 5, o 5 |
| C4 | 6 | folder 700; as C3 with `0x1301bf` for `WD` | 0777; default 7, 7, 7 |
| C5 | 6 | file 600; `set protected D:(A;;FA;;;U)(A;;FA;;;WD)` | 0666 (full control gives no `x`: W6) |
| C6 | 6 | file 755; `set protected D:(A;;FA;;;U)(A;;0x1200a9;;;WD)` | 0755 |
| C7 | 6 | file 700; as C6 | 0744 (`x` stays only where it was) |
| C8 | 6 | folder 755; `set protected D:(A;OICI;FA;;;U)(A;OICI;FA;;;BA)` | 0700 (decision 4) |
| C9 | 6 | folder 755; `set protected D:(A;OICI;FA;;;U)(A;OICI;0x1200a9;;;BU)` | 0700 (W5; Users get rights in task 16) |
| C10 | 6 | folder 755; `set protected D:(D;OICI;FW;;;WD)(A;OICI;FA;;;U)(A;OICI;FA;;;WD)` | 0555, and `user.wine.dacl` holds this list (W10) |
| C11 | 6 | folder 755; `set protected D:(A;OICI;FA;;;U)(A;;0x1200a9;;;S-1-22-1-65534)` | 0750; access ACL with `USER 65534` 5 and mask 5; default ACL u 7, g 0, o 0, **without** a `USER` entry |
| C12 | 6 | folder 750, no stored list; `get`, then `roundtrip 1` | `get` is protected and has an entry for `S-1-22-2-<tester's gid>`; still 0750 |
| C13 | 6 | folder with access ACL u 7, `USER 65534` 5, g 5, o 0 (shown 0750); `get`; `set protected` with that list and `(A;OICI;0x1200a9;;;WD)` | `get` has an allow entry for `S-1-22-1-65534` with read and execute (0x1200a9), without OI or CI; after the set: `USER 65534` still 5, other 5, 0755 |
| C17 | 5 | folder 755; `set protected` with `SY`, `U` and 200 entries `(A;;0x1200a9;;;S-1-5-21-1-2-3-N)`, N = 1 to 200 (about 7 KB) | `set` answers `ok`, and `get` has 202 entries (W4). The bench's Docker storage is btrfs, which stores that. On ext4 without `ea_inode` (likely the EeePC) the list cannot be stored: from task 6 on, `get` then answers the list made from the mode |
| C18 | 6 | file 644; `set protected D:(A;;FR;;;U)` | 0400; `get` is that list (W10) |
| C19 | 5 | folder 755; Python writes `user.wine.dacl` = control 0, then an ACL header with AclSize 8 and AceCount 50 | `get` answers a list made from the mode (it has `WD`); a `get` of ROOT afterwards still answers (W16) |
| C20 | 5 | folder 755; `set protected D:(A;OICI;FA;;;SY)(A;OICI;FA;;;U)` | the stored control has 0x80000000 set; `get` starts with `D:P` or `D:PAI`, with nothing else before the first `(` |
| C21 | 6 | folder 750, no stored list; `hold`, `holdget`; Python `chmod 0755`; `holdget` | first answer has `S-1-22-2-<gid>` and no `WD`; second has `WD` and no `S-1-22-2-<gid>` (W17) |
| C22 | 6 | folder 2775; `set protected D:(A;OICI;FA;;;U)(A;OICI;0x1200a9;;;WD)` | 02755 |
| C23 | 6 | after C1 on folder D: `mkdir D\sub`, `create D\f.txt`; Python `os.mkdir` and `open` beside them, umask 022 | folders 0700, files 0600 (W11) |
| C14 | 7 | folder X 755 in p755, folder Y 755 in X, no stored lists; `set Y unprotected D:(A;OICI;FA;;;U)` | Y 0755; `get Y` is not protected and has an entry for `WD` with `ID` |
| C15 | 7 | then 5 times: `get Y`, `set Y unprotected` with that list | as many entries after the 5th time as after the 1st (W4) |
| C16 | 7 | folder H 755 in p700; 5 times: share `set H unprotected D:(A;OICI;FA;;;U)(A;OICI;0x1200a9;;;WD)`, then unshare `set H unprotected D:(A;OICI;FA;;;U)` | after each share 0755 and default u 7, g 5, o 5; after each unshare 0700 and default u 7, g 0, o 0; `user.wine.dacl` as long after the 5th share as after the 1st |
| C24 | 8 | tree T 755 in p755: `a.txt` 644, `.hidden` 644, `run.sh` 755, `sub` 755, `sub/b.txt` 664, `link` a symlink to `ROOT/outside.txt` (644), `hard` a hard link to `ROOT/outside2.txt` (644); `reset T D:(A;OICI;FA;;;SY)(A;OICI;FA;;;U)` | `ok`; T 0700, `a.txt` 0600, `.hidden` 0600, `run.sh` 0700, `sub` 0700, `b.txt` 0600, `outside.txt` **0644** (not followed), `hard` 0600 (closing may change it); default ACL of T and `sub` u 7, g 0, o 0; `get T\sub` has `ID` entries and is not protected |
| C25 | 8 | then `reset T D:(A;OICI;FA;;;U)(A;OICI;FA;;;WD)` | `ok`; `a.txt` 0666, `sub` 0777, `.hidden` and `hard` stay 0600 (rule 4: never opened up) |
| C26 | 13 | after C1 on D: Python `chmod 0755 D`; `get D` | a list made from the mode (it has `WD`), not the stored one (W9) |
| C27 | 13 | after C1 on D: Python `os.mkdir(D/x)`; `get D\x` | entries with `ID`, as inherited from D |
| C28 | 10 | folder 755; `set protected D:(A;OICI;GA;;;SY)(A;OICI;GA;;;U)(A;OICIIO;GA;;;CO)`, then write the answer back (added 2026-11-30) | 0700; `get` and the stored list have `FA`, `FA`, and `GA` on the inherit-only entry (W18); writing back changes nothing |

Run it once now, with today's Wine: `python3 tests/file_acl.py /tmp/probes/file-acl-test.exe` (all cases). Most cases fail
then. That is expected. Put the list of failing cases in the commit message.

Done when: the probe builds without warnings, the driver runs every case and reports, and nothing outside `ROOT` changed
(check the home folder's mode).

Commit: `tests: access lists and Linux permissions (file-acl)`.

### Task 4: the Recycle Bin, before

The new mapping must not make XP call the Recycle Bin corrupted (see [the Recycle Bin](#the-recycle-bin-and-the-mark)). Make
a bin with lists written by today's Wine, and keep it until task 6 checks it:

```sh
$B sh w4w-acl <<'EOF'
cp /tmp/probes/recycle-test.exe /tmp/probes/startmenu.exe
WINEPREFIX=$P WIN4WINE_EXTERNAL_SHELL=1 $W 'Z:\tmp\probes\startmenu.exe' 'C:\recycle-probe'; echo "exit $?"
WINEPREFIX=$P WIN4WINE_EXTERNAL_SHELL=1 $W 'Z:\tmp\probes\startmenu.exe' 'H:\recycle-probe'; echo "exit $?"
EOF
```

With the session running, this uses its wineserver, which has the opt-in. Both must end with exit 0 (if the prefix has no
`H:`, leave that line out and note it). Note in this plan which `RECYCLER\<SID>` folders now have a `user.wine.dacl`. Do not
remove the container or its prefix before task 6. No commit of its own: task 6's commit names it.

**Result, 2026-11-30** (bench `w4w-acl`, Wine 0185 as built; `startmenu.exe` = `recycle-test.exe`): `C:\recycle-probe` exit 0,
the bin lists 1 item; `H:\recycle-probe` exit 0, the bin lists 2 items (the C: one too). Stored lists before task 5/6:
`drive_c/RECYCLER/S-1-5-21-0-0-0-1000` (mode 770, 172 bytes) and `/home/tester/RECYCLER/S-1-5-21-0-0-0-1000` (mode 770, 172 bytes);
the `RECYCLER` folders themselves (777) have none. Task 6 must keep the bin opening with its files and without a message.

### Task 5: Wine 0120: stored lists of any size, checked, and marked

Skill `wine-patch`: `wine/patch-edit.py sync`, `mark`, edit, `make server/all`, then `fold 0120`. Only `server/fd.c`
changes: `store_dacl` and `get_stored_dacl_sd`, which only 0120 touches. If `fold` refuses because a later patch touches the
same lines, stop and ask.

1. `get_stored_dacl_sd`: read into a heap buffer of `sizeof(control) + 65536` bytes instead of the 4096-byte one (an ACL is
   at most 65535 bytes). Free it on every way out.
2. Put only the known flags into the descriptor: `sd->control = SE_DACL_PRESENT | (control & (SE_DACL_AUTO_INHERITED |
   SE_DACL_PROTECTED))`. The server's control field has 32 bits, so the mark would otherwise reach other code.
3. Check the list before it is used: build the descriptor as now, then `if (!sd_is_valid( sd, sizeof(*sd) + sd->owner_len +
   sd->group_len + sd->dacl_len ))` free it and return NULL (as if there were none). `sd_is_valid` is declared in
   `server/security.h` and checks every entry's size and SID.
4. Mark new lists: `#define STORED_DACL_NEW_RULES 0x80000000`, and `store_dacl` stores `control | STORED_DACL_NEW_RULES`.
   **Mark from now on**, although only task 13 reads the mark: lists written before task 13 must not be judged by the old
   rules then.
5. Add to 0120's header, under Change: lists of any size are read, broken ones are ignored, and new ones carry the mark;
   under Evidence: `tests/file_acl.py --task 5`.

Done when: `file_acl.py --task 5` passes (C17, C19, C20); task 4's first command, run again, still ends with exit 0; `tests/netshare.c` and `tests/inherit-source.c` still pass.

Commit: `Wine 0120: stored access lists of any size are read, broken ones are ignored`.

### Task 6: Wine 0187: Linux permissions follow XP's access lists

**Decision 4 is taken** (Administrators get no Linux rights from a list). A new patch after 0186: `wine/patch-edit.py new
0187-server-external-unix-rights.patch --after 0186` (task 7 took 0186; take the next free number if others came first). Everything in it
acts only in the XP session; elsewhere the old code runs unchanged. Files: `server/fd.c` (POSIX ACL helpers beside the
`xattr_*` helpers), `server/file.c`, `server/change.c`, `server/file.h`.

**6.1 POSIX ACL helpers** in `server/fd.c`, declared in `server/file.h`, in the [format above](#formats):

```c
struct unix_acl_entry { unsigned short tag, perm; unsigned int id; };
struct unix_acl { unsigned int count; struct unix_acl_entry entry[64]; };
/* 1 read, 0 none (for ACCESS: the three entries from st_mode are filled in), -1 error or more than 64 entries */
int read_unix_acl( int fd, const struct stat *st, int is_default, struct unix_acl *acl );
/* Works out the MASK as task 2's write() does, sorts, then writes. An access ACL with only USER_OBJ,
 * GROUP_OBJ and OTHER is set with fchmod (keeping the setuid, setgid and sticky bits) and any stored
 * access ACL is removed; an empty default ACL removes the attribute. 0 or -1 with errno. */
int write_unix_acl( int fd, const struct stat *st, int is_default, const struct unix_acl *acl );
```

**6.2 From a list to Linux permissions**, `int sd_to_unix_acl( const struct security_descriptor *sd, const struct stat *st,
struct unix_acl *access, struct unix_acl *def )` in `server/file.c`. For every class (owner, the file's group, other, and
each Unix user or group named in the list) it keeps the bits allowed and the bits decided. It walks the entries **in
order**; the first entry that mentions a bit for a class decides it, as Windows does:

- skip entries with `INHERIT_ONLY_ACE` (they count only for the default ACL)
- bits: `r`, `w` and `x` from the mask, as in [Formats](#formats)
- the classes an entry's SID reaches:
  - Everyone: owner, group and other
  - the file owner's SID: owner
  - `S-1-22-2-<st_gid>`: group
  - `S-1-22-1-<uid>`: owner if uid is the file's owner, else a named user
  - `S-1-22-2-<gid>` with another gid: a named group
  - for **deny** entries only: any other SID in the caller's token reaches the owner. A deny Linux cannot express must
    give less, never more
  - any other SID (SYSTEM, Administrators, Users and so on): none (decision 4; task 16 for Users)
- allow: the class gets the bits not yet decided. Deny: they are decided and not given.
- `x`: folders get `x` where they get `r`. On files, a class keeps the `x` it has in `st_mode` only if it gets `r`; a list
  never adds `x` (W6).
- named entries go into `access` with their bits, and the mask is worked out by `write_unix_acl`.
- `def` (folders only): the same walk over the entries that have `OBJECT_INHERIT_ACE` or `CONTAINER_INHERIT_ACE`, with
  CREATOR OWNER reaching the owner too. No such entries: `def` is empty.

**6.3 From Linux permissions to a list**, replacing `mode_to_sd` where it is called (`file_get_sd`, `dir_get_sd`). The
entries, in this order; F is `OBJECT_INHERIT_ACE | CONTAINER_INHERIT_ACE` on folders and 0 on files:

1. SYSTEM, `FILE_ALL_ACCESS`, F (as now)
2. the owner, and its deny entry, as `mode_to_sd` makes them now, F
3. Administrators, as 0184 makes it, F
4. `S-1-22-2-<st_gid>` with the group's bits (from `GROUP_OBJ` when there is an access ACL, not from the mask), F, **only if**
   they differ from other's bits (W7)
5. each `USER` and `GROUP` entry of the access ACL as `S-1-22-1-<uid>` or `S-1-22-2-<gid>`, with its bits & mask, and
   **flags 0**: never inheritable (see [inheritance](#what-inheritance-becomes))
6. Everyone with other's bits, F, if there are any

Bits become rights as `mode_to_sd` does now: `r` gives `FILE_GENERIC_READ | FILE_GENERIC_EXECUTE`, `w` gives
`FILE_GENERIC_WRITE | DELETE | FILE_DELETE_CHILD`. The control is `SE_DACL_PRESENT | SE_DACL_PROTECTED`: a Linux mode does
not follow its parent. A `S-1-22-x` SID is built as `local_user_sid` is in `server/token.c`: revision 1, two
sub-authorities, authority 22, sub-authorities `{1, uid}` or `{2, gid}`.

**6.4 Reading** (`file_get_sd`, `dir_get_sd`): in the XP session, do not reuse `obj->sd` when the mode and owner are the same
(W17): make the list each time (one `fstat` and two `fgetxattr`). A valid stored list still replaces it, as now.

**6.5 Setting** (`file_set_sd`, `dir_set_sd`, when `DACL_SECURITY_INFORMATION` is set), in this order:

1. Whether the new list is protected: yes if `set_info` has `PROTECTED_DACL_SECURITY_INFORMATION` (0x80000000); no if it
   has `UNPROTECTED_DACL_SECURITY_INFORMATION` (0x20000000); otherwise yes if the new descriptor's control has
   `SE_DACL_PROTECTED`, and else **as the object is now**. The last case matters: until task 7, advapi32 never sets the
   bit, and a list written back without either flag must keep its protection, or rule 3 (step 2) never applies.
2. **Rule 3**: if the new list has the same bytes as the list `get_sd` gives now, and the same protection, return 1 and
   change nothing.
3. `sd_to_unix_acl` gives the access ACL and, on folders, the default ACL.
4. 0185's `opens_home`: compare with the current access ACL's `GROUP_OBJ`, `OTHER` and named entries, not with `st_mode`
   (whose group bits are the mask when there is an ACL). Refuse with `STATUS_ACCESS_DENIED` if the new ones give more.
5. Store the list (`store_dacl`, with the protection from step 1) **before** the mode changes (W10). If the file's mode has
   no `S_IWUSR`, `fchmod` it with `S_IWUSR` for that moment. If storing fails (on ext4, a list over about 4 KB), remove the
   old stored list (`xattr_fremove`) so that it is never shown, and go on: the rights are what counts.
6. `write_unix_acl` for the access ACL, then for the default ACL on folders (an empty one removes it).
7. If step 6 fails: `fchmod` back to the old `st_mode`, `file_set_error()`, return 0.

**6.6 Creating with a list** (`create_file` with `sd`): in the XP session, open with the mode that 6.2's access ACL gives
(group bits from `GROUP_OBJ`), then do 6.5's steps 5 and 6.

Header: Purpose (the tab's sentences hold for Linux programs and Samba), Wine before (W2, W3, W5–W8, W10–W12, W17), Change
(6.1 to 6.6), Evidence (`tests/file_acl.py --task 6`, `tests/recycle.c` with task 4's bin), Scope (XP session only). Row in
[docs/patches.md](../docs/patches.md), "It belongs with 0120 and has not been renumbered yet", as 0184 and 0185 say.

Done when, on the bench after a new build:

- `file_acl.py --task 6` passes
- task 4's bin: `startmenu.exe` (recycle-test) with a third file ends with exit 0, and the bin lists the old files too
- `tests/netshare.c`, `tests/inherit-source.c` and `tests/home-rights.c` pass
- the home folder is still 0700

Commit: `Wine 0187: Linux permissions follow XP's access lists`.

### Task 7: Wine 0186: `SetSecurityInfo` keeps a list protected, and inherits without duplicates

A new patch after 0185, `0186-advapi32-dacl-protection.patch` (done 2026-11-30; task 6 became 0187), **without** the opt-in: it is documented Win32 behaviour. In
`SetSecurityInfo` (`dlls/advapi32/security.c`), for `SE_FILE_OBJECT` with `DACL_SECURITY_INFORMATION` and a list:

1. Protected: from `PROTECTED_DACL_SECURITY_INFORMATION`, else not if `UNPROTECTED_DACL_SECURITY_INFORMATION`, else as the
   object is now (its control's `SE_DACL_PROTECTED`, read as the code does today).
2. Protected: the new list is the given one, with `INHERITED_ACE` cleared on every entry. Set `SE_DACL_PROTECTED` in the new
   descriptor (`SetSecurityDescriptorControl`).
3. Not protected: the given entries **without** `INHERITED_ACE` come first (W4: the old inherited ones are dropped), then the
   parent's inheritable entries, each with `INHERITED_ACE`:
   - for a file: the parent's entries with `OBJECT_INHERIT_ACE`, with `OBJECT_INHERIT_ACE`, `CONTAINER_INHERIT_ACE`,
     `NO_PROPAGATE_INHERIT_ACE` and `INHERIT_ONLY_ACE` cleared
   - for a folder: entries with `CONTAINER_INHERIT_ACE` keep their inheritance flags, without `INHERIT_ONLY_ACE` (with
     `NO_PROPAGATE_INHERIT_ACE`: all inheritance flags cleared); entries with only `OBJECT_INHERIT_ACE` become
     `INHERIT_ONLY_ACE | OBJECT_INHERIT_ACE` (with `NO_PROPAGATE_INHERIT_ACE`: left out)
   - whether the handle is a folder: `NtQueryInformationFile` with `FileBasicInformation`, `FILE_ATTRIBUTE_DIRECTORY`
   - change copies of the entries, never the parent's list (today `combine_dacls` writes into it)
   - set `SE_DACL_AUTO_INHERITED` in the new descriptor
4. Pass `SecurityInfo` on to `NtSetSecurityObject` unchanged: the server (task 6) reads the two flags too.

Done when: `file_acl.py --task 7` passes, and `tests/inherit-source.c` and `tests/netshare.c` still pass.

Commit: `Wine 0186: SetSecurityInfo keeps a list protected, and inherits without duplicates`.

### Task 8: Wine 0188: `TreeResetNamedSecurityInfoW`

A new patch after 0187, `0188-advapi32-tree-reset-security.patch`, without the opt-in. In `dlls/advapi32/security.c`:

```text
TreeResetNamedSecurityInfoW(name, type, info, owner, group, dacl, sacl, keep_explicit, progress, invoke, args)
  name NULL                               -> ERROR_INVALID_PARAMETER
  type is not SE_FILE_OBJECT              -> FIXME, ERROR_CALL_NOT_IMPLEMENTED
  info has more than DACL, PROTECTED_DACL and UNPROTECTED_DACL
                                          -> FIXME, ERROR_CALL_NOT_IMPLEMENTED (the tab needs only these)
  err = SetNamedSecurityInfoW(name, SE_FILE_OBJECT, info, NULL, NULL, dacl, NULL)   -- the chosen folder first
  if err: return err
  if name is not a folder: return ERROR_SUCCESS
  opening = dacl has an allow entry that children inherit (OBJECT_INHERIT or CONTAINER_INHERIT) for a SID other
            than the owner, CREATOR OWNER, SYSTEM and Administrators
  return walk(name)

walk(folder): for each entry of FindFirstFileW(folder\*) except "." and "..":
  child = folder\entry
  NtQueryInformationByName(child, FileStatLxInformation)   -- patch 0160; lstat, so a symlink is reported itself
  skip, without an error: ReparseTag != 0 or FILE_ATTRIBUTE_REPARSE_POINT (a symlink or a mount point)
  skip, without an error, when opening: a name starting with "." or NumberOfLinks > 1 (rule 4)
  skip with ERROR_ACCESS_DENIED: LxUid differs from the chosen folder's LxUid (another user's file)
  list = keep_explicit ? the child's entries without INHERITED_ACE : an empty ACL
  err = SetNamedSecurityInfoW(child, SE_FILE_OBJECT, DACL | UNPROTECTED_DACL, NULL, NULL, list, NULL)
        -- task 7 then adds what the folder above passes on
  progress: called as documented when given and invoke is not ProgressInvokeNever (only on errors with
            ProgressInvokeOnError); ProgressCancelOperation ends the walk, ProgressRetryOperation tries the child once more
  a folder that was set: walk(child) after it (the folder above is always set first)
  keep the first error, go on with the rest, and return it at the end (rule 5)
```

`TreeSetNamedSecurityInfoW` returns `ERROR_CALL_NOT_IMPLEMENTED` instead of success (rule 5).

Done when: `file_acl.py --task 8` passes (C24, C25), and on the bench, in the session, the tab: Properties of a new folder
in the home folder, Sharing, "Make this folder private", OK. Reopened, the box is ticked; `stat -c %a` shows 700, and 600 for
its files.

Commit: `Wine 0188: Make this folder private sets the rights on the folder and everything in it`.

### Task 9: Samba as `lunatic-net`

**Decisions 5 and 7 are taken** (other local accounts may not pass through the home folder; sticks under `/media/cr` are refused as shares, and that is documented). `samba_setup.py` and `smb_share.py` go into **one commit**: the first
alone would make every share in the home folder unreachable.

**`session/samba_setup.py`**:

- `settings()`: replace `force user = {user}` with these lines. The rest stays, and the user is still needed for the polkit
  rule:

  ```ini
      force user = lunatic-net
      inherit owner = unix only
      create mask = 0666
      directory mask = 0777
      hide unreadable = yes
      wide links = no
  ```

- The account: when it runs on `/` and `pwd.getpwnam('lunatic-net')` fails, run
  `useradd --system --user-group --no-create-home --home-dir /nonexistent --shell /usr/sbin/nologin --comment 'LunaticOS
  network visitors' lunatic-net`. Then check `os.getgrouplist('lunatic-net', gid)` is only its own group; otherwise stop with
  an error (do not change it).
- `--check`: also "needed" when the account is missing. The changed `settings()` already makes an old `force user = cr`
  count as needed.
- `--undo`: as now. It leaves the account, and prints that `userdel lunatic-net` removes it after
  `session/smb_share.py --clear`.
- The docstring: who visitors act as, and why (decision 1).
- `tests/samba_setup.py`: the new lines, `--check` on a file with `force user = cr`, and the account made through a stand-in
  for `useradd`.

**`session/smb_share.py`**:

- `is_private(path)`, as [the test below](#how-smb_sharepy-tells-a-private-folder) says, with `wine_dacl.read`. A list that
  is `Malformed` counts as private (the safe side), with a line on stderr.
- The state file `$XDG_STATE_HOME/win4wine/share-entries.json` (default `~/.local/state/win4wine/`):
  `{"folders": {"/home/cr": ["photos", "music"]}}`, for each folder that has an entry made here, the shares (in lower case)
  that need it. Only entries listed there are ever removed.
- `add()`, after the home folder check, **before** `net usershare add`:
  1. the account's uid and groups (`pwd.getpwnam`, `os.getgrouplist`). Missing: `Refused(SERVER_NOT_STARTED, ...)` naming
     `samba_setup.py`.
  2. if the folder itself `is_private`: `Refused(ACCESS_DENIED, ...)`.
  3. for each folder above it, nearest first, up to `/`: nothing if `posix_acl.can_pass` already allows it. Otherwise refuse
     with `ACCESS_DENIED` if it `is_private` ("... is private") or belongs to another user ("visitors cannot pass through
     ..."). Otherwise it needs an entry.
  4. `posix_acl.set_user(folder, uid, 1)` for each such folder, and record them. If the home folder is one of them, check
     that its mode is now exactly 0710, or undo and refuse.
  5. if `net usershare add` or starting Samba fails: remove the entries this call made, and their records.
- `delete()`: after `net usershare delete`, remove the share's name from every folder's list. A folder whose list is now
  empty loses its entry (`set_user(folder, uid, 0)`) and its record.
- `start()` (at logon), for each recorded folder: drop names whose usershare file is gone. A folder with no names left loses
  its entry. A folder that `is_private` now loses its entry and record, and gets a line in `shares.log`: `"FOLDER" is private:
  NAMES cannot be reached`. Otherwise, if `can_pass` fails (after a `chmod 700 ~`), the entry is put back.
- `--clear`: removes every recorded entry and empties the file (for `--undo`).
- Make the user's uid, the folder's owner and the account testable, as `run` and `home` are now (arguments of `Samba`).

Tests in `tests/smb_share.py`, on real folders under the temporary directory (POSIX ACLs work there), with a made-up
account uid (e.g. 65534):

- the home folder gets the entry and shows 0710; deleting the share takes it away and leaves 0700
- two shares below one folder, deleted in either order; nested shares; a symlinked path
- an unshared 0700 folder above (stored list with Administrators) gets an entry; a private one (stored list with only `U`
  and `SY`) is refused and gets none
- a folder that was unshared (0700, stored list with Administrators) can be shared itself
- a private folder cannot be shared itself
- a folder made private after a share below it: `start()` takes no entry back, removes the record and writes the line
- a share removed with `net usershare delete` outside: `start()` removes its entry
- after `chmod 700` of the home folder, `start()` puts the entry back and the mode is 0710 again
- a folder above that belongs to another user and that the account cannot pass: refused
- `net usershare add` fails: no entry is left
- `--clear`

Done when: `tests/smb_share.py` and `tests/samba_setup.py` pass here; on the bench (`$B stop`, `$B sync`, `$B start`):
`id lunatic-net` shows one group, and `testparm -s --parameter-name='force user'` says `lunatic-net`. Docs:
[docs/architecture.md](../docs/architecture.md#sharing-folders-xp-explorerhelperslunaticsharec-sessionsmb_sharepy) (who
visitors act as, the entries above shares), [INSTALL.md](../INSTALL.md) (the account), and samba.md's decisions 3 and 12
link here.

Commit: `samba: visitors act as lunatic-net, and pass only through folders that are not private`.

### Task 10: the demo on the bench

Do tasks 17 and 18 first. This task also has task 8's missing check, the tab itself. Do the steps in order, since each one
uses what the one before it left behind. After each step, write what you saw under
[Results of task 10](#results-of-task-10). The `sshd` commands in step 3 were run in a throwaway container. The other commands
were written from the scripts and have not been run.

Use your scratchpad for the pictures. In each shell, first set `B=tools/bench/bench.sh`.

**Step 1: `tools/show-rights.py PATH...`**, which only reads. For each path it prints:

- one line with the mode (four octal digits), `owner:group` and the path
- `access:` and `default:`, each only if the path **has that attribute**, with entries such as `u::rwx u:lunatic-net:--x g::---
  m::--x o::---`. Check with `os.listxattr`, since `posix_acl.read` makes up entries from the mode when there is no access ACL
- `list:`, only if there is a `user.wine.dacl`: the control flags in hex, then each entry's type, flags, mask and SID, from
  `wine_dacl.read`. For `wine_dacl.Malformed`, print `list: broken:` and the reason

It imports both modules from `session/`, which it finds from its own path. Put a usage line at its head, and mention the tool in
the skills `bench` (with `stage-edit.py`) and `eeepc`.

Commit: `tools: show-rights.py prints a path's mode, POSIX ACLs and stored list`.

**Step 2: set up the bench.** The two digests must be equal. If they are not, run `$B stop w4w-acl` and
`wine/container-build.sh` first.

```sh
cat .local/wine-install/win4wine-patches; python3 wine/patch-state.py --digest wine/patches
$B stop w4w-acl && $B sync w4w-acl && $B prefix w4w-acl && $B smb w4w-acl && $B start w4w-acl
$B sh w4w-acl <<'EOF'
umask 022
rm -rf ~/c17-* ~/dump-* ~/recycle-probe              # left by the earlier tests; keep RECYCLER
mkdir -p ~/'Holiday Photos/Private' ~/Plain ~/ssh-test
cp /opt/assets/pictures/{beach,palmtree,airplane}.bmp ~/'Holiday Photos/'
echo 'Only for me.' > ~/'Holiday Photos/Private/diary.txt'
echo copy > ~/Plain/copy.txt; echo move > ~/Plain/move.txt
find ~/'Holiday Photos' ~/Plain -type d -exec chmod 755 {} + -o -type f -exec chmod 644 {} +
python3 tools/show-rights.py ~ ~/'Holiday Photos' ~/'Holiday Photos'/* ~/'Holiday Photos/Private/diary.txt'
id lunatic-net; testparm -s --parameter-name='force user' 2>/dev/null; testparm -s --parameter-name='ea support' 2>/dev/null
echo end
EOF
```

Expected: 0700 for the home folder, 0755 for the two folders and 0644 for the files. There is no `access:`, `default:` or
`list:` line. `lunatic-net` is only in its own group, and the settings are `lunatic-net` and `No` (task 18).

**Step 3: ssh while something is shared.** `openssh-server` goes into the container, not into the image. The share is made
with `smb_share.py`, without the tab.

```sh
docker exec w4w-acl sh -c 'apt-get update -qq </dev/null && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq \
    --no-install-recommends openssh-server </dev/null >/dev/null && mkdir -p /run/sshd'
$B sh w4w-acl <<'EOF'
umask 077; mkdir -p ~/.ssh
[ -f ~/.ssh/probe ] || ssh-keygen -q -t ed25519 -N '' -f ~/.ssh/probe </dev/null
cat ~/.ssh/probe.pub > ~/.ssh/authorized_keys; echo end
EOF
docker exec w4w-acl /usr/sbin/sshd -p 2222 -o StrictModes=yes -o UsePAM=no -o PerSourcePenalties=no \
    -o PidFile=/run/sshd-probe.pid -E /tmp/sshd.log
$B sh w4w-acl <<'EOF'
login() {
    if ssh -n -p 2222 -i ~/.ssh/probe -o BatchMode=yes -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null \
        tester@localhost true >/dev/null 2>&1; then r=accepted; else r=refused; fi
    echo "$1: home $(stat -c %a ~), $r"
}
share() {
    printf 'op=%s\nname=sshtest\npath=/home/tester/ssh-test\nresult=/tmp/share.result\n' "$1" > /tmp/share.req
    python3 session/smb_share.py /tmp/share.req </dev/null; cat /tmp/share.result; echo
}
login 'nothing shared'
share add; login 'shared'; python3 tools/show-rights.py ~
chmod 777 ~; login 'control'; chmod 710 ~; login 'after the control'
share delete; login 'unshared'; python3 tools/show-rights.py ~
rmdir ~/ssh-test; echo end
EOF
docker exec w4w-acl sh -c 'kill $(cat /run/sshd-probe.pid)'
```

| Login | Home folder | Expected |
|---|---|---|
| nothing shared | 700 | accepted |
| shared | 710 | accepted. `access:` has `u:lunatic-net:--x` and the mask `--x` |
| control | 777 | **refused**. Otherwise this check proves nothing: stop. Do not use 770, which [`sshd` can accept](#what-sshd-accepts) |
| after the control | 710 | accepted |
| unshared | 700 | accepted, with no `access:` line |

`PerSourcePenalties=no` is needed: without it, a few refused logins make `sshd` drop all new connections from that address
for a while, and correct logins fail too. **If "shared" is refused, stop and tell the user at once**: on the EeePC, sharing
anything in the home folder could then end ssh access.

**Step 4: the tab** (the check missing from task 8). For the driver, in `w4w-acl`:

1. Open My Documents. Right-click Holiday Photos and choose "Sharing and Security...". Tick "Share this folder on the
   network". Leave the share name XP suggests, and report it. Take `share.png`, then click OK. If there is a message (about
   the length of the name, for example), take a picture, click Yes, and report it.
2. Open Holiday Photos. Right-click Private, choose "Sharing and Security...", tick "Make this folder private", and click OK. If
   XP asks about a password, take a picture, click No, and report it.
3. Open Private's Sharing tab again. **Expected: the box is ticked.** Take `private-ticked.png`, then click Cancel.
4. Open Holiday Photos' Sharing tab again. **Expected: it is still shared.** Take `still-shared.png`, then click Cancel.
5. In the Holiday Photos window, right-click the background, choose "Open in Linux Terminal", and type `ls -l`. Take `ls.png`,
   and close the terminal.

Then run:

```sh
$B sh w4w-acl <<'EOF'
python3 tools/show-rights.py ~ ~/'Holiday Photos' ~/'Holiday Photos'/* ~/'Holiday Photos/Private/diary.txt'; echo end
EOF
```

Expected: home folder 0710, Holiday Photos 0755, its pictures 0644, Private 0700 with `default: u::rwx g::--- o::---`, and
diary.txt 0600. `ls.png` shows `drwx------` for Private. If any of this is different, **stop and tell the user at once**.

**Step 5: a visitor reads.** Put the share's name from the first command into `SHARE`:

```sh
docker exec w4w-acl-laptop smbclient -N -g -L //w4w-acl
SHARE='Holiday Photos'
V() { docker exec w4w-acl-laptop smbclient -N "//w4w-acl/$SHARE" -c "$1"; }      # define it again in each new shell
V 'ls'
V 'get beach.bmp /tmp/beach.bmp'
V 'ls Private\*'
V 'get Private\diary.txt /tmp/diary.txt'
```

Expected: `ls` shows the three pictures and not Private. `beach.bmp` is copied. The last two commands fail: write down the
exact error. Keep the output of `ls` for step 10.

**Step 6: a visitor changes files.** The driver opens Holiday Photos' Sharing tab, ticks "Allow network users to change my
files", and clicks OK. It opens the tab again, checks that both boxes are ticked, takes `writable.png`, and clicks Cancel. Then:

```sh
rights() { printf 'python3 tools/show-rights.py ~/"Holiday Photos" ~/"Holiday Photos"/*; echo end\n' | $B sh w4w-acl; }
rights
V 'lcd /srv/smb/public; put Welcome.txt'; rights
V 'lcd /srv/smb/public; put Welcome.txt beach.bmp'
V 'del Welcome.txt'
V 'rename Private Other'; rights
V 'rename Other Private'; rights
```

| Action | Expected |
|---|---|
| after the tick | Holiday Photos 0777, the pictures still 0644 |
| make Welcome.txt | allowed: owner `tester`, mode 0666 |
| overwrite beach.bmp, which was there before | **refused** (finding 1). If it is allowed, write that down: finding 1 is then wrong for the tab |
| delete Welcome.txt | allowed |
| rename Private | not known: write the result here and under [Limits](#limits-that-stay). At the end its name must be Private again. If the visitor cannot rename it back, use `mv` in the container |

If the overwrite was refused, **ask the user [decision 8](#decisions)**. Go on with step 7 without waiting for the answer.

**Step 7: a visitor cannot plant a list** (task 18, now with a share made by the tab):

```sh
V 'lcd /srv/smb/public; put Welcome.txt ea.txt; setea ea.txt wine.dacl junk'
$B sh w4w-acl <<'EOF'
python3 -c "import os; print(os.listxattr(os.path.expanduser('~/Holiday Photos/ea.txt')))"; echo end
EOF
V 'del ea.txt'
```

Expected: `NT_STATUS_EAS_NOT_SUPPORTED`. The list of attributes has `user.DOSATTRIB` and not `user.wine.dacl`. It may also have
`system.posix_acl_access`.

**Step 8: unshare.** The driver unticks "Share this folder on the network" for Holiday Photos and clicks OK. Then:

```sh
$B sh w4w-acl <<'EOF'
python3 tools/show-rights.py ~ ~/'Holiday Photos' ~/'Holiday Photos'/* ~/'Holiday Photos/Private/diary.txt'
cat ~/.local/state/win4wine/share-entries.json; echo; net usershare list </dev/null; echo end
EOF
```

Expected: Holiday Photos 0700, because it inherits from the 0700 home folder. The home folder is 0700 again and has no `access:`
line. Private is still 0700 and diary.txt 0600. `share-entries.json` names no folder, and no share is listed.

**Step 9: open questions.** These have no expected result, except where one is given. Write down what happens. A surprise here
is not a reason to stop, unless **a file or folder becomes more open than it was**, or a program crashes.

1. Where does the tab's "Shared Documents" link lead? Write down the path.
2. Where is "Make this folder private" offered, and can it be ticked? Only look, and click Cancel each time:
   - a folder outside the home folder: `docker exec w4w-acl install -d -o tester -g tester /srv/outside`, then
     `Z:\srv\outside`
   - a new folder on the Desktop
   - a folder on a stick: `$B usb w4w-acl plug holiday --label HOLIDAY`, and afterwards `$B usb w4w-acl yank holiday`
   - a folder on a drive mapped to `\\laptop\Public`. **Expected: not offered.** Disconnect the drive afterwards.
3. What happens to a file's rights in Explorer? Run `show-rights.py` on the file, and on Private, before and after each step:
   copy `Plain\copy.txt` into Private, move `Plain\move.txt` into Private, then move `move.txt` back to Plain. Private must stay
   0700 the whole time. If a moved file keeps its old rights, that is how Linux does it: add it to [Limits](#limits-that-stay).
4. What does unticking "private" call? Run `$B stop w4w-acl` and `$B start w4w-acl '+advapi'`. The driver unticks "Make this
   folder private" on Private and clicks OK. Run `show-rights.py` on Private and diary.txt. Search all the logs in the
   container, since `$B logs` shows only their ends:

   ```sh
   $B sh w4w-acl <<'EOF'
   grep -h -E 'TreeReset|TreeSet|SetNamedSecurityInfo' ~/supervisor.log ~/.local/state/win4wine/*.log | tail -20; echo end
   EOF
   ```

   Afterwards, run `$B stop w4w-acl` and `$B start w4w-acl` to turn the trace off.

**Step 10: pictures and docs** (skill `screenshots`). In one commit:

- Pictures, cropped, in `docs/images/showcase/`: `private-tab.png` (from `private-ticked.png`) and `private-ls.png` (from
  `ls.png`).
- A new section **Private folders** at the top of [docs/showcase.md](../docs/showcase.md), above User accounts. It says what the
  box does and shows both pictures. The visitor's `ls` from step 5 goes in as a code block, not a picture. Then the line
  in italics: bench, date and commit. Link the section from this plan's status.
- [docs/architecture.md](../docs/architecture.md), Sharing folders, **Limits**: take out that "Make this folder private" does
  nothing, but keep the firewall link. Add the limits found in steps 6 and 9.
- [plans/samba.md](samba.md#open): the entry `"Make this folder private" (found 2026-11-29, not built)` becomes: built, see
  this plan. Remove its "What it takes" and "Where it would still differ", and keep "On XP".
- [README.md](../README.md), the feature list: add "Make this folder private" to the line on XP's Sharing tab.
- `IDEAS.md`, Private folders (with `stage-edit.py`): replace the two lines of text with
  `Built, and on the EeePC: [plans/acl-overhaul.md](plans/acl-overhaul.md). What is left is there.`
- `BUGS.md` (not committed): the status of `"Make this folder private" does nothing` becomes **fixed** (Wine 0186 to 0188,
  checked on the bench, with the date; not yet checked on the EeePC). Add finding 1 as a new open bug, if step 6 confirmed it.
- In this plan: row 8 becomes done, and row 10 too if all steps were done.

Done when: steps 1 to 10 were done, all results are written below, and both pictures were looked at. If finding 1 was
confirmed, decision 8 has been asked (the answer is not needed for this task). Afterwards run `$B stop w4w-acl`, but keep the
container.

Commit: `docs: private folders, shown on the bench`.

#### Results of task 10

For each step, the date, what was seen, the exact error texts, and where it differed from the expected result.

**Stopped at step 4 (2026-11-30).** Step 4 failed, so the rest of the task waits for the user (the rule in
[Where things stand](#what-is-left-in-this-order)). Steps 1 to 3 were done in the bench `w4w-acl`, with the bench's patch
digest `09fe988b…` (equal to the install's).

- **Step 1** (`tools/show-rights.py`): done, commit `af2830d`. Tried on a scratch folder: `access: u::rwx u:nobody:--x
  g::--- m::--x o::---` with mode 0710; a stored list parsed; a stored list with a cut-off header shows `list: broken`.
- **Step 2** (set-up): the digests are equal. `show-rights.py` gave 0700 for the home folder, 0755 for `Holiday Photos` and
  `Private`, 0644 for the three pictures and `diary.txt`. No `access:`, `default:` or `list:` line. `id lunatic-net` gives
  its own group only; `testparm` says `force user = lunatic-net` and `ea support = No`. As expected.
- **Step 3** (ssh with a share): as expected on every row. Nothing shared: home 700, accepted. Shared: home 710, accepted,
  `access: u:lunatic-net:--x` with mask `--x`. Control (`chmod 777`): **refused**. After the control (710): accepted.
  Unshared: 700, accepted, no `access:` line. `PerSourcePenalties=no` was used; no login was refused by penalty.
- **Step 4** (the tab), **failed**. "Share this folder on the network" ticked, the name `Holiday Photos` suggested. OK gave
  XP's warning "If the share name is longer than 12 characters, this folder cannot be accessed by computers running Windows
  985E ... Do you want to use the share name "Holiday Photos" anyway?"; Yes was clicked. Then the dialog stayed open, and no
  share was made: `net usershare list` is empty and no line was written to `shares.log`. A later OK did nothing either. The
  tab then showed **"An error occurred while trying to share Holiday Photos. Semaphore timeout. The shared resource was
  not created at this time."** (picture of the tab's dialog: `t10/err1.png` in the scratchpad, not in Git). The rights did not change.
  - **Cause, found in the log**: `~/.local/state/win4wine/xp-shell.log` (the session's log) has
    `ModuleNotFoundError: No module named 'posix_acl'` from `drive_c/xp/bin/smb_share.py`, line 47. The helper now imports
    `posix_acl` and `wine_dacl` (task 9), but `bridge-wm/build.sh` copies only `session/smb_share.py` to `.local/bridge`,
    and `prefix/extras.py` (`HELPERS`) copies only `smb_share.py`. The two modules never reach `C:\xp\bin`. The bench's
    helper ran from the prefix, so every share from the tab fails the same way.
  - **Test of that cause** (bench only, removed afterwards): copying `session/posix_acl.py` and `session/wine_dacl.py` into
    `drive_c/xp/bin` of the bench prefix let the helper run on a request: `add 'Holiday Photos': ok`, and `net usershare`
    listed it. Then `op=delete`: `ok`. A GUI retry after that did not finish cleanly (the window stayed in the screenshot
    with no share), so it is not counted as a result.
  - **Not known**: whether the EeePC has the same missing files. Its prefix was made by the same `extras.py`, so it is
    likely. Looking there needs the user's OK.
- **Steps 5 to 10**: not done. Step 6 (writable share) and step 10 (pictures) also need the tab.
- The bench is back in the state of step 2 (no share, folders 0755 and 0644, home 0700). A `Holiday Photos Properties`
  window may still be listed by the session: it is not a share.

**The fix** (approved by the user, 2026-11-30, commit `91cd1b4`): the two modules go into the bridge and `HELPERS`, `VERSION`
is 24. Then the bench was re-run from step 4:

- **Step 4, part 1** (share): OK, Yes to the long-name warning, and the tab made the share. `net usershare` lists `Holiday
  Photos`. The home folder is 0710 with `access: u:lunatic-net:--x` (mask `--x`); Holiday Photos is 0755. As expected.
  Two clicks on OK were needed the first time; the dialog closed after Yes in this run.
- **Step 4, part 2** (private): Private's Sharing tab, "Make this folder private" ticked and OK. No password prompt. The
  rights are as expected: Private **0700**, `default: u::rwx g::--- o::---`, diary.txt **0600**, Holiday Photos 0755 and
  the home folder still 0710.
- **Step 3 (the box), DIFFERENT, stopped here**: after OK, the tab reopened on Private shows **"Make this folder private"
  unticked** and enabled. The plan expects it ticked. The stored list of Private (control `0x80001000`) has SYSTEM and the
  user only, with `OBJECT_INHERIT|CONTAINER_INHERIT`. Picture: `t10/private-ticked.png` in the scratchpad. The cause is not
  known: the tab decides "private" by the rights it reads (BUGS.md, the folder that could not be shared again), and that
  reading is not yet checked against this list.
- **Not done**: the tab's view of Holiday Photos after the private step, unsharing, the visitor's reads and writes (steps 5 to 10).

The step rule applies: the task waits for the user's answer about the box.

**The box: cause and fix** (2026-11-30, commit `027a4ce`). The tab writes the list with `GENERIC_ALL` (`0x10000000`) and Wine
stored it so. Reopened, the tab asked `GetEffectiveRightsFromAclW` once, for the user, found no file rights and left the box
unticked (`+advapi`). With only the mask changed by hand to `0x1f01ff` the box was ticked. Wine 0187 now maps generic rights
(W18, `file_acl.py` C28, which failed on the build before). After the new build: `file_acl.py --task 10` 0 failures (27
cases, C16 included), `netshare` (25), `inherit-source` (12) and `home-rights` (4) pass, the Recycle Bin probe ends with 0 on
C: and H:, and the home folder is 0700.

**Run again from step 2** (2026-11-30, with that build; step 3 was not repeated, as nothing it uses changed):

- **Step 2**: as expected.
- **Step 4**: as expected on every point. The name `Holiday Photos`, Yes to the long-name warning; one click on OK. No
  password prompt for Private. Reopened, **the box is ticked** and enabled, and network sharing is greyed. Holiday Photos is
  still shared. Home 0710, Holiday Photos 0755, pictures 0644, Private 0700 with `default: u::rwx g::--- o::---`, diary.txt
  0600. `ls -l`: `drwx------+ ... Private`.
- **Step 5**: as expected. The listing has the three pictures and not Private; `beach.bmp` is copied;
  `ls Private\*` gives `NT_STATUS_ACCESS_DENIED listing \Private\*`, `get` gives
  `NT_STATUS_ACCESS_DENIED opening remote file \Private\diary.txt`.
- **Step 6**: both boxes ticked. Holiday Photos 0777, pictures still 0644, Private still 0700. `Welcome.txt` was made
  (owner `tester`, group `lunatic-net`, 0666) and deleted. **Overwriting `beach.bmp` was refused**
  (`NT_STATUS_ACCESS_DENIED opening remote file \beach.bmp`): finding 1 holds with the tab. **Renaming Private to Other and
  back was allowed**; it stayed 0700.
- **Step 7**: `set_ea \ea.txt: NT_STATUS_EAS_NOT_SUPPORTED`; the file has `user.DOSATTRIB` only.
- **Step 8**: as expected. Holiday Photos 0700, home 0700 without `access:`, Private 0700, diary.txt 0600, no folder in
  `share-entries.json`, no share. The tab then offers both boxes again, unticked.
- **Step 9.1**: "Shared Documents" opens `C:\users\Public\Documents`.
- **Step 9.2**: the private box is greyed for `Z:\srv\outside` and for a folder on a stick, and offered for a new folder on
  the Desktop. A folder on a drive mapped to `\\laptop\Public` has no "Sharing and Security..." and no Sharing tab.
  (`net use` did not map the drive and said nothing; the Map Network Drive dialog did. Not looked into.)
- **Step 9.3**: a copy into Private is 0600. A file moved into Private became 0600, and moved back to Plain 0644 again, each
  time with the inherited list of the target: Explorer sets the rights again, as XP does. Private stayed 0700.
- **Step 9.4**: unticking calls only `SetNamedSecurityInfoW` on the folder, flags `0x20000004` (DACL, unprotected). Private
  took what Holiday Photos passes on (0700, as that folder was unshared). What was in it kept its lists and modes.
- **More than the plan asked**: ticked again, a folder inside Private shows the box ticked and greyed, with "The options on
  this tab are disabled because this folder is in another folder that is private"
  ([picture](../docs/showcase.md#private-folders)).

### Task 11: `tools/share-rights.py`, for shares made before task 9

Files shared before task 9 were reachable because every visitor acted as the user. Now visitors need `r` for others on
files and `r-x` on folders. `tools/share-rights.py [--fix] [FOLDER...]` (default: the paths of all usershares in
`/var/lib/samba/usershares`):

- for each share, it lists the files and folders below it that others cannot read, leaving out names starting with a dot,
  symlinks (`os.walk(followlinks=False)`), other file systems (`st_dev` differs) and other users' files
- with `--fix` it asks once per share: `Let visitors read N files and folders in SHARE? [y/N]`. Then it gives group and
  others `r` on files and `r-x` on folders (`chmod`), and prints each change
- **never** without being asked: a 0600 file may be meant to stay closed
- a usage line at its head, a test `tests/share_rights.py` on a temporary tree, a row in docs/development.md, and a mention
  in the skill `eeepc`

Commit: `tools: share-rights.py lets visitors read shares made before, after asking`.

### Task 12: on the EeePC (with the user)

**Ask before every step that changes something**, and use the skill `eeepc`. **Keep a second way in**, the keyboard or an ssh
session that stays open, until a new key login has worked while something is shared (step 4).

Done on 2026-11-30 (entry "access rights deployed" in the [LOG](../tools/eeepc/LOG.md)). Do not do it again:

- the backups: `~/acl-backup.txt`, `~/acl-backup-dacl.txt`, and `~/acl-backup-prep/` with `smb.conf`, the shares, and the
  prefix (2.9 GB). `tools/eeepc/dacl-backup.py` was written for this. The package `acl` was installed, but not added to
  `scripts/setup.sh`, since only the backups need it
- the deploy of `490c2fc`: the checkout, its Wine, the prefix additions, and `samba_setup.py` (which made `lunatic-net`)
- after logging in: a new ssh login works (nothing was shared then), and the Recycle Bin probe ends with 0 on C: and H:. The
  probe does not show messages, so **nobody has looked at the screen yet**

What is left, after tasks 10 and 17 to 19 and 13 and 14. **Time the walk** (task 14) after step 1:
`tools/eeepc/acl-walk-time.py` with the probe built here. If allowing changes to 5000 files takes more than a few seconds,
tell the user the number before going on.

1. **Update the checkout, the Wine and the prefix** (the user is logged off, as the skill says; ask first). Task 10 needs a
   **new Wine** (0187, `027a4ce`; 0189 and 0190). **Before** the `--deploy` run
   `mv ~/win4wine/.local/wine-install-old ~/win4wine/.local/wine-install-before-0186`, otherwise the deploy deletes it. Put
   the new path into the undo of the LOG entry. After the checkout, run `bridge-wm/build.sh` and the prefix additions: they
   bring the share helper's two modules (`91cd1b4`), without which sharing from the tab fails. Run
   `sudo python3 session/samba_setup.py --user cr` for task 18, and check that `testparm -s --parameter-name='ea support'`
   says `No`. Changes to the session take effect at the next login.
2. **Look, without changing anything:** `getent group cr`, `stat -c '%a %n' ~ ~/.ssh ~/.ssh/authorized_keys`,
   `dpkg-query -W openssh-server`, `net usershare info --long`, and `python3 tools/show-rights.py ~ ~/"share test"`. Write the
   results under [Measured on the EeePC](#measured-on-the-eeepc). If the group `cr` has other members, tell the user:
   [`sshd` is then stricter](#what-sshd-accepts). If something is already shared, tell the user before going on.
3. **The Recycle Bin on screen**: it opens, shows its files, and gives no message. If XP says that it is corrupted, **click
   No** and stop. Yes empties it.
4. **ssh while something is shared**, with the second way in open. The user shares a new test folder in the home folder with
   the tab. Check that the home folder is 0710, then open a **new** ssh login with the key. The user unshares the folder: the
   home folder is 0700 again, and another new login works. If a login fails, **do not keep trying**: `sshd` would then block
   this computer for a while. Use the second way in: unshare the folder, check the home folder's mode, and read
   `sudo journalctl -u ssh`. Then tell the user.
5. **Old shares and folders that are still open.** If step 2 found shares, run `tools/share-rights.py`, and use `--fix` only
   for the shares the user chooses. `~/share test` was 770 when last checked: ask the user whether to delete it, set it to
   700, or leave it.
6. **A program that is already installed**: in Word or Excel (Office XP), save a new file in My Documents, close it, open it
   again, change it and save it. No error may appear. Run `show-rights.py` on the file and write down the result.
7. **A share on a stick** (decision 7), if one is at hand: sharing a folder on it fails with XP's error, and
   `show-rights.py` shows that its folder is unchanged. Write down the message. If the folder's rights did change, that is
   W15: add it to task 15, and do not fix it here.
8. **Task 10's steps 4 to 8, with a real laptop** as the visitor: share, make private, read, change files and unshare. Skip
   `setea` if the laptop has no `smbclient`. Use new folders made for this, not the user's own. Use `eee.sh sample` to
   measure making a folder of 500 pictures private, opening its Properties, and copying 500 small files in and out.
9. **Record it**: a LOG entry with what was measured and the undo (this takes the place of part of the earlier entry's undo,
   so link it). Replace the bench pictures with the EeePC's (skill `screenshots`). In `BUGS.md`, write for each fixed entry that
   it was checked on the EeePC, with the date.
10. **Ask whether the backups can go** (2.9 GB), once the user is happy with the result. If they go, write in the LOG that
    its undo needs them and no longer works.

The undo, in this order: `python3 session/smb_share.py --clear` (as `cr`), `sudo python3 session/samba_setup.py --undo`,
`sudo userdel lunatic-net`, `setfacl --restore ~/acl-backup.txt`, `python3 tools/eeepc/dacl-backup.py restore
~/acl-backup-dacl.txt`, and then the old Wine, checkout and prefix together. `setfacl --restore` and `dacl-backup.py restore`
also undo changes to rights that the user made after the backup: ask first.

Done when: steps 1 to 6, 8 and 9 were done, and step 10 was asked. Step 7 may be skipped, with the reason in the row.

Commit: `tools/eeepc: private folders are on the EeePC`.

### Task 17: the docs

These files are wrong or incomplete today, whatever task 10 finds. What depends on task 10 is in its step 10: leave that for
later. Find each place by its text, as line numbers move.

| # | File | Today | Change |
|---|---|---|---|
| 1 | [INSTALL.md](../INSTALL.md), what `setup.sh` does | visitors "act as you" | They act as `lunatic-net`, a system account made for them, with no login and no home folder. It gets only what others may read or change, so what is private to you stays closed |
| 2 | [docs/architecture.md](../docs/architecture.md), Sharing folders, **The set-up** | "every visitor as the user" | every visitor as `lunatic-net`, and the script makes that account if it is missing |
| 3 | docs/architecture.md, Sharing folders, **Limits** | nothing on sticks and discs (decision 7) | A folder on a stick or disc cannot be shared if udisks2 mounted it below `/media/USER`: that folder belongs to root, and visitors cannot pass through it. What to do: copy the folder into My Documents and share the copy. Do not change the sentence on "Make this folder private" yet |
| 4 | docs/architecture.md, a new section before Accounts | missing, although task 9 asked for it | **Access lists and Linux permissions (Wine 0120, 0185 to 0188)**. See below |
| 5 | `docs/patches.md`, row 0185; the comment at the head of `tests/home-rights.c` | `sshd` takes no keys from a home folder its group may write to | it takes none if others may write to the home folder, or if its group may and has other members ([measured](#what-sshd-accepts)). **Leave the same sentence in the Wine patches 0185 and 0187**: any change to a patch file changes the build's digest, and the EeePC would then need a new Wine. Correct it there only when the patch changes for another reason |
| 6 | `session/samba_setup.py`, the comment above `inherit owner` in `settings()` | "Visitors' files are the visitor's": wrong | a file that a visitor makes belongs to the owner of the folder it is in, so the user can change and delete it. `hide unreadable`: what visitors cannot read is not listed |
| 7 | `xp-explorer/helpers/lunaticshare.c`, the comment at its head | visitors "act as the user who shares" | they act as `lunatic-net` (`session/samba_setup.py`). Only the comment changes |
| 8 | `.claude/skills/bench/SKILL.md`, Sharing from XP (with `stage-edit.py`) | "guests act as `tester`" | every visitor acts as `lunatic-net` |
| 9 | [docs/development.md](../docs/development.md), the table of tests, after `tests/share_rights.py` | `tests/dacl_backup.py` is missing | a row for it: what `tools/eeepc/dacl-backup.py` saves and restores, in a temporary folder |
| 10 | [tools/eeepc/README.md](../tools/eeepc/README.md), the table of tools, and `.claude/skills/eeepc/SKILL.md` after the part on `share-rights.py` | `dacl-backup.py` is missing | its two commands, and why it is needed: `getfacl` does not save Wine's stored lists |
| 11 | [tools/eeepc/LOG.md](../tools/eeepc/LOG.md), Current state | no row for the package `acl` | a row: `acl`, for the backups only (`getfacl`, `setfacl`), since 2026-11-30. Use `stage-edit.py` if `git diff` shows changes by the user |
| 12 | LOG.md, "Wine 0185 and the prefix additions", **Undo** | `wine-install-old` is said to be the Wine before 0185 | add: since the deploy of the access rights on the same day, `wine-install-old` is the 0185 build, so this undo no longer works |
| 13 | LOG.md, "authorized_keys is mode 600", **Why** | `sshd` refuses key files that the group may write to | add: Debian's `sshd` accepts them if only the owner is in the group (measured on the bench on 2026-11-30), which fits that the logins worked before |
| 14 | [plans/samba.md](samba.md#open), "Access rights as a whole" | "now planned" | built and on the EeePC, with what is left in this plan. Leave the next entry ("Make this folder private") for task 10 |
| 15 | `BUGS.md` (not committed), "Sharing the home folder exposes keys..." | "not yet on the EeePC"; `sshd` takes no keys from 0775 | **fixed**, on the EeePC since 2026-11-30 (task 1). For `sshd`, write the same as in row 5. "Visitors act as the user" in its Cause becomes "visitors acted as the user then" |
| 16 | `BUGS.md`, "Writing an access list back unchanged..." | open | **fixed** (Wine 0186 and 0187, `file_acl.py` case A, checked on the bench). It is on the EeePC since 2026-11-30, but was not checked there, because that test must not run on it |
| 17 | `BUGS.md` | finding 2 is missing | a new open bug: a visitor can store `user.wine.dacl` on a file in a writable share. Task 18 sets its status |

**Row 4, the new section.** Describe only what is built. Leave out rule 2 and everything that says task 13, 14 or 16. Check each
statement against the patch or the file it describes, and stop if they differ. It has:

- what decides: the Linux permissions. The stored list (`user.wine.dacl`) is for showing, and the kernel checks nothing else
  ([rule 1](#rules)). Writing a list back unchanged changes nothing (rule 3)
- the table [Which XP name is which on Linux](#which-xp-name-is-which-on-linux), without the rows and parts for task 16
- inheritance: the default ACL that Wine writes when a list is set on a folder, and that the kernel applies to new files,
  whichever program makes them
- "Make this folder private" (0188): the folder first, then its contents; what the walk skips, and that a failure is reported
- the home folder: Wine 0185 does not let a list open it up, and a share below it makes it 0710
- limits: until task 13, a stored list is shown even after a `chmod` on Linux. Until task 14, setting a folder's list does not
  change what is already in it, so "Allow network users to change my files" may not cover existing files (finding 1).
  ext4 without `ea_inode` keeps only lists up to about 4 KB

**Row 3 also changes one error text**, as decision 7 asks, in a commit of its own. In `add()` in `session/smb_share.py`, the
message for a folder of another user becomes:

```python
raise Refused(ACCESS_DENIED, f'{folder} belongs to another user: visitors cannot pass through it to {path}. '
                             f'Share a copy in the home folder instead')
```

In `tests/smb_share.py`, `test_folder_of_another_user_refused` then also checks for `Share a copy in the home folder` in
`reply[2]`. XP shows only its own "Access denied". This text goes to the helper's result and, shortened, to its log line.

Run both tests in the bench container. The session has to be stopped for `sync`, and task 10, step 2 starts it again:

```sh
B=tools/bench/bench.sh
$B stop w4w-acl && $B sync w4w-acl
$B sh w4w-acl <<'EOF'
python3 tests/smb_share.py </dev/null; python3 tests/samba_setup.py </dev/null; echo end
EOF
```

Done when: all 17 rows and the error text are done, both tests pass and `end` was printed. This must find nothing except
text about the past (read each line it finds):

```sh
grep -rn -E "act as you\b|every visitor as the user|act as the user who shares|guests act as .tester" \
    INSTALL.md docs/architecture.md xp-explorer/helpers .claude/skills
```

Commits: `sharing: the error for a folder of another user says what to do`, then `docs: the access rights as they are built`.

### Task 18: visitors cannot set extended attributes

This closes finding 2 (W16). It was tried on 2026-11-30 in a throwaway container of the bench image, with Samba 4.22.11, the
settings of `samba_setup.py`, and a guest in a writable share:

| | `ea support = yes` (the default, used today) | `ea support = no` |
|---|---|---|
| `setea FILE wine.dacl junk` | stored as `user.wine.dacl` | `NT_STATUS_EAS_NOT_SUPPORTED`, nothing stored |
| `user.DOSATTRIB` on a new file | yes | yes |
| set the Hidden attribute and read it back | works | works |
| copy a file there and back | the same | the same |

1. In `settings()` in `session/samba_setup.py`, after the line for `wide links`, add `'    ea support = no',`. Put a comment
   above it: visitors cannot store extended attributes, and so no access list for Wine (`user.wine.dacl`). Samba keeps DOS
   attributes without this setting. Mention the setting in the docstring too.
2. In `tests/samba_setup.py`, `test_sections`, add `'ea support = no'` to the lines it checks.
3. Run both tests with the commands at the end of [task 17](#task-17-the-docs).
4. `BUGS.md` (not committed): the entry from task 17, row 17 becomes **fixed, not yet on the EeePC**.
   `docs/architecture.md`, **The set-up**: add that visitors cannot set extended attributes.

Done when: both tests pass and `end` was printed. Task 10 checks the setting with a share made by the tab, and task 12, step 1
puts it on the EeePC.

Commit: `samba: visitors cannot set extended attributes`.

### Task 19: Office XP and Visual Studio 6 on the bench

[Risks](#risks) asks for this: big old installers set access lists, and those now change Linux permissions. **Neither program
is on this machine. Ask the user for both of these:**

- permission to copy `en_office_xp_professional_cd_x10-29102.iso` and the folder `Visual Studio 6.0 Professional` from
  `~/Images` on the EeePC into `.local/media/` here (not in Git). The EeePC is only read, but the copy keeps it busy
- how to enter the product keys. **Never put a key into a file, a command, a log, a commit or a picture**, and never look for
  one yourself. If a setup needs a key, stop there and let the user type it

If the user says no to one program, do the other. If they say no to both, set the row to "not done", give the reason, and go
on to task 12.

1. Use a new container, so that `w4w-acl` stays as it is: `$B up w4w-programs && $B start w4w-programs`.
2. Copy the media in (`docker cp`), make it readable for `tester`, and unpack the ISO in the container with `7z x`. Save the
   list of files that their owner cannot read or write, to compare with later:

   ```sh
   $B sh w4w-programs <<'EOF'
   find "$P/drive_c" -user tester ! -type l ! -perm -u+rw | sort > /tmp/closed-before.txt
   wc -l < /tmp/closed-before.txt; echo end
   EOF
   ```

3. For each program, the driver runs its setup from `Z:\` with the default choices. It takes a picture of every message and of
   the last page. Then:
   - Office: in Word and in Excel, save a file in My Documents, close it, open it again, change it and save it
   - Visual Studio 6: make a new Win32 console project ("Hello, World"), build it and run it
4. Make the list again as `/tmp/closed-after.txt` and compare the two with `diff`. Run `show-rights.py` on the saved files.
   Search `~/supervisor.log` and `~/.local/state/win4wine/*.log` for `TreeSetNamedSecurityInfo` and
   `TreeResetNamedSecurityInfo`, which now return errors where they used to report success.

Expected: both setups finish without an error, the programs work, and `diff` finds nothing new. **Anything else: stop and
report it** with the picture and the log lines. Do not change Wine, and do not call the access rights the cause until it has
been shown: the cause may be something else that Wine does not do.

The container's umask of 0000 makes new files more open than on the EeePC, so this does not show everything. Task 12, step 6
checks Office on the EeePC.

Done when: the results are written below, for each program that was tried. Then ask the user whether the container and
`.local/media/` can be deleted.

Commit: `plans: Office XP and Visual Studio 6 with the access rights, on the bench`.

#### Results of task 19

2026-11-30, container `w4w-programs` (new, the bench image). The user said yes to copying the media from the EeePC.

- **Media**: `.local/media/` (git-ignored) has the Office XP ISO (331,366,400 bytes; its SHA-256 matches the EeePC's) and the
  folder `Visual Studio 6.0 Professional` (1.5 GB on the EeePC). In the container, `~/media/` has them, owned by `tester`.
- **Office XP**: unpacked with `7z x` to `~/media/office`. `SETUP.EXE` was started from Start, Run, with `Z:\home\tester\media\office\SETUP.EXE`.
  It stopped at **"User information"**: user name, initials, organization and the **product key** are empty. The plan says a
  setup that asks for a key stops there, and the user types it. Nothing was typed or filled in. Picture: `t10/office1.png` in the
  scratchpad. Office's own Setup is therefore not done: nothing installed.
- **Office XP, with the key** (the user gave it in the chat and asked for it to be typed, 2026-11-30): the name `LunaticOS`
  was typed (the user gave no name; this is a placeholder), and the key was typed into the five boxes, once with dashes and
  once without, after the boxes were cleared. Each time Next gave **"You have not entered a valid Product Key"**. The
  setup stays on that page. Not known: whether the key is wrong, or the boxes did not take it. A picture of the boxes would
  show the key, so none was taken. The user should check the key against the sticker, or type it on the EeePC.
- **Visual Studio 6**: disc 1 unpacked to `~/media/vs6-disc1`, and its setup started from Run. Welcome, licence (accepted),
  and then **Product Number and User ID**: the user's ID (typed in the two boxes, the name `LunaticOS`) was **accepted**: Next went on. Then **Microsoft Virtual Machine for Java**, with "Update Microsoft Virtual Machine for Java"
  checked by default. That update says the system will **reboot** and then continue. Not pressed: a reboot inside the
  session is not part of the plan. Stopped here.
- The keys are not in any file, commit or picture of this repository.
- **Not yet done**: the closed-files list after setup (`/tmp/closed-before.txt` is empty, which is the baseline of this new prefix).

Next, with the user: type the Office key into the setup (on the EeePC, or in the bench by the user), or skip Office on the bench
and leave it to task 12, step 6. The same for Visual Studio 6.


#### Results of tasks 13 and 14

2026-11-30, bench `w4w-acl`, Wine as of `8c01cfb`.

- **Before**: C26, C27 and the new C29 to C32 failed; C33 passed (it checks that nothing happens).
- **A flaw found by C32**: once a folder was closed again, a file closed with `chmod 600` had just what the folder passed
  on, so sharing again opened it. 0190 now gives such a file its own list, protected.
- **After**: `file_acl.py --task 14` 0 failures (34 cases), `netshare` (25), `inherit-source` (12), `home-rights` (4),
  `smb_share.py` (24) and `samba_setup.py` (12) pass, the Recycle Bin probe ends with 0 on C: and H:, home 0700.
- **With the tab** (Private made private first; share and "Allow network users to change my files" in one OK): Holiday
  Photos 0777, the pictures 0666, Private 0700, diary.txt 0600. The visitor **overwrote `beach.bmp`**, and listing Private
  was refused. Unticking "Allow": Holiday Photos 0755, pictures 0644, the overwrite refused, reading allowed. Unsharing:
  everything 0700 and 0600, home 0700, no share.
- **Time**, 5000 files in 50 folders, `acl-walk-time.py`: allow 1.1 s, write back unchanged under 0.1 s, take back 0.7 s.
- Explorer left `Thumbs.db:encryptable` in the picture folder (a known bug, not from this change).

### After the event

**Task 13: rule 2** (built 2026-11-30 as patch 0189, before the event). Two differences from the text below: an entry that
only lets someone pass (the visitors', on folders above a share) does not make a stored list stale, and the list a folder
passes on may itself be made from its mode, so that files in an ordinary folder count as inheriting. In the server (a new patch after 0188, or into 0187 if it is still the last server patch): a stored
list is shown only if it still fits. Marked lists (0x80000000): the access ACL that 6.2 makes from the list equals the
current one. Lists without the mark: the old `sd_to_mode` (keep it as `old_sd_to_mode`) gives the mode's `0777` bits. A list
that does not fit is not shown, and the list made from the mode is. Without a stored list that fits: take the folder above
(`fd->unix_name` up to its last `/`; folders: `openat(fd, "..")`), its list if it fits (going up at most 32 folders, stopping
at another user's folder or another file system), and work out what it passes on (as task 7 does). If that gives exactly
the current rights, show it, with `INHERITED_ACE` and not protected. Done when: `file_acl.py --task 13` passes, and task 4's
Recycle Bin still opens without a message.

**Task 14: the walk for `SetNamedSecurityInfoW`** (built 2026-11-30 as patch 0190, before the event; XP session only, and
a closed file that would start to look inherited gets its own list, protected). When a folder's inheritable entries change, pass them on to what is
already inside, as Windows does: task 8's walk with `keep_explicit` TRUE, skipping folders whose list is protected. Rule 4
applies. This is also what finding 1 needs: without it, "Allow network users to change my files" does not cover files that
are already there ([decision 8](#decisions)). **Time it on the EeePC before turning it on**, with a tree of 5000 files: a
program that changes the rights of `C:\` or the home folder would start a long walk.

**Task 15: a refused share must not open the folder** (W15): trace the tab after a refused `NetShareAdd` (for example an
invalid name) to find out whether what `NetShareAdd` returns can stop it. Keep 0185 whatever the result: it also covers other
programs.

**Task 16: rights for named accounts** (optional; only when the user asks). Named POSIX ACL entries for other accounts and for
`users`, deny entries that can be expressed, and other accounts' files shown under their names (W13, with names from the
account provider, patch 0181). Nothing in the Sharing tab needs it. It is useful once accounts have desktops, or for the
[Security tab](#later). The mask is the greatest of the group's and the named entries' rights, so `ls -l` shows it in place of
the group's rights, with a `+`.

## Measured on the EeePC

**Changed since these checks** (2026-11-30, from the [LOG](../tools/eeepc/LOG.md)): Wine 0120 and 0185 to 0188, the
checkout `490c2fc` (as deployed), `force user = lunatic-net`, `veto files = /.*/`, and `authorized_keys` at mode 600. Task 12,
step 2 checks the machine again: write its results here, with the date.

Before task 1, read-only, 2026-11-30 (no change made; checkout at `5447fc5`, which is before 0185 and the Samba settings of
this plan):

- Home: ext4 (`/dev/sda3`, `rw,noatime`, ACLs on by default). `~` is **700 cr**, `/home` 755 root. Session umask 0002.
  The home folder is not group- or other-writable, so `chmod go-w ~` is not needed.
- Shares: `net usershare info --long` is empty. Nothing is shared now.
- Samba: `force user = cr` (not yet `lunatic-net`), **no `veto files`** (dot files are visible to visitors once something
  is shared). Samba's pid directory is missing when `testparm` runs as cr (a warning only).
- Folders with a stored list (`user.wine.dacl`) in the home folder: `~/share test` (770, a leftover test folder, with a
  464-byte list), `~/RECYCLER` (775), `~/RECYCLER/S-1-5-21-0-0-0-1000` (770, 172 bytes), and the prefix's own folders
  (`drive_c/RECYCLER/...`, `Templates/Normal.dot`, `Users/Public/DRM`, Adobe's). The Recycle Bin's list is the one task 4 needs.
- `~/.ssh/authorized_keys` is **664** (`.ssh` is 700). A key login worked all the same.
  [What sshd accepts](#what-sshd-accepts) explains that if only `cr` is in the group `cr`, which was not checked (task 12,
  step 2).
- `/media/cr` is **750 root**, with an access ACL that gives user cr `r-x` (`USER 1000 5`) and mask 5. Decision 7 applies.
- `~/.local/state/win4wine/shares.log` has only a start line. `ea_inode` is **not** on the root file system (`sudo dumpe2fs -h /dev/sda3`, with the user's OK): the
  probe in `setup.sh` refuses an 8 KB attribute there, so long lists cannot be kept (C17). Recommended in INSTALL.md.
- Wine: `.local/wine-install` is from 2026-11-24, before 0185; it needs `--deploy` from a 0185 build (step 2).

## In short

This section, and those after it up to [Design](#design), describe the state **before tasks 1 to 9**, and "today" there means
that state. What is true now is in [Where things stand](#where-things-stand).

- **Linux permissions are what counts.** Wine keeps XP's access list in the attribute `user.wine.dacl` (patch 0120), but only
  to show it. Nothing checks it when a file is opened. Only the mode Wine makes from the list protects anything.
- **That mode is wrong in three ways**: it gives the owner's rights to the group too (private would be 770, not 700), it
  ignores "do not inherit", and it adds the parent folder's rights on every write.
- **Samba makes "private" impossible.** Every visitor acts as the user (`force user`), so a 0700 folder keeps nobody out.
  This needs an account of its own for visitors.
- **The design** needs no new daemon, no Samba module and no NT access lists that Linux ignores. It uses the mode bits, POSIX
  default ACLs for inheritance, and a visitor account that may only pass through the folders above a share. Its Samba and
  kernel parts [worked on the bench](#the-samba-design-tried).

## Do first: two problems that are there today

Both are fixed, and the fixes are **on the EeePC** since 2026-11-30: the first with task 1, the second with task 12's deploy.
The second was checked only on the bench, because its test must not run on the EeePC.

1. **Sharing My Documents gives away `~/.ssh`** (fixed 2026-11-30; this is what happened before). My Documents is the home
   folder (`H:\`). Visitors act as the user, and no password is needed. On the bench, `smbclient -N` read a 0600 key in a
   0700 `.ssh` through a share of the folder above. `.gnupg`, browser profiles, keyrings and `.local` (with the prefix) are
   exposed the same way. "Allow network users to change my files" also lets visitors write there, for example to
   `.ssh/authorized_keys`.
   The fix is on the EeePC. `smb_share.py` refuses the home folder
   and the folders above it, by any name, and Samba hides dot files (`veto files = /.*/`). A share of the home folder made
   before is not removed: `shares.log` names it at each logon. Until it is removed, files that are not dot files stay exposed.

   **Refusing the share was not enough.** After its error message is closed, the tab still gives Everyone rights on the
   folder. The home folder went from 0700 to **0775**, and depending on the group, `sshd` may then take no keys
   ([what it accepts](#what-sshd-accepts)). Wine 0185 refuses any list that would open the home folder up
   (`tests/home-rights.c`). Without it, even a refused try could end ssh access to the EeePC, so **Wine 0185 and the new
   `smb_share.py` went there together**. If the home folder is already open, 0185 does not close it: check its mode.
2. **Writing a list back unchanged opens files up.** `GetNamedSecurityInfo` followed by `SetNamedSecurityInfo`, as installers
   and backup programs do, turned a 0600 file in a 0755 folder into **0775**. In a 0700 folder it became 0770. The home folder
   is 0700, which hides this from other accounts today, but not from anything shared. Fixed by tasks 5 to 7
   (`file_acl.py`, case A).

## The Sharing tab's promises

The wording comes from the resources of XP's `ntshrui.dll` (`tools/bench/pe_resources.py`, dialog 1025). "Windows" is what XP
does on NTFS, from knowledge of XP, not measured on one. "Today" was measured on the bench, unless marked *read* (from code).

| The tab says | Windows | Wine today | Samba today | Linux today | Planned |
|---|---|---|---|---|---|
| "To make this folder **and its subfolders** private so that **only you** have access" | user and SYSTEM only, not inherited from above, set on everything inside | `TreeResetNamedSecurityInfoW` is a stub that reports success. Nothing changes and the box clears itself | a 0700 folder in a share can be listed and read | mode unchanged | 0700 and 0600 for everything inside, and a default ACL for what comes later (tasks 6, 8) |
| *(the same box, for new files)* | they inherit the private list | no inheritance: new folders get 0777 and files 0666, less the umask | `create mask` 0744, `directory mask` 0755 | the umask decides | the kernel applies the default ACL, for Wine, Linux programs and Samba alike |
| "The options on this tab are disabled because this folder is in **another folder** that is private" | from the inherited entries | a new subfolder has no inherited entries, so the tab would offer to share it | | a 0700 folder above already blocks other accounts | for folders inside at the time: task 8. For later ones: [rule 2](#rules), task 13 |
| "Making this folder private will prevent **all of its subfolders** from being shared on the network" | yes | not reached | a usershare does not look at the folders above it | | `smb_share.py` refuses, and existing shares inside stop working: visitors can no longer pass through (task 9) |
| "You do not currently have a **password**..." | offers to set one | not seen | | every account has a password (samba.md, decision 9) | check that it does not appear (task 10) |
| "To share this folder with **both network users and other users of this computer**" | Everyone gets rights on the folder and, inherited, on its contents | the **folder only** goes 755 → 775. Files and subfolders are unchanged | `Everyone:R`, but visitors act as the user, so modes do not matter | a 0700 home keeps other accounts out (XP lets them pass through, Linux does not) | Everyone = `other`, on the folder (the contents with task 14). Visitors may pass through the folders above; other local accounts may not, until they have desktops ([decision 5](#decisions)) |
| "Allow **network users** to change my files" | Everyone gets Change | 775 → 777, folder only. Entries are added again at each Apply: 220, 328, then 436 bytes | `Everyone:F`. Visitors' files belong to the user (744) | | 777 and 666, with a default ACL. Visitors' files still belong to the user (`inherit owner`) |
| *(unticking "Share this folder")* | Everyone's entry goes | 777 → **775**, not back to 755. Everyone stays, inherited from the parent | the share is removed, and Samba stops with the last one | stays open to other accounts | only what is inherited is left. The entries that let visitors pass through go |
| "To share this folder with other users of this computer only, drag it to the **Shared Documents** folder" | a folder all accounts can use | not checked; expected to be in the user's prefix | not shared | the prefix is in a 0700 home: no other account would get in | not part of this plan ([later](#later)) |

What the tab calls (`+advapi`, `+ntdll`):

| Action | Call |
|---|---|
| share, change, unshare | `SetNamedSecurityInfoW`, flags `0x20000004`: DACL, **unprotected** |
| make private | `TreeResetNamedSecurityInfoW`, flags `0x80000004`: DACL, **protected**; `KeepExplicit` 0, no progress function, `ProgressInvokeNever` |
| read the state | `GetNamedSecurityInfoW`, then `GetEffectiveRightsFromAclW` five times: for the user, Everyone, Administrators, Power Users and Users (patches 0178 and 0184) |

So the tab uses few functions, and `TreeResetNamedSecurityInfoW` needs only the case above. What unticking "private" calls can
only be traced once the box stays ticked (task 10).

## What was found

Measured with patches 0120 and 0184 on. The container's umask was 0000 except where 022 is given, and no real session has
0000: the modes of *new* files depend on it. Changes made through access lists do not.

### Wine

| # | What happens | Cause | Fixed by |
|---|---|---|---|
| W1 | Making a folder private does nothing, and reports success | `TreeResetNamedSecurityInfoW` is a stub, as is `TreeSetNamedSecurityInfoW` | task 8 |
| W2 | A list of only SYSTEM and the user, set as protected, still takes the parent's entries: mode 775 in a 755 folder, 770 in a 700 one | `SetSecurityInfo` uses the object's old control flags and never reads `PROTECTED_` or `UNPROTECTED_DACL_SECURITY_INFORMATION`. It never sets `SE_DACL_PROTECTED` on the new list either (*read*) | tasks 6, 7 |
| W3 | Writing a list back unchanged opens it up: 600, 640, 644 → 775 in a 755 folder | W2, W5 and W6 together, and parent folders' inheritance flags are kept on files | tasks 6, 7 |
| W4 | Every write adds the parent's entries again (4 → 24 entries after 5 writes). Above 4092 bytes the list is stored but not read back; the next read uses the mode's list instead | `combine_dacls` keeps the old inherited entries. `get_stored_dacl_sd` has a 4096-byte buffer. (The bench stores long lists because Docker's storage here is btrfs; ext4 without `ea_inode` refuses values over about 4 KB) | tasks 5, 7 |
| W5 | Read access for Users, Authenticated Users, Guests or another account leaves the mode at 770; other accounts get nothing. The owner's own rights also go to the group | *read*: `sd_to_mode` gives "user + group" for any SID in the caller's token, which includes the user, Administrators and Users. Other SIDs are ignored | task 6 (task 16 for the accounts) |
| W6 | Files become executable | "Full control" includes `FILE_EXECUTE`, which becomes `x` | task 6 |
| W7 | Modes 700, 750 and 770 all give the same list, so the group's rights are never shown and are lost on writing | `mode_to_sd` leaves out the group | task 6 |
| W8 | A deny entry for one other account has no effect (777) | *read*: only entries for the owner, SIDs in the token and Everyone are used | task 6 for Unix SIDs, task 16 |
| W9 | After `chmod 700` on Linux, Wine still shows the old list that gives Everyone full control | a stored list always wins over the mode | task 13 |
| W10 | A list that takes write access away from its owner (550, 0) is not stored. No error is reported | `fchmod` runs first, and Linux then refuses to write `user.*` attributes (EACCES). An older stored list would stay | task 6 |
| W11 | New files and folders inherit nothing | Wine makes them from the umask, or from the caller's own list | task 6 (default ACLs) |
| W12 | Writing any list changes a folder's POSIX ACL as well | `fchmod` sets the ACL's **mask**, not the group. 700 switches off every named entry, 770 widens them | task 6 |
| W13 | Other Linux users' files belong to "Anonymous", not to the accounts XP's User Accounts shows | *read*: `security_unix_uid_to_sid` knows only the current user | task 16 |
| W14 | Wine never checks access lists on opening. A file with a stored list that denies access, but mode 644, would open | *read*: `create_file` makes the file object without a list, and `check_object_access` then allows everything. The kernel alone decides | stays so |
| W15 | When a share is refused, the folder is opened up all the same | `ntshrui` sets the folder's rights after `NetShareAdd` fails. Wine 0185 stops it for the home folder only. Other folders, for example after an invalid share name, still need a fix | task 15 |
| W16 | A stored list is used without checking its entries. Anyone who may write the file may write the list: Linux programs, and visitors in a writable share. Samba stores a client's extended attribute `wine.dacl` as `user.wine.dacl` (`ea support` is on by default). **Seen with a client** on 2026-11-30: a guest stored one with `smbclient`'s `setea` | *read*: `get_stored_dacl_sd` (0120) compares only the total length, and does not check the entries as `sd_is_valid` in `server/token.c` does | task 5 (broken lists), task 18 (visitors) |
| W17 | A change to the group bits or to the POSIX ACL on Linux goes unnoticed while a handle to the file is open | *read*: `file_get_sd` and `dir_get_sd` keep the list they made while the owner's and others' bits and the owner stay the same | task 6 |
| W18 | A list's generic rights are stored as given. The tab writes `GENERIC_ALL` to make a folder private, reads it back and shows the box **unticked** (found with task 10, 2026-11-30) | NTFS maps generic rights to file rights when it stores a list; Wine did not. `ntshrui` asks `GetEffectiveRightsFromAclW` for the user first, and stops there when the answer is not the file rights (+advapi trace) | 0187 |

W14 is how Wine works, and should stay that way. Checks in Wine would not apply to Linux programs or Samba, so they would only
look like protection. The plan puts the rights where the kernel checks them.

W16 already reaches every program that reads a list, Explorer's Sharing tab included. With rule 2, wineserver itself reads
stored lists, and a bad one could end it, and with it the session.

### Linux

- The bench's file system (overlay) has POSIX access and default ACLs. ext4 and tmpfs have them too.
- **Default ACLs are Linux's inheritance, and the umask does not weaken them.** With `u::rwx,g::---,o::---` on a folder and
  umask 022, new files were 0600 and new folders 0700. A folder that **Wine** made there was 0700 too.
- They apply only to new entries. Existing contents need a walk through the tree. `mv` keeps a file's own rights, while `cp`
  (without `-p`) takes the new folder's. As we remember XP, Explorer gives moved files the new folder's rights when Simple File
  Sharing is on: task 10 checks that.
- **Linux has no "bypass traverse checking"**, which lets every Windows user pass through folders they cannot read. A visitor
  needs `x` on every folder above a share, and the home folder is 0700.
- POSIX ACLs have only `r`, `w` and `x`, and no deny entries. Linux's finer NFSv4 rights are not available on ext4.
- A visitor with `w` on a folder may rename an entry in it in place, and delete it once it is empty. Moving a folder into
  another folder also needs `w` on the folder itself.

| XP right | Linux | Lost |
|---|---|---|
| Read, List Folder Contents, Read & Execute | `r`, plus `x` on folders | the differences between them |
| Write, Modify, Full Control | also `w` | deleting: on Linux that depends on `w` on the **folder**, not on the file |
| Change Permissions, Take Ownership | none: the owner and root only | giving them to anyone else |
| Deny | taken off what is allowed, where that can be expressed | denying one member of an allowed group |
| Auditing | none | all of it |

### Samba

- `force user = cr` makes every visitor the owner of everything. Private folders cannot work with it, whatever Wine does.
- A usershare holds only a path, a comment, a list of who may use the share (`usershare_acl`) and `guest_ok`. Other settings
  apply to all shares, from `[global]`. That is enough here.
- Who may use the share and the folder's Linux permissions are two checks, and **both** must allow access, as with XP's share
  and NTFS permissions.
- **`vfs_acl_xattr`** (Samba's full NT access lists) does not help. Samba would check lists that neither Wine nor Linux
  programs check, kept in its own format and, by default, in an attribute only root can write. With `force user` the visitor
  would still be the owner.

### The Samba design, tried

Samba 4.22 (Debian 13) and `smbclient -N` on the bench, all with `map to guest = bad user`. The home folder and the folder
above the shares were 0700. Each share had guest access; one was read-only, one writable:

| | **Today**: `force user` = the user | **A**: own account, named ACL entry on everything shared | **B**: own account, Everyone = `other`, named entry only on the folders above |
|---|---|---|---|
| read a file | yes | yes | yes |
| write to the read-only share | refused | refused | refused |
| 0700 folder in the share: list, read | **yes, yes** | refused, refused | refused, refused |
| shown in the share's listing | **yes** | not with `hide unreadable` | no |
| `.ssh` key, in a share of the folder above | **yes** | not tried | refused (also hidden by `veto files`) |
| writable share: create, overwrite, delete, change the user's file | yes | yes | yes |
| who owns visitors' files | user, 744 | visitor account, 740: **the user could not write them**. With `inherit owner` and wider masks: user, 660 | user, 666, with the same settings |
| another Linux account (`anna`) reads the shared file locally | refused (0700 above) | refused | refused |

**B is the one to build** (task 9). Everyone = `other` is the simplest mapping, `ls -l` shows it, and shared files carry no
named entries. A would need a named entry on every file, and each `chmod` could switch it off (W12). These settings were used
in B:

```ini
force user = lunatic-net
inherit owner = unix only
create mask = 0666
directory mask = 0777
hide unreadable = yes
veto files = /.*/
```

Not tested: usershares (the shares were in `smb.conf`), visitors with a password, Windows as the visitor, and `smbd` with
both a private folder and its default ACL. Task 10 tests the first and the last.

## Design

### Rules

1. **Linux permissions decide; the stored list is for showing.** When Wine sets a list, it works out the Linux permissions
   from it, sets them, and stores the list.
2. **A stored list is shown only if it still gives the permissions the file has now** (task 13). Otherwise someone changed
   them on Linux, and Wine makes the list from the Linux permissions. Nothing else has to be kept in step, and no hash is
   needed. The same goes for inheritance: if an object has no valid stored list, Wine works out what it would inherit from its
   parent's valid list. If that gives exactly its present permissions, Wine shows it, marked as inherited. So Linux-made
   subfolders of a private folder show the box ticked and greyed. This happens only when a list is asked for, never on
   opening a file. A stored list is used only after its entries are checked (W16), and it is checked again whenever the
   mode, the owner or the POSIX ACL has changed (W17).
3. **Writing a list back unchanged changes nothing**: not the mode, the POSIX ACL or the list's length.
4. **Opening up is careful, closing is complete.** Setting a private list covers everything inside, dot files included. Giving
   *more* rights skips anything whose name starts with a dot. Both skip other users' files and other file systems, never follow
   a symlink below the chosen folder, and report what they could not change. Files with several hard links are never opened up.
5. **Report failure, never success, when rights could not be set.** A stub that reports success is worse than an error. If a
   tree was only partly changed, the tab must get an error.

### Which XP name is which on Linux

| In XP's list | On Linux | Why |
|---|---|---|
| the owner | `user::`, **no longer the group** | fixes 770 for private folders |
| Everyone | `other::`, and as much for the owner and the group | visitors and other local accounts; the owner and the group are checked before `other` on Linux |
| the file's Linux group | `S-1-22-2-<gid>`, as Samba names it, shown only when its rights differ from Everyone's | nothing is lost on writing back (W7). A list without it, such as a private one, takes the group's extra rights away |
| SYSTEM | nothing | root always gets in |
| Administrators | kept in the list, no Linux rights | members of `sudo` can become root. Giving the group `sudo` access would end "only you" on folders that XP calls private only because Administrators is *missing* from them |
| Users, Power Users, Authenticated Users, INTERACTIVE | task 16: the group `users` (named entry) | the mapping of samba.md's decision 8. Only for lists that name them |
| another account, `S-1-5-21-0-0-0-<uid>` (uid from 1000) | task 16: `user:<uid>` (named entry) | the SIDs of samba.md's decision 6 |
| other Linux users and groups | `S-1-22-1-<uid>` and `S-1-22-2-<gid>`, shown and kept, but **inheritable only if the default ACL has them** ([inheritance](#what-inheritance-becomes)) | this is how the `lunatic-net` entry on the folders above a share survives a write |
| CREATOR OWNER | `user::` in the default ACL | it is for new entries only |
| Deny | see [the table of rights](#linux). If Linux cannot express it, the result must allow **less**, never more | |

**Execute**: folders get `x` with `r`. On files, a list never adds `x`: the file keeps the `x` it has, for classes that may
read it. The setuid, setgid and sticky bits stay as they are, as now.

A folder whose group has fewer rights than others (such as 0705) cannot be written as an XP list without a deny entry. Its
list gives the group as much as Everyone. Rule 3 keeps it unchanged on writing back; only a changed list widens it.

### What inheritance becomes

| XP | Linux |
|---|---|
| inheritable entries of a folder | its **default ACL**, written whenever a list is set on a folder (rule 3 excepted). A normal 755 folder never gets a list, so it gets none and keeps following the umask |
| the inheritable entries of a list made from the mode | without a default ACL: the owner, the group, Everyone and Administrators (0184), as now. **Never** a named entry of the access ACL: today `mode_to_sd` makes every entry of a folder's list inheritable, so the `lunatic-net` entry on the home folder would reach every folder unshared in it, and the walk would spread it further (W12). A folder with a default ACL and no stored list is shown as without one until task 13 |
| new file or folder | done by the kernel, whoever makes it |
| inheriting into what is already there | a walk through the tree, in advapi32, as Windows does it (task 8 for private, task 14 for the rest) |
| protected | `SE_DACL_PROTECTED` in the stored list, and the parent's entries are not added |
| a list made from the mode | reported as **protected**: a Linux mode does not follow its parent. Then a caller that does not ask for inheritance gets back exactly what it wrote (rule 3). The tab asks for it when sharing (`0x20000004`). `ntshrui` decides "private" by the rights it reads, not by the flag (BUGS.md, the folder that could not be shared again) |

### What the three states look like

For a folder `Holiday` in a 0700 home:

| State | Folders | Files | Default ACL | Folders above | Share |
|---|---|---|---|---|---|
| as made, umask 022 | 755 | 644 | none | 0700 | none |
| private | 700 | 600 | `u::rwx,g::---,o::---` | 0700 | refused |
| shared | 755 | 644 | `u::rwx,g::r-x,o::r-x` | `user:lunatic-net:--x`, shown as **0710** | `Everyone:R` |
| shared, with changes | 777 | 666 | `u::rwx,g::rwx,o::rwx` | the same | `Everyone:F` |
| unshared | what is inherited. In a 0700 home: 700 | 600 | `u::rwx,g::---,o::---` | 0700 again, after the last share below it | none |

Unshared and private look the same to Linux. XP tells them apart by the Administrators entry in the stored list (patch 0184),
which is one reason to keep storing lists. Files that were executable keep their `x`.

### How `smb_share.py` tells a private folder

**Never by the mode alone.** A 0700 folder may be private, or only unshared in a 0700 home, and
[Linux cannot tell them apart](#what-the-three-states-look-like). A folder that is shared again is also still 0700 when the tab
calls `NetShareAdd`, because the tab sets the rights afterwards (W15). So a folder is private when both hold:

- its mode gives the group and others nothing (`st_mode & 0o077 == 0`). This is rule 2 in small, which `smb_share.py` needs
  even before Wine has it
- its stored list exists, and gives no rights to Everyone, Administrators, Power Users or Users: no allow entry for those SIDs
  without `INHERIT_ONLY_ACE` and with a mask other than 0. These are the SIDs `ntshrui` asks about besides the user (BUGS.md,
  the folder that could not be shared again)

With that test, `smb_share.py` (task 9):

- adds `--x` only on folders above a share that are not private, and refuses the share if one of them is
- at logon (`--start`), puts back no entry on a folder that has become private since. It drops that entry from its file and
  names the shares below the folder in `shares.log`, as it does for a share of the home folder

Making a folder private removes the entries on it, because its new access ACL has no named entries. Visitors then cannot reach
the shares below it, as the tab says. Without the test, the logon run would open the way to them again.

`smb_share.py` runs as the user, and may change ACLs on the user's own folders. If the visitor cannot pass through another
user's folder above the share, it refuses the share with an error, rather than making one nobody can open.

**The mask on the home folder must be exactly `--x` (0710).** With the trial's 0770 mask, the group could write to the home
folder. Whether `sshd` still accepts keys then depends on who is in the group (see below), and ssh access to the EeePC must not
depend on that. The code works out the mask from the entries and never writes a fixed one, and the tests check for 0710.

### What sshd accepts

Measured on 2026-11-30 in throwaway containers of the bench image: Debian 13, `openssh-server` 1:10.0p1-7+deb13u4,
`StrictModes yes`, and a key login as `tester`, whose own group is `tester`.

| Home folder | Only `tester` in the group | Another member too |
|---|---|---|
| 0700 | accepted | accepted |
| **0710, with the entry for `lunatic-net`** | **accepted** | **accepted** |
| 0770 | accepted, with or without the entry | **refused** (tried with the entry) |
| 0775 | accepted (tried without the entry) | not tried |
| 0777 | **refused**, with or without the entry | **refused** (tried without the entry) |
| 0702 | **refused** (tried without the entry) | not tried |
| 0700, with `authorized_keys` at 0664 | accepted | not tried |

- As we know Debian's `sshd`, Debian changed it to let the group write if only the owner is in that group, and the results
  fit this. The log of a refused login says `bad ownership or modes for directory`.
- **To check that `sshd` is strict, use 0777, not 0770.** A check that cannot fail proves nothing.
- **After several refused logins, `sshd` drops all connections from that address for a while** (`PerSourcePenalties`, on by
  default). Four refused logins were enough for correct logins to fail too, and the log says `penalty: failed
  authentication`. It looks as if ssh access is gone. On the bench, turn it off (task 10, step 3). On the EeePC, do not keep
  trying.

### The Recycle Bin and the mark

**The Recycle Bin's list must stay valid.** Its folders have a stored list for the user, SYSTEM and Administrators, and the
old rules gave them 0770. The new rules give 0700, so rule 2 would reject the list. XP would then say that the Recycle Bin is
corrupted and **offer to empty it**. A bit in the stored control flags, 0x80000000, marks lists written under the new rules.
For lists without it, rule 2 uses the old rules.

- The mark fits: 0120 stores the control flags in 4 bytes, and Windows' control field has 16 bits. The server's own field
  has 32 bits, so task 5 keeps the mark out of it; an older Wine leaves it in there, and ntdll's 16-bit field drops it before
  any program sees it.
- **The mark is written from task 5 on**, although only rule 2 (task 13) reads it. A private folder written between them
  and judged by the old rules would give 0770, not its 0700: rule 2 would reject its list, and the folder would stop showing
  as private.
- Until task 13, a stored list always wins, so the bin's list stays valid whatever the new rules make of it. Tasks 4 and 6
  check that anyway.

## Decisions

**1 to 7 are taken** (2026-11-30, by the user) and built. 4, 5 and 7 are yes, as recommended. 7 must also be documented: the
refusal, and what to do instead. Task 9 did not do that, so task 17 does. **8** was taken after task 10, step 6.

1. **Visitors act as their own account, `lunatic-net`, not as the user** (replaces samba.md's decision 3 and the `force user`
   of 12). Without it, "private" cannot hold on the network. Visitors with a password and guests are still
   treated alike, as with XP's Simple File Sharing. Debian's `nobody` stays Samba's guest account, for the reason given in
   decision 12.
2. **Passing through the home folder**: `lunatic-net` gets `--x` on it while something below is shared. It
   cannot list the home folder, but it can open anything inside that `other` may read if it knows the path. Only Samba runs as
   this account, and Samba stays inside the shares (`wide links = no`). The alternative is shares only outside the home folder,
   which would mean moving files before sharing them.
3. **The home folder cannot be shared**, nor can a folder above it, whichever option
   [xdg-folders.md](xdg-folders.md#open-what-my-documents-is) takes. With its option B or C, My Documents becomes
   `~/Documents` and could be shared normally.
4. **Administrators get no Linux rights from a list** (before task 6). *Recommended*, for the reasons in
   [the table of names](#which-xp-name-is-which-on-linux).
5. **Other local accounts may not pass through the home folder** (before task 9), although the tab says "other users of this
   computer". *Recommended* while new accounts are for sharing only (samba.md's decision 12). Once they have desktops,
   `group:users:--x` is the same step as for visitors.
6. **Samba hides dot files from visitors.** Visitors then cannot delete a folder that has dot files in it.
   Windows files such as `desktop.ini` and `Thumbs.db` are still visible.
7. **Shares on sticks and discs** (before task 9). udisks2 mounts them under `/media/cr`, which is expected to be root's,
   with an ACL entry for the user only (task 1 checks it). `lunatic-net` could not pass through it, and `smb_share.py`
   cannot add an entry to a folder of root's, so after task 9 such shares are refused, where today they work. Either that is
   accepted (the error says why), or the root helper (`session/account_root.py`) gives `lunatic-net` `--x` on `/media/cr`.
   **Taken: accept it** (the user, 2026-11-30). The refusal says why. Task 17 adds what to do instead, in
   [architecture.md](../docs/architecture.md) and in the error text.
8. **Taken: do task 14 before the event** (the user, 2026-11-30; built that day, with task 13, which it needs). The question
   was about files that are already in a folder when "Allow network users to change my files" is ticked (finding 1). Visitors
   can make new files and change those, but cannot overwrite the user's 0644 files. Before task 9 they could. Task 10, step 6
   showed the same with the tab (2026-11-30). The other choice was to leave it until after the event, as a known limit.

   Running `tools/share-rights.py --fix` does not help, because it only gives read access.

Rejected:

- **Checking lists in wineserver**: Linux programs and Samba would not be affected (W14).
- **`vfs_acl_xattr`**: see [Samba](#samba).
- **Named ACL entries on every shared file** (A): more to keep in step, and a `chmod` can break it.
- **Only marking private folders, and keeping Samba out with `veto files` by name**: that goes by name, not by folder, and
  fails as soon as a folder is renamed.
- **The sticky bit on writable shared folders**, to stop visitors renaming or deleting a private folder: with `inherit owner`
  every file in the share is the user's, so visitors could delete nothing, not even what they made themselves.
- **Encrypting private folders** (fscrypt, gocryptfs): XP's private folders are not encrypted. XP's separate "Encrypt contents
  to secure data" would be the place for it.

## Risks

| Risk | Guard |
|---|---|
| **No ssh to the EeePC** after a wrong mask on the home folder | the 0710 checks in tasks 2 and 9. `sshd` accepts 0710 with the entry ([measured](#what-sshd-accepts)). Still to do: a key login with a real share on the bench (task 10, step 3), then on the EeePC with a second way in (task 12, step 4) |
| **ssh seems to be gone** after several failed logins, although nothing is wrong | `sshd` blocks the address for a while ([details](#what-sshd-accepts)): do not keep trying, use the second way in |
| **A further deploy deletes the old Wine that the undo needs** | task 12, step 1 moves it first |
| **XP offers to empty the Recycle Bin** because its stored list no longer counts | the mark from task 5 on, tasks 4 and 6 on the bench, and looking at the screen on the EeePC (task 12, step 3) |
| **Sharing opens more than it should**, such as keys or the checkout | rule 4, no sharing of the home folder, and `veto files` |
| **A share below a private folder keeps working**, because the logon run puts the `lunatic-net` entry back | [the private test](#how-smb_sharepy-tells-a-private-folder), never by mode alone, and its cases in task 9 |
| **The `lunatic-net` entry spreads** from the home folder into the folders unshared in it | named entries are never inheritable (task 6, 6.3) |
| **A visitor plants an access list** in a writable share, and a broken one ends Explorer or wineserver | every stored list's entries are checked (task 5), and `ea support = no` (task 18, tried with a client) |
| **"Private" only looks private**, because the walk stopped half-way | chosen folder first, an error to the tab (rule 5), and tests that check the modes, not only the box |
| A file moved into a shared folder cannot be read by visitors, or one moved out of a private folder stays private | as on Linux, unless XP's shell sets the rights again (task 10 checks). Document it, rather than watching every folder |
| Walking a large tree is slow on the Atom | no walk when nothing inheritable changed, and the timings in tasks 12 and 14 |
| Programs fail when their lists start to count | the test covers writing back unchanged. Office XP and Visual Studio 6 on the bench, in a container of their own (task 19), and the installed Office on the EeePC (task 12, step 6) |
| `git`, `rsync` and backups lose ACLs (`rsync` needs `-AX`) | a restored file falls back to its mode, and rule 2 rejects a list that no longer fits. **Check a restored file's mode: it can be too open** |

### Limits that stay

Also on XP where marked: root, and so members of `sudo`, can read everything (XP's administrators can too, after taking
ownership). The disk is not encrypted, so another system can read it (as on XP). Every program of the same user gets in,
including the Linux ones (as on XP). FAT sticks and network drives keep no Linux rights. Files that visitors already copied
cannot be taken back, and files they already have open may stay open until they disconnect. In a writable share, visitors
can rename a private folder in place (seen in task 10, step 6), and probably delete it once it is empty, which XP does not
allow. What is inside stays out of their reach. A file closed on Linux inside a folder that is already closed looks like
any other file in it, so sharing the folder opens it.

## Later

- **Shared Documents** for all accounts: a folder outside the home folders, with the group `users`, setgid and a default ACL.
  Every account's prefix would point to it. It is useful once other accounts have desktops
  ([samba.md](samba.md#open)).
- **XP's Security tab** (`rshx32.dll`, `aclui.dll`), which XP Professional shows with Simple File Sharing off. It needs
  task 16 and an answer for the rights Linux does not have. With it on, the Sharing tab is the classic one, without "Make
  this folder private". Wine's own `cacls` and `icacls` could be a smaller first step, if they do enough (not checked).
- **Linux permissions in Properties**, the page in [linux-columns.md](linux-columns.md). Its writes would be ordinary `chmod`
  calls, which rule 2 covers.
- **"Encrypt contents to secure data"** in a folder's advanced attributes.

## Docs to update

Every change to the docs that is still missing belongs to a task:

- **[Task 17](#task-17-the-docs)**: everything that is wrong or missing today, including `BUGS.md` and the comments in the code.
- **[Task 18](#task-18-visitors-cannot-set-extended-attributes)**, step 4: the Samba setting.
- **[Task 10](#task-10-the-demo-on-the-bench)**, step 10: what must wait until the tab has been seen working. That is the
  pictures and their section in [docs/showcase.md](../docs/showcase.md), architecture.md's limits, README.md, samba.md,
  [IDEAS.md](../IDEAS.md) and the private folder entry in `BUGS.md`.
- **[Task 12](#task-12-on-the-eeepc-with-the-user)**, step 9: the LOG, the EeePC's pictures, and `BUGS.md`.

Done and checked against the files on 2026-11-30: in [docs/patches.md](../docs/patches.md), the number of patches (188), the
rows of 0184 to 0188 (the reason in 0185's row changes in task 17, row 5), and the list of patches without the opt-in, which
has 0186 and 0188. Patch 0184 stays: the tab still needs Administrators in the lists of folders that are not private.
