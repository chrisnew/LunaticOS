# Ideas

High level ideas to be implemented.

## Whistler 2296 aesthetics

I got the beta ISO laying around, we can play around with that.

Its theme is on the EeePC (2026-12-25), still to be looked at there: `w4w whistler-theme` or `setup.sh --whistler` converts the Professional visual style
from the ISO ([docs/development.md](docs/development.md#the-whistler-theme)).

## Handling mass storage media

Seamless integration of USB storage etc. Attaching media will show it up in explorer using the Windows API. Removing will do the same.

Built and tried on the bench, not yet on the EeePC: [plans/usb-drives.md](plans/usb-drives.md).

## Mounting ISOs natively

Some helper tool that will mount/unmount .iso files and show them as drives.

Done and on the EeePC: [plans/iso-mount.md](plans/iso-mount.md). AutoRun is built, not yet on the EeePC.

## Notification manager

Linux apps pushing notifications need to be handled somehow.

Done and on the EeePC: [plans/notifications.md](plans/notifications.md) (from upstream PR #45).

## E-mail this file through the Linux mail program

File and Folder Tasks » "E-mail this file" (and Send To » Mail Recipient) only says "Not implemented yet" now
([plans/dead-ends.md](plans/dead-ends.md), task 7). It could open a new message in the default Linux mail program
(Thunderbird, or whatever `xdg-email` picks) with the file attached: `xdg-email --attach FILE`, started from notimpl.c's
Mail Recipient drop target.

Done another way, on the bench 2026-12-30: [plans/send-to.md](plans/send-to.md) (XP's own `sendmail.dll`, and a mail provider of ours).

## Print pictures with a small preview tool

Picture Tasks » "Print pictures" only said "Not implemented yet": XP's photo printing wizard needs mshtml
([plans/dead-ends.md](plans/dead-ends.md), task 8). A small tool of our own could show the selected pictures, let one choose
the printer (CUPS, default selected) and a simple layout, and send them off.

Done another way, and on the EeePC: XP's own Photo Printing Wizard runs on IE6's engine since
[plans/mshtml.md](plans/mshtml.md) (Wine 0213, 0216–0219); checked there on 2026-12-18 (pictures, layouts, preview). No tool
of our own is needed.

## Network Neighborhood

Maybe it’s possible to not just show Windows shares, but also do a network scan using avahi to show uPnP devices of any kind.

Done and on the EeePC: [plans/network-places.md](plans/network-places.md). Browsing computers and their shares is built, not yet
on the EeePC: [plans/samba.md](plans/samba.md).

## Make Internet Explorer working again

Right now it seems it’s broken.

Done and on the EeePC: IE6 opens plain HTTP pages (checked 2026-12-18, BUGS.md "Internet Explorer cannot open web pages").
HTTPS stays out (the user's decision, 2026-12-06: the Start menu's Internet opens the Linux browser). Its desktop icon
opens Open With instead: an open P1 bug in BUGS.md (its command is quoted twice).

## Wayland session on par with X11

The Wayland session (labwc) should do what the X11 session does, and no more than it. Known gaps and leftovers are in
[docs/wayland.md](docs/wayland.md) ("Differences from the X11 session"). Its labwc patch still writes `classes.tsv`, which only
the removed Windows 7 taskbar read: drop it with the next change to that patch, or use it for something the X11 WM does too.

## Make Thumb drives work

Right now, nothing happens when you connect a USB stick etc.

Built, with Safely Remove Hardware, Found New Hardware and AutoPlay (also for disc images), not yet on the EeePC: [plans/usb-drives.md](plans/usb-drives.md).

## Private folders

Built, and checked on the EeePC: [plans/acl-overhaul.md](plans/acl-overhaul.md). What is left is there.

## Administrator permission

Asking for an administrator's password in XP's look when Linux wants one, in the manner of Vista's UAC.

Done and on the EeePC: [plans/uac.md](plans/uac.md).

## Compatibility tab, and emulated CPU features

XP's own Compatibility tab in a program's Properties, and one of ours beside it: a newer Windows version, one CPU, a virtual
desktop, and processor features to hide or emulate (.NET 11 on the Atom).

Planned, not built: [plans/compatibility-tab.md](plans/compatibility-tab.md).

## Joining a domain, group policies and the classic logon

LunaticOS as a member of an Active Directory domain that obeys its group policies, and XP's classic logon
(Ctrl+Alt+Del, "Log On to Windows") for those who turn the Welcome screen off.

Evaluated and specified, not built: [plans/domain.md](plans/domain.md).

## Linux Services

systemd's services in XP's own Management Console, to start and stop with an administrator's password.

Done and on the EeePC: [plans/mmc.md](plans/mmc.md).
