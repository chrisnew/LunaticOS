# Ideas

High level ideas to be implemented.

## Whistler 2296 aesthetics

I got the beta ISO laying around, we can play around with that.

## Handling mass storage media

Seamless integration of USB storage etc. Attaching media will show it up in explorer using the Windows API. Removing will do the same.

Built and tried on the bench, not yet on the EeePC: [plans/usb-drives.md](plans/usb-drives.md).

## Mounting ISOs natively

Some helper tool that will mount/unmount .iso files and show them as drives.

Done and on the EeePC: [plans/iso-mount.md](plans/iso-mount.md). AutoRun is built, not yet on the EeePC.

## Notification manager

Linux apps pushing notifications need to be handled somehow.

## Network Neighborhood

Maybe it’s possible to not just show Windows shares, but also do a network scan using avahi to show uPnP devices of any kind.

Done and on the EeePC: [plans/network-places.md](plans/network-places.md). Browsing computers and their shares is built, not yet
on the EeePC: [plans/samba.md](plans/samba.md).

## Make Internet Explorer working again

Right now it seems it’s broken.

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

Built and tried on the bench, not yet on the EeePC: [plans/uac.md](plans/uac.md).
