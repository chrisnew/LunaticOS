# Plan: certificates, with XP's own Certificates console

Status (2026-12-29): **finished on the bench and in `next`** (tasks 0 to 5): a certificate imported or deleted in XP's console is
trusted, or no longer, by Linux and by Chromium, and one added in a terminal shows up in the console. **On the EeePC since 2026-12-29, 22:41** (4239ab03, by setup);
checked there in the session the same evening. **The plan is finished.**

Goal: Administrative Tools has "Certificates". Its Trusted Root Certification Authorities are those of the whole Linux system: importing
one there makes Linux programs trust it too, and deleting one ends that, after the password prompt.

"Bring back" is XP's console: nothing in this repo or upstream's ever managed certificates (searched all branches, 2026-12-29).

## Tasks

| # | Task | Status | Where checked |
|---|---|---|---|
| 0 | Does XP's console run, and what does it change? | done 2026-12-29, see Findings | bench |
| 1 | The console: extract, extras, both `.msc` files, the standard stores (Wine L0081), its menu items (L0083, L0084, L0089) | done 2026-12-29 | bench, `tests/system-stores.c` (16 PASS, 32 and 64 bit) |
| 2 | The Linux side: root helper, polkit action, setup step | done 2026-12-29; the real polkit with task 6 | bench, `tests/certificates_root.sh` (46 PASS), `tests/account_setup.py` |
| 3 | Wine passes changes of the machine's root store on to the helper (Wine L0082) | done 2026-12-29 | bench |
| 4 | Chromium, through the hook of `update-ca-certificates` | done 2026-12-29 | container with Debian's Chromium 156 |
| 5 | Help and Support (`certs.htm`), showcase, docs | done 2026-12-29; the picture is from the EeePC | bench |
| 6 | The EeePC, with the collected deployment ([NEXT.md](../tools/eeepc/NEXT.md)) | **done 2026-12-29**: with the real prompt, a made-up authority is trusted 17.5 s after the password (also by the running Chromium) and gone 9.6 s after the one for deleting it; the console opens in about 25 s (all with a copy of the whole disk running) | EeePC |

## Decisions

- **D1 (answered 2026-12-29): now, before the event**, and complete, not a demo: a sync that goes both ways. Installing it on the EeePC is
  asked for separately (task 6).
- **D2 (answered 2026-12-29): yes, Chromium follows the system's list.** By a policy file below `/etc/chromium/policies/managed`; it is
  written by a hook of `update-ca-certificates` (`/etc/ca-certificates/update.d`), so that it follows every change, also one made in a
  terminal or by a package update. Accepted: Chromium says that it is "managed by your organization".
- Settled by default, say so if wrong:
  - **Local Computer is Linux, Current User is not.** Administrative Tools gets the console for the local computer. `certmgr.msc`, by name in
    Run, is the current user's, as on XP, and what is imported there counts for Windows programs only.
  - **Deleting one of Debian's own certificates only switches it off** (`!` in `/etc/ca-certificates.conf`), so that it can come back; importing it
    again switches it on. Ones added by hand or by us are moved out of `/usr/local/share/ca-certificates` into a folder of the helper's, not destroyed.
  - **Only the console may change Linux.** Another Windows program that adds a root certificate (an installer) changes Wine alone, as now:
    it must not be able to bring up a prompt that makes all of Linux trust something.

## Findings (bench, 2026-12-29, Wine of `next`)

- `CERTMGR.DL_`, `CERTCLI.DL_`, `CERTMGR.HL_`, `CERTMGRW.CH_` and `CERTMGR.MS_` are in `I386/` on the SP3 CD. `certmgr.dll` links to `certcli.dll`,
  which Wine lacks. Tried with a stand-in whose functions all fail; XP's own `certcli.dll` was **not** tried.
- With both in `C:\xp\mmc` and `regsvr32` run, a console made from `linux-services.msc` (snap-in `{53D6AB1D-2488-11D1-A28C-00C04FB94F17}`) opens.
  List, view (Wine's cryptui) and MMC's Add Snap-in with "Computer account" work.
- **Linux's certificates are there already**: Wine copies `/etc/ssl/certs/ca-certificates.crt` into `HKLM\...\SystemCertificates\Root` when a process first
  opens that store. A CA added with `update-ca-certificates` was in the list: 154 = 149 of Linux and 5 of Microsoft that Wine brings.
- **Delete** (asks as on XP) removed it from the registry only. Linux kept it, and it was back in the next console.
- **Import** into Local Computer, Trusted Root: "The import was successful", in HKLM, not in Linux (still 149).
- The computer account is one stream in the `.msc` (the snap-in's `ComponentData`), so `consoleFile` can write it:
  `EScAAGUAAAAAAAIAAAAAAAAAAAAAAAAAAgAAAAAAAgAAAAAA`. Without it the console is the current user's.
- To fix: **only "Personal" was listed**, since Wine lists the stores that have a registry key. With keys made by hand all show, but
  `AuthRoot`, `Trust`, `TrustedPeople` and `UserDS` under those names, as Wine has no display names for them. And **Trusted Root is listed twice** for the local computer once
  its key exists (`CertEnumSystemStore` always adds it).
- Wine's cryptui lacks, so these will do nothing or end the console: `CryptUIDlgViewCRLW`, `CryptUIDlgViewCTLW`, `CryptUIWizCertRequest`,
  `CryptUIWizBuildCTL`, `CryptUIDlgViewCertificatePropertiesW`, `CryptUIGetCertificatePropertiesPagesW`. Also `wintrust.WTHelperGetFileHash` and three `Safer*` functions of advapi32. Not
  tried: which menu items reach them. XP's own `cryptui.dll` is on the CD too, but was not tried.
- The EeePC (read only): ca-certificates 20250419+deb13u1, p11-kit, Chromium 156 as the default browser, no Firefox, nothing in `/usr/local/share/ca-certificates`.

## Tasks in detail

**1. The console.** `certmgr.dll`, `certcli.dll` and the help into `mmc` in `w4w extract`; two more rows in `consoles` in extras (it needs a stream per console);
extras' `Version` up. Try XP's `certcli.dll` first, a stub in Wine if it fails. A Wine patch for `CertEnumSystemStore`: the standard stores always, each
once, with display names. Then click through every menu item: one that ends `mmc.exe` gets fixed or refused.

**2. The Linux side.** `session/certificates-root.c`, installed by `account-setup` as `/usr/local/libexec/win4wine-certificates` with the action
`org.lunaticos.certificates` (`auth_admin_keep`, so deleting several asks once), like `shares-root.c`. Two commands: `add`, a certificate on stdin, and `remove SHA1`.
It checks the input itself (one certificate, a CA, a size limit), uses names it makes itself (`lunaticos-SHA1.crt`), and runs
`update-ca-certificates` (0.5 s on the bench). A test with a made-up root folder (`--sysroot`). Check that an update of ca-certificates keeps the `!` lines.

**3. Wine.** In crypt32's registry store, for HKLM's Root only and in the console only (as lunaticshare.dll checks for `filemgmt.dll`): ask a provider DLL
before the change, and let the change fail when the helper refuses or the prompt is cancelled, so that the list never shows what Linux does not
have. An imported certificate must also be marked in `HKLM\Software\Wine\HostImportedCertificates`; the sync skips known certificates without marking them, so one
later removed in Linux would stay trusted in Wine. Upstream verdict: provider `no`, the list of stores (task 1) `maybe`.

**Checks that can fail** (2 and 3): a test HTTPS server with a certificate of a made-up CA. `curl` refuses it, accepts it after the import in the console, and refuses it
again after the delete; the same with a CA of Debian's; Cancel in the prompt changes nothing on either side; a new console shows the same list.

**5.** Help: "How do I trust a certificate?" on an existing page, and in `problems.htm` what does not follow (D2).

## As built (2026-12-29)

- The way through the parts is in [docs/architecture.md](../docs/architecture.md), "XP's Certificates console and Linux's certificates".
- **The helper takes the certificate, not its SHA-1**, for `remove` too, and has a third command, `follow`, that writes Chromium's policy. No `--sysroot`: its test runs
  it with Debian's real `update-ca-certificates` in a throwaway container.
- **There is no sync daemon.** Each side has a moment at which it knows of a change: the console asks the helper, and `update-ca-certificates` runs our hook.
  Wine reads the list when a program starts, and in the console on F5 with the store selected.
- **XP's own `certcli.dll` works**, in `C:\xp\mmc` beside `certmgr.dll`; no stub needed.
- `certlm.msc` is a name of later Windows versions; XP has no file for the local computer's certificates.
- Extras are at version 114. The patches are L0081 and L0082 as planned, and three that the click through the menus asked for: L0083, L0084 and L0089
  (L0085 to L0087 are Outlook's).
- **Clicking through every menu item** (bench, 2026-12-29) found, and these were fixed: Properties ended in "MMC has detected an error in a snap-in" (L0084); a
  friendly name was not saved (L0083); the view by purpose was empty (L0089, now 155 certificates); the import wizard did not name its store (L0084); the view
  of physical stores warned "Success." (L0081, now "Call not implemented"; it is off unless somebody turns it on).
- **Left as they are**: "Connect to another computer" and the console's Help do nothing (MMC's help needs `mmcshext.dll`, which we do not extract). XP asks for a
  confirmation when a root is imported for the current user; Wine does not. The wizard's text says "Wine can automatically select". A store "Other People" appears once
  Internet Options was opened.
- After a new Wine the prefix steps must run: without them Help and Support (`mshta.exe`) ended at once on the bench. Setup runs them.

| Checked on the bench | Result |
|---|---|
| CA added in a terminal, F5 in the console | listed |
| It deleted in the console | gone from the bundle, from openssl, from Chromium's policy and from the list; the file is in `/var/lib/lunaticos/removed-certificates` |
| Import with the prompt cancelled | "The import failed", nothing changed; the same with the prompt allowed: trusted everywhere |
| Delete with the prompt cancelled | "The certificate could not be deleted from Trusted Root Certification Authorities. Operation canceled by user.", nothing changed |
| Debian's Amazon Root CA 1 deleted, then its file imported | `!` line and one entry in `CADistrustedCertificates`; both gone again |
| One of Microsoft's deleted | "Access denied", nothing changed |
| Chromium running, with no policy folder at its start; the helper adds a CA, removes it, adds it again | trusts it after 5 s, refuses it after 1 s, trusts it after 6 s |
| Time of one change in the helper | 1.0 s (CPU 1.1 s), nothing to do: 0.02 s. The console waits for it; to be measured on the Atom |
