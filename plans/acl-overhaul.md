# Plan: access rights that hold (XP's access lists, Linux permissions and Samba)

Status (2026-11-30): analysed and measured on the bench. **Built, not yet on the EeePC**: the home folder cannot be shared or
opened up (`smb_share.py`, Wine 0185), and visitors get no dot files ([picture](../docs/showcase.md#sharing-folders)). The rest
is planned. Decisions 1, 2, 3 and 6 are [taken](#decisions). The EeePC could not be reached, so
[its own checks](#phase-0-what-is-still-to-check) are open. A review against the code on the same day added W16 and W17, the
rule for [inheritable entries](#what-inheritance-becomes),
[how `smb_share.py` tells a private folder](#how-smb_sharepy-tells-a-private-folder) and an order for the event. To go on:
[Where to continue](#where-to-continue).

Goal: each sentence on XP's Sharing tab is true here, for Windows programs, Linux programs and visitors from the network:

1. **"Make this folder private"**: only the user gets in, also into what is added later, and also when a folder above is shared.
2. **"Share this folder on the network"** and **"Allow network users to change my files"** give visitors exactly those rights,
   and unsharing takes them back.
3. **No Windows program makes a file more open by accident.** Today one can, by only writing a list back unchanged.

For the demo: share Holiday Photos, make the folder Private in it private, and open the share on a visitor's laptop. Private
is not there. In a Linux terminal, `ls -l` shows `drwx------`.

Comes from [samba.md](samba.md#open) (private folders) and replaces its notes on them. This plan changes samba.md's decisions 3
and 12 (who visitors act as).

## Where to continue

| Part | Status (2026-11-30) |
|---|---|
| Home folder block and hidden dot files | **built and tested on the bench, pushed** (Wine 0185 in 69d39c1, the rest in 04d4a28). **Not on the EeePC**: the user was asked whether to install it, with no answer yet |
| Phase 0: checks | open, on the EeePC and on the bench |
| Phase 1: nothing opens up by accident | only step 5 (Samba and the home folder) is done. Steps 1 to 4 are open |
| Phase 2: private folders on this computer | not started |
| Phase 3: private folders on the network | not started. Design B was tried by hand, but `lunatic-net` is not built |
| Phase 4: rights for named accounts | optional, not started |
| Phase 5: on the EeePC | not started. The home folder block does not wait for it |

1. **First, [the home folder block on the EeePC](#the-home-folder-block-on-the-eeepc)**, once the user agrees. Until then,
   nobody should try to share My Documents or H: there.
2. **Then phase 1, step 1**: `tests/file-acl.c`, with the cases listed there, and after it the Recycle Bin test (step 2). Both
   come before the Wine change. The probes and Samba scripts behind this plan's measurements were not kept, and their bench
   container (`w4w-acl`) is removed. Their results are in this plan, and B's settings are
   [here](#the-samba-design-tried).
3. **Then the demo path, for the event** (by the end of 2026): only what the demo at the top needs, in this order:
   - phase 1, steps 3 and 4, **without rule 2**: the new mapping, the two flags, no duplicates, lists of any
     size, and stored lists checked before use (W16)
   - phase 2, step 1, with the default ACLs of the chosen folder and its subfolders (the first part of step 3)
   - phase 3, steps 1 to 4 and 6
   - phase 5
4. **After the event**: rule 2 with the Recycle Bin's mark, phase 2's walk for `SetNamedSecurityInfoW` (step 2) and its
   inherited lists (the rest of step 3), phase 3's step 5, and phase 4. Until then a stored list always wins, as today. W9
   stays open, but the Recycle Bin's list cannot become invalid, so the mark is not needed yet. Other things wait too:
   - Folders made later inside a private folder are private on Linux (its default ACL), but their tab is not greyed. Sharing
     them is refused, since they are inside a private folder.
   - Sharing opens the folder, not files inside it that a program made 0600.
5. Phase 0's bench checks can be done at any time. Decisions 4 and 5 are only proposals: ask the user about 4 before phase 1's
   mapping, and about 5 and [shares on sticks and discs](#phase-0-what-is-still-to-check) before phase 3.

## In short

- **Linux permissions are what counts.** Wine keeps XP's access list in the attribute `user.wine.dacl` (patch 0120), but only
  to show it. Nothing checks it when a file is opened. Only the mode Wine makes from the list protects anything.
- **That mode is wrong in three ways**: it gives the owner's rights to the group too (private would be 770, not 700), it
  ignores "do not inherit", and it adds the parent folder's rights on every write.
- **Samba makes "private" impossible.** Every visitor acts as the user (`force user`), so a 0700 folder keeps nobody out.
  This needs an account of its own for visitors.
- **The proposed design** needs no new daemon, no Samba module and no NT access lists that Linux ignores. It uses the mode
  bits, POSIX default ACLs for inheritance, and a visitor account that may only pass through the folders above a share. Its
  Samba and kernel parts [worked on the bench](#the-samba-design-tried).

## Do first: two problems that are there today

Both can be fixed on their own, without the rest of this plan. The first is fixed, but **not yet on the EeePC**.

1. **Sharing My Documents gives away `~/.ssh`** (fixed 2026-11-30; this is what happened before). My Documents is the home
   folder (`H:\`). Visitors act as the user, and no password is needed. On the bench, `smbclient -N` read a 0600 key in a 0700 `.ssh` through a share of the folder above.
   `.gnupg`, browser profiles, keyrings and `.local` (with the prefix) are exposed the same way. "Allow network users to change
   my files" also lets visitors write there, for example to `.ssh/authorized_keys`.
   **Until the fix is on the EeePC, do not share My Documents or drive H: there.** Now `smb_share.py` refuses the home folder
   and the folders above it, by any name, and Samba hides dot files (`veto files = /.*/`). A share of the home folder made
   before is not removed: `shares.log` names it at each logon. Until it is removed, files that are not dot files stay exposed.

   **Refusing the share was not enough.** After its error message is closed, the tab still gives Everyone rights on the
   folder. The home folder went from 0700 to **0775**, and `sshd` then takes no keys (`StrictModes`). Wine 0185 refuses any
   list that would open the home folder up (`tests/home-rights.c`). Without it, even a refused try could end ssh access to the
   EeePC, so **Wine 0185 and the new `smb_share.py` go there together**. Until then, do not even try it. If the home folder is
   already open, 0185 does not close it: check its mode.
2. **Writing a list back unchanged opens files up.** `GetNamedSecurityInfo` followed by `SetNamedSecurityInfo`, as installers
   and backup programs do, turned a 0600 file in a 0755 folder into **0775**. In a 0700 folder it became 0770. The home folder
   is 0700, which hides this from other accounts today, but not from anything shared.

## The Sharing tab's promises

The wording comes from the resources of XP's `ntshrui.dll` (`tools/bench/pe_resources.py`, dialog 1025). "Windows" is what XP
does on NTFS, from knowledge of XP, not measured on one. "Today" was measured on the bench, unless marked *read* (from code).

| The tab says | Windows | Wine today | Samba today | Linux today | Proposed |
|---|---|---|---|---|---|
| "To make this folder **and its subfolders** private so that **only you** have access" | user and SYSTEM only, not inherited from above, set on everything inside | `TreeResetNamedSecurityInfoW` is a stub that reports success. Nothing changes and the box clears itself | a 0700 folder in a share can be listed and read | mode unchanged | 0700 and 0600 for everything inside, and a default ACL for what comes later |
| *(the same box, for new files)* | they inherit the private list | no inheritance: new folders get 0777 and files 0666, less the umask | `create mask` 0744, `directory mask` 0755 | the umask decides | the kernel applies the default ACL, for Wine, Linux programs and Samba alike |
| "The options on this tab are disabled because this folder is in **another folder** that is private" | from the inherited entries | a new subfolder has no inherited entries, so the tab would offer to share it | | a 0700 folder above already blocks other accounts | Wine works out the inherited entries when asked ([rule 2](#rules)) |
| "Making this folder private will prevent **all of its subfolders** from being shared on the network" | yes | not reached | a usershare does not look at the folders above it | | `smb_share.py` refuses, and existing shares inside stop working: visitors can no longer pass through |
| "You do not currently have a **password**..." | offers to set one | not seen | | every account has a password (samba.md, decision 9) | check that it does not appear |
| "To share this folder with **both network users and other users of this computer**" | Everyone gets rights on the folder and, inherited, on its contents | the **folder only** goes 755 → 775. Files and subfolders are unchanged | `Everyone:R`, but visitors act as the user, so modes do not matter | a 0700 home keeps other accounts out (XP lets them pass through, Linux does not) | Everyone = `other`, on the contents too. Visitors may pass through the folders above; other local accounts may not, until they have desktops ([decision 5](#decisions)) |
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
only be traced once the box stays ticked.

## What was found

Measured with patches 0120 and 0184 on. The container's umask was 0000 except where 022 is given, and no real session has
0000: the modes of *new* files depend on it. Changes made through access lists do not.

### Wine

| # | What happens | Cause |
|---|---|---|
| W1 | Making a folder private does nothing, and reports success | `TreeResetNamedSecurityInfoW` is a stub, as is `TreeSetNamedSecurityInfoW` |
| W2 | A list of only SYSTEM and the user, set as protected, still takes the parent's entries: mode 775 in a 755 folder, 770 in a 700 one | `SetSecurityInfo` uses the object's old control flags and never reads `PROTECTED_` or `UNPROTECTED_DACL_SECURITY_INFORMATION`. It never sets `SE_DACL_PROTECTED` on the new list either (*read*) |
| W3 | Writing a list back unchanged opens it up: 600, 640, 644 → 775 in a 755 folder | W2, W5 and W6 together, and parent folders' inheritance flags are kept on files |
| W4 | Every write adds the parent's entries again (4 → 24 entries after 5 writes). Above 4092 bytes the list is stored but not read back; the next read uses the mode's list instead | `combine_dacls` keeps the old inherited entries. `get_stored_dacl_sd` has a 4096-byte buffer |
| W5 | Read access for Users, Authenticated Users, Guests or another account leaves the mode at 770; other accounts get nothing. The owner's own rights also go to the group | *read*: `sd_to_mode` gives "user + group" for any SID in the caller's token, which includes the user, Administrators and Users. Other SIDs are ignored |
| W6 | Files become executable | "Full control" includes `FILE_EXECUTE`, which becomes `x` |
| W7 | Modes 700, 750 and 770 all give the same list, so the group's rights are never shown and are lost on writing | `mode_to_sd` leaves out the group |
| W8 | A deny entry for one other account has no effect (777) | *read*: only entries for the owner, SIDs in the token and Everyone are used |
| W9 | After `chmod 700` on Linux, Wine still shows the old list that gives Everyone full control | a stored list always wins over the mode |
| W10 | A list that takes write access away from its owner (550, 0) is not stored. No error is reported | `fchmod` runs first, and Linux then refuses to write `user.*` attributes (EACCES). An older stored list would stay |
| W11 | New files and folders inherit nothing | Wine makes them from the umask, or from the caller's own list |
| W12 | Writing any list changes a folder's POSIX ACL as well | `fchmod` sets the ACL's **mask**, not the group. 700 switches off every named entry, 770 widens them |
| W13 | Other Linux users' files belong to "Anonymous", not to the accounts XP's User Accounts shows | *read*: `security_unix_uid_to_sid` knows only the current user |
| W14 | Wine never checks access lists on opening. A file with a stored list that denies access, but mode 644, would open | *read*: `create_file` makes the file object without a list, and `check_object_access` then allows everything. The kernel alone decides |
| W15 | When a share is refused, the folder is opened up all the same | `ntshrui` sets the folder's rights after `NetShareAdd` fails. Wine 0185 stops it for the home folder only. Other folders, for example after an invalid share name, still need a fix (phase 3) |
| W16 | A stored list is used without checking its entries. Anyone who may write the file may write the list: Linux programs, and visitors in a writable share. Samba stores a client's extended attribute `wine.dacl` as `user.wine.dacl` (`ea support` is on by default). Not tried with a client | *read*: `get_stored_dacl_sd` (0120) compares only the total length, and does not check the entries as `acl_is_valid` in `server/token.c` does |
| W17 | A change to the group bits or to the POSIX ACL on Linux goes unnoticed while a handle to the file is open | *read*: `file_get_sd` and `dir_get_sd` keep the list they made while the owner's and others' bits and the owner stay the same |

W14 is how Wine works, and should stay that way. Checks in Wine would not apply to Linux programs or Samba, so they would only
look like protection. The plan puts the rights where the kernel checks them.

W1 to W7 and W9 to W11 are in the way of the Sharing tab. W12 becomes one as soon as there are POSIX ACLs. W8 and W13
matter only for lists that name other accounts. W16 already reaches every program that reads a list, Explorer's Sharing tab
included. With rule 2, wineserver itself reads stored lists, and a bad one could end it, and with it the session. W17 is in
rule 2's way.

### Linux

- The bench's file system (overlay) has POSIX access and default ACLs. ext4 has them too.
- **Default ACLs are Linux's inheritance, and the umask does not weaken them.** With `u::rwx,g::---,o::---` on a folder and
  umask 022, new files were 0600 and new folders 0700. A folder that **Wine** made there was 0700 too.
- They apply only to new entries. Existing contents need a walk through the tree. `mv` keeps a file's own rights, while `cp`
  (without `-p`) takes the new folder's. As we remember XP, Explorer gives moved files the new folder's rights when Simple File
  Sharing is on: [check that](#phase-0-what-is-still-to-check).
- **Linux has no "bypass traverse checking"**, which lets every Windows user pass through folders they cannot read. A visitor
  needs `x` on every folder above a share, and the home folder is 0700.
- POSIX ACLs have only `r`, `w` and `x`, and no deny entries. Linux's finer NFSv4 rights are not available on ext4.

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

**B is the one to build.** Everyone = `other` is the simplest mapping, `ls -l` shows it, and shared files carry no named
entries. A would need a named entry on every file, and each `chmod` could switch it off (W12). These settings were used in B:

```ini
force user = lunatic-net
inherit owner = unix only
create mask = 0666
directory mask = 0777
hide unreadable = yes
veto files = /.*/
```

Not tested: usershares (the shares were in `smb.conf`), visitors with a password, Windows as the visitor, and `smbd` with
both a private folder and its default ACL.

## Design

### Rules

1. **Linux permissions decide; the stored list is for showing.** When Wine sets a list, it works out the Linux permissions
   from it, sets them, and stores the list.
2. **A stored list is shown only if it still gives the permissions the file has now.** Otherwise someone changed them on
   Linux, and Wine makes the list from the Linux permissions. Nothing else has to be kept in step, and no hash is needed. The
   same goes for inheritance: if an object has no valid stored list, Wine works out what it would inherit from its parent's
   valid list. If that gives exactly its present permissions, Wine shows it, marked as inherited. So Linux-made subfolders of a
   private folder show the box ticked and greyed. This happens only when a list is asked for, never on opening a file. A
   stored list is used only after its entries are checked (W16), and it is checked again whenever the mode, the owner or the
   POSIX ACL has changed (W17).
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
| Everyone | `other::`, and at least as much for the group | visitors and other local accounts |
| the file's Linux group | `S-1-22-2-<gid>`, as Samba names it, shown only when its rights differ from Everyone's | nothing is lost on writing back (W7). A list without it, such as a private one, takes the group's extra rights away |
| SYSTEM | nothing | root always gets in |
| Administrators | kept in the list, no Linux rights | members of `sudo` can become root. Giving the group `sudo` access would end "only you" on folders that XP calls private only because Administrators is *missing* from them |
| Users, Power Users, Authenticated Users, INTERACTIVE | phase 4: the group `users` (named entry) | the mapping of samba.md's decision 8. Only for lists that name them |
| another account, `S-1-5-21-0-0-0-<uid>` (uid from 1000) | phase 4: `user:<uid>` (named entry) | the SIDs of samba.md's decision 6 |
| other Linux users and groups | `S-1-22-1-<uid>` and `S-1-22-2-<gid>`, shown and kept, but **inheritable only if the default ACL has them** ([inheritance](#what-inheritance-becomes)) | this is how the `lunatic-net` entry on the folders above a share survives a write |
| CREATOR OWNER | `user::` in the default ACL | it is for new entries only |
| Deny | see [the table of rights](#linux). If Linux cannot express it, the result must allow **less**, never more | |

**Execute**: folders get `x` with `r`. On files, a list never adds `x`: the file keeps the `x` it has, for classes that may
read it. The setuid, setgid and sticky bits stay as they are, as now.

### What inheritance becomes

| XP | Linux |
|---|---|
| inheritable entries of a folder | its **default ACL**, set only when a list really changes. A normal 755 folder gets none and keeps following the umask |
| the inheritable entries of a list made from the mode | the default ACL's entries, if there is one. Without one, only the owner, the group and Everyone (and Administrators from 0184). **Never** a named entry of the access ACL: today `mode_to_sd` makes every entry of a folder's list inheritable, so the `lunatic-net` entry on the home folder would reach every folder unshared in it, and the walk would spread it further (W12) |
| new file or folder | done by the kernel, whoever makes it |
| inheriting into what is already there | a walk through the tree, in advapi32, as Windows does it |
| protected | `SE_DACL_PROTECTED` in the stored list, and the parent's entries are not added |
| a list made from the mode | reported as **protected**: a Linux mode does not follow its parent. Then a caller that does not ask for inheritance gets back exactly what it wrote (rule 3). The tab asks for it when sharing (`0x20000004`). **Check that `ntshrui` does not take "protected" for "private"** |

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

### Parts

| Part | Change |
|---|---|
| **server**: 0120, 0184, perhaps a new patch | one function that works out Linux permissions from a list, used for setting a list, for creating with one and for rule 2, and its reverse. It reads and writes `system.posix_acl_access` and `_default` directly (a small, fixed format, so no `libacl`). Where there is an ACL, it changes the group entry and works out the mask again, rather than calling `fchmod`. Only in the XP session |
| **advapi32**: new patches | `SetSecurityInfo`: the two flags, and the old inherited entries left out before the parent's are added. `TreeResetNamedSecurityInfoW` for files, and the walk |
| **`session/samba_setup.py`** | creates the account `lunatic-net` (system account, `nologin`, no home, **in no other group**), the settings of B, and `--undo` for both. Also `ea support = no` (W16), if the bench shows that nothing needs it: check that DOS attributes still work |
| **`session/smb_share.py`** | gives `lunatic-net` `--x` on the folders above a share and takes it back when no share needs it. Refuses the home folder, folders above it, private folders and folders inside one, by [the test below](#how-smb_sharepy-tells-a-private-folder) |
| **`scripts/setup.sh`** | installs Debian's `acl` for `setfacl` and `getfacl` (not on the bench) |

`smb_share.py` runs as the user, and may change ACLs on the user's own folders. If the visitor cannot pass through another
user's folder above the share, it refuses the share with an error, rather than making one nobody can open. A file in
`~/.local/state/win4wine/` lists the entries it made. Only those are ever removed. The logon run (`--start`) puts missing ones
back, since a `chmod 700 ~` switches them off.

#### How `smb_share.py` tells a private folder

**Never by the mode alone.** A 0700 folder may be private, or only unshared in a 0700 home, and
[Linux cannot tell them apart](#what-the-three-states-look-like). A folder that is shared again is also still 0700 when the tab
calls `NetShareAdd`, because the tab sets the rights afterwards (W15). So a folder is private when both hold:

- its stored list gives rights to nobody but the owner and SYSTEM, which is `ntshrui`'s own test (BUGS.md, the folder that
  could not be shared again). The list is in 0120's format: four bytes of control flags, then the ACL
- its mode still gives the group and others nothing. This is rule 2 in small, which `smb_share.py` needs even before Wine has it

With that test, `smb_share.py`:

- adds `--x` only on folders above a share that are not private, and refuses the share if one of them is
- at logon (`--start`), puts back no entry on a folder that has become private since. It drops that entry from its file and
  names the shares below the folder in `shares.log`, as it does for a share of the home folder

Making a folder private removes the entries on it, because its new access ACL has no named entries. Visitors then cannot reach
the shares below it, as the tab says. Without the test, the logon run would open the way to them again.

**The mask on the home folder must be exactly `--x` (0710).** The trial's 0770 mask would have been **group-writable as far as
`sshd` can tell. It then refuses key logins (`StrictModes`), and the EeePC could no longer be reached by ssh.** Let `setfacl -m`
work out the mask, never write a fixed `rwx`, and have the test check for 0710.

The old stored lists also need care: **the Recycle Bin's list must stay valid.** Its folders have a stored list for the user,
SYSTEM and Administrators, and the old rules gave them 0770. The new rules give 0700, so rule 2 would reject the list. XP would
then say that the Recycle Bin is corrupted and **offer to empty it**. A new bit in the stored control flags marks lists written
under the new rules. For lists without it, rule 2 uses the old rules. Test this before anything else, with a prefix that has
deleted files in its bin.

The mark fits: 0120 stores the control flags in 32 bits, and a security descriptor's are 16, so a bit above 0xFFFF is free.
An older Wine drops it on reading. The mark, and this risk, come only with rule 2: while a stored list always wins, the bin's
list stays valid whatever the new rules make of it.

## Decisions

**1, 2, 3 and 6 are taken** (2026-11-30, by the user; 3 and 6 are built). 4 and 5 are proposals, and can be changed later.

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
4. **Administrators get no Linux rights from a list.** *Recommended*, for the reasons in
   [the table of names](#which-xp-name-is-which-on-linux).
5. **Other local accounts may not pass through the home folder**, although the tab says "other users of this computer".
   *Recommended* while new accounts are for sharing only (samba.md's decision 12). Once they have desktops, `group:users:--x`
   is the same step as for visitors.
6. **Samba hides dot files from visitors.** Visitors then cannot delete a folder that has dot files in it.
   Windows files such as `desktop.ini` and `Thumbs.db` are still visible.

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

## Phases

Each phase works on its own. What is done is under [Where to continue](#where-to-continue). Of the two problems of
[Do first](#do-first-two-problems-that-are-there-today), the first is fixed, and the rest of phase 1 fixes the second.
**Phase 2 alone only protects against other local accounts**: until phase 3, a ticked "private" box does not keep out
visitors of a share above it.

### Phase 0: what is still to check

On the EeePC (reading only, but ask first):

- The home folder's file system and mount options, and whether the kernel takes POSIX ACLs there (ext4 is expected).
- The modes of the home folder and the folders above it, the session's umask and the user's own group.
- What is shared now, and the modes of those folders: **sharing has already opened some to 775 or 777**, and unsharing
  did not close them.
- Which files have a stored list, their sizes, and whether the Recycle Bin is sound (`user.wine.dacl`, read with Python's
  `os.getxattr`).
- **Shares on sticks and discs**: udisks2 mounts them under `/media/cr`, which is expected to be root's, with an ACL entry for
  the user only. `lunatic-net` could not pass through it, and `smb_share.py` cannot add an entry to a folder of root's. So
  after phase 3 such shares would be refused, where today they work. Check the mode and ACL there (and where `iso_mount.py`
  mounts discs). Then ask the user whether that is acceptable, or whether the root helper (`session/account_root.py`) should
  give `lunatic-net` `--x` on `/media/cr`.

On the bench, with the current Wine:

- Where the tab's Shared Documents link leads.
- Where the private box is offered. It was available in `H:\demo`, outside the profile. Try `Z:\` folders, the Desktop, FAT
  sticks and network drives. *Read*: Wine says only its NTFS drives keep access lists, but takes file systems it does not know
  for NTFS. gvfs shares, which keep none, must not offer the box.
- What XP's shell does to rights when it copies or moves a file, with `+advapi` (on XP, `MoveSecurityAttributes` in the
  policies decides this).

### The home folder block on the EeePC

With the user, separately from phase 5. Ask first, and **keep one ssh session open until a new key login has worked**.

1. Before changing anything, look at the home folder's mode and at `net usershare info --long`. If the group or others can
   write to the home folder, ask the user, then take that away (`chmod go-w ~`): Wine 0185 does not. If the home folder or a
   folder above it is shared, have the user unshare it, then check the mode again: today, unsharing can leave it at 775.
2. With the user logged off, install the new Wine (`wine/container-build.sh --deploy`, skill `eeepc`), update the checkout,
   then run the prefix additions. The install in `.local/wine-install` was built with 0185.
3. Apply the Samba settings: `sudo python3 session/samba_setup.py --user cr`. `setup.sh` would do it too. Updating the
   checkout alone does not hide dot files. Check with `testparm -s --parameter-name="veto files"`.
4. After logging in: share and unshare a test folder in the home folder. In between, check from another computer that a
   normal file opens and a dot file does not. Read `shares.log`.
5. Check that the home folder's mode is unchanged and open a **new** ssh login with the key. Only then may the user try to
   share My Documents. After closing the error message, check the mode again, and test another new login.
6. Add the [LOG.md](../tools/eeepc/LOG.md) entry, and update this plan's status and `BUGS.md`. To undo it, go back to the
   earlier Wine, checkout and Samba settings **together**, and do not share the home folder after that.

### Phase 1: nothing opens up by accident

1. **`tests/file-acl.c`**, in `tests/build.sh`, before any Wine change. It sets modes with `chmod` through a small Python
   driver, since the Windows side cannot set them. Run it with umask 022 and 077, with one headless wineserver started with the
   XP opt-in (skill `bench`). It covers:
   - writing back unchanged: folders with 700, 750, 755, 770, 775 and 777, files with 600, 640, 644 and 664, in 700 and 755
     parents; then 50 times in a row, with the same entries at the end
   - each row of the names table, deny entries, protected and unprotected lists, execute bits, and the special bits
   - lists of over 4096 bytes, lists that leave the owner without write access, and a `chmod` after the list is set
   - stored lists with broken entries (a wrong count or entry size, written by the driver): read as if there were none (W16)
   - a `chmod g+w` and a `setfacl` while a handle stays open (W17)
   - folders with access and default ACLs, including named entries
2. **The Recycle Bin case** from [Parts](#parts), with a stored list from before the change, next to `tests/recycle.c`.
3. **server**: the new mapping in both directions, rule 2 for stored lists, and the mark on new ones (rule 2 and the mark
   after the event: [Where to continue](#where-to-continue)). Read stored lists of any size, and check their entries before
   using them (W16). Make the list again when the group bits or the POSIX ACL change, not only the owner's and others' bits
   (W17). If a list cannot be stored, remove the older one, so that it is never shown. Store the list **before** the mode takes
   write access away (W10); for a file that is already read-only, give the owner write access for that moment. If that fails,
   restore the mode and report the error. 0185 compares the new mode with `st_mode`, whose group bits are the ACL's mask once
   there is one: compare with the ACL's group entry instead.
4. **advapi32**: `SetSecurityInfo` with the two flags and without duplicates. It must not change the parent's list in memory,
   as `combine_dacls` does now, and must clear the inheritance flags on files.
5. **Samba**: refuse to share the home folder, or a folder above it, and add `veto files = /.*/`. **Done**, with Wine 0185.
   Tested on the bench: `NetShareAdd` refuses `H:\`, `Z:\`, `Z:\home` and `Z:\home\tester`, and shares `H:\demo`. In that
   share, `smbclient` read a normal file, but not `.ssh\id`, `.env` or `Sub\.git\config`. With 0185 the home folder is still
   0700 after the tab's error is closed. `tests/netshare.c` (25 checks) and `inherit-source.c` (12 checks) still pass.

Done when: `tests/file-acl.c`, `recycle.c`, `inherit-source.c` and `netshare.c` pass, and sharing and unsharing from the tab
five times leaves the list no longer than after the first time.

### Phase 2: private folders, on this computer

1. **`TreeResetNamedSecurityInfoW`** for files and folders, with the flags the tab uses. Set the chosen folder first: once it
   is 0700 and protected, nobody else can get in while the walk goes on. Then set its contents, by rule 4. Support the progress
   function too, with its cancel and retry settings, since the API has one. Other object types get an error, not success.
   `TreeSetNamedSecurityInfoW` should also return an error.
2. **The walk for `SetNamedSecurityInfoW`**: inheritable entries reach what is already there, except in protected folders, as
   on Windows. This is what makes sharing cover the folder's contents, and unsharing take it back.
   **Do not turn it on before phase 3 without measuring it**: a program that changes rights near the top of a large tree, such
   as `C:\` or the home folder, starts a long walk. It opens files up only by rule 4.
3. **Default ACLs** from inheritable entries, and rule 2 for inherited lists. A folder finds its parent with `..`; a file
   needs the path wineserver has for it. Stop at the first folder of another user, and at the file system's root.
4. **Test**: private, then new files and folders from Wine, from `touch` and `mkdir`, with umask 000 and 022. Include files
   made before, dot files, read-only files, symlinks to outside (their targets must not change), a subfolder of another user,
   and a tree of 5000 files. Copy and move a file in and out, on both sides. Untick the box, and **trace** what it calls.
5. **In the session on the bench**: the box stays ticked after Apply and on reopening, subfolders show it ticked and greyed
   with the tab's own sentence, sharing is greyed, and the password question does not appear. Unticking makes the folder
   shareable again. Delete a private folder and restore it.

Done when: the tab behaves as on XP, `ls -l` shows 0700 and 0600, and another account (`anna` on the bench) is refused even
when the folders above let it pass through. Test that on a folder outside the 0700 home, or it proves nothing.

### Phase 3: private folders, on the network

1. **`samba_setup.py`**: the account and the settings of B, with tests in `tests/samba_setup.py`. `--check` must notice the old
   `force user`, so that `setup.sh` applies it on an existing install. Clear Samba's stored identities for this change, as
   the script does today.
2. **`smb_share.py`**: the `--x` entries on the folders above, and the refusals, with tests in `tests/smb_share.py`. Cover two
   shares with a common parent, removing them in either order, nested shares, a symlinked path, a share removed with
   `net usershare delete` (its entries go at the next logon), and a restored home folder. Cover
   [the private test](#how-smb_sharepy-tells-a-private-folder) too: an unshared 0700 folder above a share gets the entry and a
   private one is refused, a folder that was unshared can be shared again (it is 0700 when `NetShareAdd` runs), and a folder
   made private after a share below it gets no entry back at the next logon. Add the entries **before** making the share, and
   take back new ones if that fails. The existing lock covers both.
3. **Existing shares, once**: their contents have the modes they had when everyone acted as the user, and visitors would lose
   access to some files. For each share, show what would change and ask, then set its rights again. **Never do this
   automatically**: a 0600 file may be meant to stay closed.
4. **On the bench**, repeat [the table above](#the-samba-design-tried) with usershares made in the tab, from the laptop
   container. Try a guest, `anna` with a password, and a visitor deleting and renaming. Check that the user can edit and delete
   visitors' files, and that a private folder in a writable share can be neither listed nor opened. Then see what visitors can
   do to the private folder itself. With `w` on the parent, Linux lets them rename it in place, and delete it once it is
   empty. It does not let them move it to another folder, which needs `w` on the folder itself, nor delete it while it has
   contents. **This is not tested yet**, and Samba may refuse more. Whatever is left goes into the limits under
   [Risks](#risks). The sticky bit is [no way out](#decisions).
   Also try a client that sets the extended attribute `wine.dacl` on a file, with `ea support` on and off (W16).
5. **A refused share must not open the folder** (W15): find out with a trace whether the tab can be stopped, for example by
   what `NetShareAdd` returns. Keep 0185 whatever the result: it also covers other programs.
6. **Check that ssh still works** with the 0710 home folder (`sshd`'s `StrictModes`), with a key login on the bench before
   anything goes to the EeePC.

Done when: the demo at the top of this plan works on the bench, with a picture of the laptop's view.

### Phase 4: rights for named accounts (optional)

Named POSIX ACL entries for other accounts and for `users`, deny entries that can be expressed, and other accounts' files shown
under their names (W13, with names from the account provider, patch 0181). Nothing in the Sharing tab needs this. It is useful
once accounts have desktops, or for the [Security tab](#later). The mask is the greatest of the group's and the named entries'
rights, so `ls -l` shows it in place of the group's rights, with a `+`.

### Phase 5: on the EeePC (with the user)

Ask first. **Keep a second way in, the keyboard or an ssh session that stays open, until a new key login has worked.**

1. Record the modes and ACLs of the home folder and each shared folder (`getfacl -R -p`, without crossing file systems), their
   `user.wine.dacl`, `smb.conf`, `net usershare info` and the Recycle Bin's lists. Back up the prefix. `getfacl` does not
   record `user.wine.dacl`, so save that separately.
2. Install `acl` and deploy what is left of phases 1 to 3 together (the home folder block is already there). Log out and in. First check that **the Recycle Bin opens with its files
   and without a message**, then open a **new** ssh login.
3. Repair folders that sharing left at 775 or 777, from phase 0's list, with the user choosing each one.
4. Repeat the tests of phases 2 and 3 in the session, with a real laptop as the visitor. Time making a folder with 500 pictures
   private, opening its properties, and copying 500 small files in and out. Compare with the timings before the change.
5. Add the [LOG.md](../tools/eeepc/LOG.md) entry with the measurements and the undo: restore the saved ACLs with
   `setfacl --restore` and the saved `user.wine.dacl`, run `samba_setup.py --undo` (then set up the old version again if
   sharing should go on as before), and put the previous Wine back. **Undo Samba first**: the old Wine's `fchmod` could change
   the mask on the home folder.
6. Replace the bench pictures with the EeePC's.

## Risks

| Risk | Guard |
|---|---|
| **No ssh to the EeePC** after a wrong mask on the home folder | the 0710 test, a key login on the bench, and a second way in during phase 5 |
| **XP offers to empty the Recycle Bin** because its stored list no longer counts | the mark on new lists, the test in phase 1, and the check in phase 5 |
| **Sharing opens more than it should**, such as keys or the checkout | rule 4, no sharing of the home folder, and `veto files` |
| **A share below a private folder keeps working**, because the logon run puts the `lunatic-net` entry back | [the private test](#how-smb_sharepy-tells-a-private-folder), never by mode alone, and its cases in phase 3 |
| **The `lunatic-net` entry spreads** from the home folder into the folders unshared in it | named entries are never inheritable ([inheritance](#what-inheritance-becomes)) |
| **A visitor plants an access list** in a writable share, and a broken one ends Explorer or wineserver | every stored list's entries are checked (W16), and `ea support = no` if nothing needs it |
| **"Private" only looks private**, because the walk stopped half-way | chosen folder first, an error to the tab (rule 5), and tests that check the modes, not only the box |
| A file moved into a shared folder cannot be read by visitors, or one moved out of a private folder stays private | as on Linux, unless XP's shell sets the rights again (phase 0). Document it, rather than watching every folder |
| Walking a large tree is slow on the Atom | no walk when nothing inheritable changed, and the phase 5 timing |
| Programs fail when their lists start to count | the test covers writing back unchanged. Then install Office XP and Visual Studio 6 on the bench, in a copy of the prefix |
| `git`, `rsync` and backups lose ACLs (`rsync` needs `-AX`) | a restored file falls back to its mode, and rule 2 rejects a list that no longer fits. **Check a restored file's mode: it can be too open** |

Limits that stay, also on XP where marked: root, and so members of `sudo`, can read everything (XP's administrators can too,
after taking ownership). The disk is not encrypted, so another system can read it (as on XP). Every program of the same user
gets in, including the Linux ones (as on XP). FAT sticks and network drives keep no Linux rights. Files that visitors already
copied cannot be taken back, and files they already have open may stay open until they disconnect. In a writable share,
visitors can probably rename a private folder in place, and delete it once it is empty (phase 3, step 4), which XP does not
allow. What is inside stays out of their reach.

## Later

- **Shared Documents** for all accounts: a folder outside the home folders, with the group `users`, setgid and a default ACL.
  Every account's prefix would point to it. It is useful once other accounts have desktops
  ([samba.md](samba.md#open)).
- **XP's Security tab** (`rshx32.dll`, `aclui.dll`), which XP Professional shows with Simple File Sharing off. It needs
  phase 4 and an answer for the rights Linux does not have. With it on, the Sharing tab is the classic one, without "Make this
  folder private". Wine's own `cacls` and `icacls` could be a smaller first step, if they do enough (not checked).
- **Linux permissions in Properties**, the page in [linux-columns.md](linux-columns.md). Its writes would be ordinary `chmod`
  calls, which rule 2 covers.
- **"Encrypt contents to secure data"** in a folder's advanced attributes.

## Docs to update

- [docs/architecture.md](../docs/architecture.md#sharing-folders-xp-explorerhelperslunaticsharec-sessionsmb_sharepy): who
  visitors act as, the limits, and a short section on access lists with the names table.
- [docs/patches.md](../docs/patches.md): the new patches, and 0120 and 0184 where they change. 0184 stays: the tab still needs
  Administrators in the lists of folders that are not private.
- [samba.md](samba.md): link here from decisions 3 and 12 and from "Make this folder private" under Open.
- [INSTALL.md](../INSTALL.md) (`acl`, and the account `lunatic-net`) and the text at the head of `samba_setup.py`.
- [IDEAS.md](../IDEAS.md): point Private folders here (not done yet). `BUGS.md` (local, not in Git) has the private folder
  entry and both problems of [Do first](#do-first-two-problems-that-are-there-today): update them as they are fixed. Add W16
  there once a client has shown it.
- [docs/showcase.md](../docs/showcase.md) and a link from here: the ticked tab, a greyed subfolder, `ls -l` in the Linux
  terminal, and the share on the visitor's computer without the private folder.
