# Plan: the Start menu's Internet and E-mail follow Linux

Status (2026-12-29): **built and checked on the bench** (task 1). On the EeePC since 2026-12-29 and checked there (task 2),
except for a change of the default browser: only Chromium is installed there. Nothing is left to decide.

Goal (the user, 2026-12-29): "Internet" and "E-mail" at the top of the Start menu, and the lists under Customize Start Menu, are the
same as Linux's default web browser (the handler of `https`) and mail program (the handler of `mailto`).

Before this, `w4w pins` entered Linux's defaults only when setup ran, and only that one browser: a later change in Linux did not
arrive, and the list in XP had nothing to choose from.

## How it works

- **Every** Linux program of the Start menu whose desktop entry opens `https` or `mailto` is entered under
  `HKLM\Software\Clients\StartMenuInternet` or `\Mail` (32-bit view), so XP lists them all.
- **Linux to XP**: `linux-apps-watch` also follows `~/.config/mimeapps.list`. `linux-apps` compares with what XP was told last
  (`C:\xp\linux-apps\clients.tsv`) and starts Wine only if something changed: `linux-clients.exe` writes the registry and tells Explorer
  with `WM_SETTINGCHANGE`, which shows it at once.
- **XP to Linux**: Customize Start Menu writes the choice to `HKCU\Software\Clients`. A thread of the proxy waits for that and runs
  `linux-apps PREFIX --choose browser|mail KEY`, which makes it Linux's default (`https`, `http`, `text/html`, `application/xhtml+xml`, or
  `mailto`). The last change wins, whichever side made it.
- **A Windows mail program (Outlook) can be chosen too.** Linux's own default then stays as it is, and Outlook stays "E-mail" until
  Linux's default is changed, also through setup. Without any Linux mail program Outlook is taken by itself.
- Links that XP programs open still go to our `iexplore.exe` and from there to Linux's default browser. It is no longer entered as a
  browser itself.

## Findings (bench, 2026-12-29)

- Explorer reads the list anew each time Customize opens, and shows a new standard program after the broadcast. It keeps the user's
  choice through new sessions, also while `http` belongs to another program.
- With `http` left to Wine's `winebrowser.exe`, Explorer showed "winebrowser" as Internet. `w4w pins` therefore gives `http`,
  `https` and `ftp` to our `iexplore.exe` always, also while no Linux browser is installed.
- Wine's `wine.inf` enters "Native Mail Client", which has a DLL but opens nothing; it never becomes the standard program.
- Linux's default can be a hidden second entry of a program that the menu shows under another ID (`com.google.Chrome` beside
  `google-chrome`): it is then found by its name.
- Checked with the menu entries of Chrome, Firefox and Thunderbird from the development machine (their programs replaced by `xmessage`), not with the
  programs themselves.
- The EeePC has Chromium and no Linux mail program: its "E-mail" can only be Outlook until one is installed.

<img src="../docs/images/showcase/default-programs-customize.png" alt="Customize Start Menu with the list of the Linux browsers" width="404" />

## Tasks

| # | Task | Status |
|---|---|---|
| 1 | Both directions, setup (`w4w pins`, extras 113), test (`tests/linux_apps.py`), help, picture | **done 2026-12-29** (bench) |
| 2 | On the EeePC: "Internet" is Chromium and "E-mail" Outlook; a change with `xdg-settings set default-web-browser` arrives within seconds; picture from there | **done 2026-12-29**: both items open the right program; the change was not tried (no second browser). The user has both items turned off and Chromium and Outlook pinned |

## Left out

- Not tried: while nobody has set a default in Linux (no line for `mailto` in `mimeapps.list`), GLib takes an installed program by itself, and
  installing another one may change which. `linux-apps` cannot tell that from a change made by the user, so it could take "E-mail" away from
  Outlook. It needs two Linux mail programs; choosing Outlook again in Customize Start Menu puts it back.
- Linux handing `mailto` links to Outlook when Outlook is chosen in XP: Linux programs keep using a Linux mail program.
