# What there is to see

A picture of each thing this fork added, newest first, so that you can see what the XP session on the EeePC can do without
starting it. Every feature that changes what is on the screen adds its picture here in the commit that builds it
(how: [`.claude/skills/screenshots`](../.claude/skills/screenshots/SKILL.md)).

Each picture says where it was taken: the **Athlon XP** of the 32-bit edition, **EeePC** (the real machine, 1024x600) or **bench** (the session in Docker on Xvfb at
1024x600, [`tools/bench`](../tools/bench/bench.sh); the same Wine and shell, but another user name, a sound card nobody hears, no network devices
and few Linux apps). The pictures are in [images/showcase/](images/showcase/). The XP screens in them are copyrighted by
Microsoft.

## A dragged border follows the pointer

A folder window that is made larger stays whole while it is dragged: the frame, the buttons and the scroll bar go along with the pointer, and nothing is
white or smeared until XP's Explorer has painted ([how it works](architecture.md#a-dragged-border-wine-u0148), [plan](../plans/upstream-leftovers.md)).

<img src="images/showcase/border-drag.png" alt="The right part of a folder window in the middle of a drag, twice: before, with four scroll bars side by side, a white corner and half a Go button; now, with one scroll bar, the Windows flag and the whole button" width="700" />

*Before and now, in the middle of the same drag. Bench, 2027-01-02. On the EeePC the border moves 46 to 49 times a second now, instead of 9 to 10.*

## The Welcome screen says when LunaticOS is being updated

`scripts/setup.sh` leaves a running session alone: a new Wine and the changes to the XP prefix wait for the next logon. That logon takes
minutes on an old computer, so the Welcome screen says why and counts the updates, with XP's own "Installing update 3 of 20..."
([plan](../plans/upstream-leftovers.md#as-built-setup-and-updates)).

<img src="images/showcase/welcome-updating.png" alt="XP's Welcome screen with the Windows XP logo and the text: LunaticOS is being updated. This can take several minutes. Do not turn off the computer. Installing update 3 of 20..." width="800" />

*EeePC, 2027-01-02.*

## On an Athlon XP from 2003

The same session on a 32-bit processor without SSE2, with Debian 12 and 1 GB of memory: XP's System Properties names the processor, and the list of its
features beside it ends at `sse` and `3dnow` ([installation](../INSTALL.md#32-bit-machines), [plan](../plans/no-sse2.md)).

<img src="images/showcase/athlon-xp-system-properties.png" alt="System Properties with AMD Athlon(tm) XP 2600+, 1.92 GHz, 996 MB of RAM, beside a Command Prompt in which lx shows Linux 6.1.0 i686 and the processor's flags, without sse2" width="800" />

*Athlon XP 2600+ with a TNT2 graphics card, cut from its 1920x1080 screen, 2027-01-02.*

## A drive's real file system

The Properties of a drive name what Linux has on it: ext4, btrfs, xfs. Programs are told NTFS as before, because many take
that name for "this disk has access rights and large files" ([plan](../plans/upstream-leftovers.md), from upstream win4wine).

<img src="images/showcase/drive-file-system.png" alt="Local Disk (C:) Properties: Type: Local Disk, File system: ext4, with the used and free space and the pie of the drive" width="367" />

*EeePC, 2027-01-02.*

## Send To, and files by e-mail

Send To has XP's entries again: a shortcut on the desktop, My Documents, and "Mail Recipient", which opens a new message in the default mail
program, Linux's or Outlook, with the files attached. "E-mail this file" in the task pane does the same, and XP offers to make pictures
smaller first ([plan](../plans/send-to.md)).

<img src="images/showcase/send-to-menu.png" alt="The menu of a text file with Send To open: Compressed (zipped) Folder, Desktop (create shortcut), Mail Recipient and My Documents, each with XP's icon" width="610" />

*Bench, 2026-12-30.*

## Writing CDs with XP's own wizard

With a CD burner plugged in, XP writes CDs as it always did: a blank disc brings up AutoPlay's "Blank CD", files that are sent or copied
to the drive wait in its folder, and "Write these files to CD" starts XP's CD Writing Wizard. A disc takes more files later, and a CD-RW
can be erased. Behind the wizard is a server of ours for XP's burning interface, and Debian's `xorriso` writes the disc
([how it works](architecture.md#writing-cds-xp-explorerhelpersimapic-sessiondisc-burnc), [plan](../plans/disc-burning.md)).

<img src="images/showcase/cd-writing-folder.png" alt="The folder of the CD Garden 2004 (D:) with CD Writing Tasks on the left, two files under Files Ready to Be Written to the CD, and two folders and three files under Files Currently on the CD" width="800" />

<img src="images/showcase/cd-writing-wizard.png" alt="CD Writing Wizard: Writing the data files to the CD, a progress bar three quarters full, Estimated time left: 15 seconds" width="503" />

<img src="images/showcase/cd-writing-blank-cd.png" alt="AutoPlay for a Blank CD in CD Drive (D:): Open writable CD folder using Windows Explorer, or Take no action" width="347" />

*Bench, 2026-12-30, with a stand-in for the burner.*

## Internet and E-mail follow Linux

"Internet" and "E-mail" at the top of the Start menu are Linux's default web browser and mail program, and stay so when that is changed in Linux.
Customize Start Menu lists every one that is installed (right click Start, Properties, Customize), and what is chosen there becomes Linux's default
([plan](../plans/default-programs.md)).

<img src="images/showcase/default-programs-start.png" alt="The top of the Start menu: Internet is Chromium Web Browser (Linux), E-mail is Microsoft Outlook, each with its own icon" width="190" />

<img src="images/showcase/default-programs-customize.png" alt="Customize Start Menu: under Show on Start menu, the open list beside Internet offers Firefox (Linux) and Google Chrome (Linux)" width="404" />

*EeePC, 2026-12-29 (repo 4239ab03); the list on the bench, 2026-12-29, with the menu entries of these programs only.*

## Linux windows grouped by program

When the taskbar groups its buttons, the windows of one Linux program get a group of their own, with the program's name and icon, as Windows
programs do. Before, all Linux windows shared one group called "proxy"
([how it works](architecture.md#the-taskbars-groups-of-linux-windows)).

<img src="images/showcase/taskbar-linux-groups.png" alt="Terminal windows and xeyes on the XP desktop: the taskbar has buttons for xeyes and xclock and a group &quot;6 xterm&quot; with the terminal's icon, whose open menu lists the six windows" width="640" />

*EeePC, 2026-12-29 (repo 4239ab03).*

## Microsoft Outlook XP and Outlook Express

Outlook from Office XP starts, with its mail folders, calendar and contacts, and sends and receives mail. It needs Outlook Express, which now comes
with the Address Book from the user's XP CD, as on a real XP ([plan](../plans/outlook.md),
[how it works](architecture.md#outlook-express-and-microsoft-outlook-xp)). On the Atom it opens in 2 to 3 seconds, or 11 the first time after a start of the
computer.

<img src="images/showcase/outlook-calendar.png" alt="Microsoft Outlook with the calendar for December 29, 2026: the day's hours, two months, the TaskPad and the Outlook Shortcuts bar with Outlook Today and Calendar" width="768" />

*EeePC, 2026-12-29 (repo cb79de02).*

## A laptop's special keys

The keys that turn off the touchpad, the screen or the wireless network, switch to another monitor and open Task Manager work as on XP with
the maker's own program, and answer with XP's balloons and icons. On the Eee PC they are Fn+F2, F3, F7, F8 and F9
([plan](../plans/acpi.md), [how it works](architecture.md#keyboard)).

<img src="images/showcase/keys-touchpad-off.png" alt="A balloon at a mouse icon next to the clock: Touchpad turned off. To turn it on again, press the same key." width="384" />

*EeePC, 2026-12-29 (repo e02d65bd).*

## Cameras in My Computer

A webcam appears in My Computer as soon as it is plugged in. Its folder is XP's own, with the live picture and **Take a new picture**, and
**Get pictures** opens XP's Scanner and Camera Wizard, all unmodified from the user's CD; the picture comes from Linux
([plan](../plans/webcam.md), [how it works](architecture.md#cameras)). The camera in these pictures is a pretend one that films a test pattern.

<img src="images/showcase/camera-my-computer.png" alt="My Computer with a group Scanners and Cameras and XP's video camera icon named Test Camera, selected; Details says 2 pictures taken" width="798" />

<img src="images/showcase/camera-folder.png" alt="The camera's folder: a live test pattern, two pictures taken below it, and Camera Tasks with Take a new picture and Delete all pictures on camera" width="798" />

<img src="images/showcase/camera-wizard.png" alt="Scanner and Camera Wizard, Take and Select Pictures to Copy, with the live preview on the left and three pictures with check marks on the right" width="564" />

*Bench, 2026-12-28.*

## Scanners

A Windows program scans through Linux's scanner drivers (SANE): **Select Source** lists the scanners by their model, and **Acquire** opens the
scanner's window with its resolution, colours and area. Here IrfanView has scanned a page and is about to scan another
([plan](../plans/twain.md), [how it works](architecture.md#scanners)).

<img src="images/showcase/scanner-irfanview.png" alt="IrfanView with a scanned pattern of coloured squares, and over it the scanner's window with tabs, lists and sliders in the XP look" width="776" />

*Bench, 2026-12-28, with the pretend scanner that SANE has for tests: "Noname frontend-tester" is its model, and the pattern is what it scans.*

## The Windows XP Tour

Start » All Programs » Accessories » **Tour Windows XP** opens XP's own tour, unmodified from the user's CD: the animated one, a set of
Flash movies with music and a narrator that fills the screen, or the one of pages, in the web browser ([plan](../plans/tour.md)).

<img src="images/showcase/tour-start-menu.png" alt="Start, All Programs, Accessories, with Tour Windows XP between Paint and WordPad" width="405" />

<img src="images/showcase/tour-start.png" alt="Windows XP Tour, Welcome to the Windows XP Tour!, with the choice between the animated and the non-animated tour" width="482" />

<img src="images/showcase/tour-animated.png" alt="The animated tour over the whole screen: the Windows XP logo and five coloured buttons, from Best for Business to Windows XP Basics, with To begin the Tour, click a button" width="800" />

*The Start menu: bench, 2026-12-28. The others: EeePC, 2026-12-30 (repo 5a28267a).*

## The Whistler look

The Professional visual style ("Watercolor") of Windows Whistler build 2296, a beta of XP from 2000, on XP's own shell and on
Linux windows. `w4w whistler-theme` converts it from the user's own Whistler CD, and Display Properties » **Themes** switches
between it and Windows XP ([how](development.md#the-whistler-theme)). The Start menu is drawn after the small preview picture in Whistler's own explorer.

<img src="images/showcase/whistler-theme-desktop.png" alt="A plain blue desktop with a light grey taskbar and a small Start button, the Start menu as a white sheet on a blue frame, a folder window with a flat blue caption, and a Linux terminal in the same frame" width="800" />

<img src="images/showcase/whistler-theme-display-properties.png" alt="Display Properties in the Whistler look, with Whistler Professional chosen in the list of themes between Windows XP and Windows Classic" width="404" />

*Bench, 2026-12-25; the Start menu 2026-12-26.*

## System Restore

Performance and Maintenance » System Restore, with XP's icon, asks for an administrator's password and opens Timeshift, which takes snapshots of
the Linux system and brings them back ([plan](../plans/control-panel.md), [how it works](architecture.md#system-restore)).

<img src="images/showcase/system-restore.png" alt="Timeshift in an XP frame over the Performance and Maintenance category, whose System Restore link has XP's icon" width="800" />

*Bench, 2026-12-25. The bench has no disk of its own, so Timeshift finds none; on a real computer it is ready to create a snapshot.*

## Backup

"Back up your data" in Control Panel » Performance and Maintenance starts XP's own Backup, and what it saves it can also restore. Its
wizard, its jobs in Scheduled Tasks and a drive's Backup Now work too ([plan](../plans/control-panel.md),
[how it works](architecture.md#backup)).

<img src="images/showcase/backup.png" alt="Backup Progress with a sheet of paper flying from the folder to the drive, over Backup Utility and the Performance and Maintenance category" width="800" />

*Bench, 2026-12-25.*

## Security Center

XP's own Security Center, and what it says is true: the firewall is UFW, Automatic Updates are Debian's, and the antivirus would be
ClamAV. Its alerts come from the notification area, once they are ticked ([plan](../plans/control-panel.md),
[how it works](architecture.md#security-center)).

<img src="images/showcase/security-center.png" alt="Windows Security Center with Firewall ON, Automatic Updates OFF and Virus Protection NOT FOUND" width="800" />

**Turn on Automatic Updates** lets Debian install its updates by itself (`unattended-upgrades`), and XP's Automatic Updates turns that off again:

<img src="images/showcase/automatic-updates.png" alt="Automatic Updates in XP's look: Automatic (recommended) is chosen, every day at 6 AM; the two choices below it are grey" width="433" />

<img src="images/showcase/security-alert.png" alt="A red shield in the notification area with the balloon Your computer might be at risk" width="380" />

*Bench, 2026-12-25.*

## Windows Firewall

Control Panel » Network and Internet Connections » Change Windows Firewall settings looks as on XP and switches Linux's firewall, UFW.
Sharing a folder opens it for file sharing ([plan](../plans/control-panel.md),
[how it works](architecture.md#windows-firewall)).

<img src="images/showcase/firewall.png" alt="Windows Firewall on its General tab, switched on, over the Network and Internet Connections category" width="800" />

<img src="images/showcase/firewall-exceptions.png" alt="The Exceptions tab: File and Printer Sharing and Remote Login (SSH) ticked, LAN Games (DirectPlay) not" width="433" />

*Bench, 2026-12-25.*

## Remote Desktop

Control Panel » Network and Internet Connections » Remote Desktop has its icon again and opens System Properties on XP's own Remote tab.
Nothing in LunaticOS answers a connection, so the box is off and grey ([plan](../plans/control-panel.md)).

<img src="images/showcase/remote-desktop.png" alt="System Properties on the Remote tab, with Allow users to connect remotely to this computer unticked and grey, over the Network and Internet Connections category" width="800" />

*Bench, 2026-12-25.*

## Scheduled Tasks

Control Panel » Performance and Maintenance » Scheduled Tasks opens XP's own folder, and Add Scheduled Task its wizard. Wine's
scheduler starts the programs at their time, the Linux ones from the Start menu too, while somebody is logged on
([plan](../plans/control-panel.md), [how it works](architecture.md#scheduled-tasks)).

<img src="images/showcase/scheduled-tasks.png" alt="The Scheduled Tasks folder with Add Scheduled Task and two tasks: XTerm (Linux), daily at 11:42 AM, and Calculator, at logon, which is running" width="800" />

<img src="images/showcase/scheduled-tasks-wizard.png" alt="The Scheduled Task Wizard's list of programs, with XP's own and Linux programs, XTerm (Linux) selected" width="439" />

*Bench, 2026-12-25.*

## Shared Folders, Event Viewer and Services

Three more of XP's own consoles are in Control Panel's Administrative Tools, and what they show is real ([plan](../plans/mmc.md)).

**Shared Folders** lists the visitors of the folders that XP shares through Samba: which computer is connected, since when, and
which files it has open. Close Session disconnects it.

<img src="images/showcase/shared-folders-sessions.png" alt="XP's Shared Folders console at Sessions: the user Guest from the computer 192.168.1.8, one open file, connected for 35 seconds" width="800" />

New File Share… starts XP's wizard, which shares a folder in three steps.

<img src="images/showcase/share-wizard.png" alt="The last page of XP's Create A Shared Folder Wizard over the Shared Folders console: You successfully shared the following folder, C:\holiday-probe" width="800" />

**Event Viewer** reads systemd's journal: the system's messages under System, logons and passwords under Security, and those of the
user's own programs under Application. Linux decides who may read them: members of the group `systemd-journal` or `adm`.

<img src="images/showcase/event-viewer.png" alt="XP's Event Viewer at System: a list of messages of Linux services with type, date, time and source" width="800" />

**Services** shows the services of Windows programs, those of Wine. The Linux ones are in a console of ours, below.

<img src="images/showcase/administrative-tools.png" alt="The folder Administrative Tools of XP's Control Panel with Event Viewer, Services and Shared Folders" width="640" />

*EeePC, 2026-12-25 (repo 3b317ce8); the wizard on the bench, 2026-12-25.*

## Certificates that Linux trusts, in XP's console

Certificates, also in Administrative Tools, is XP's own console for the certificates of the computer, and here that computer is Linux
([plan](../plans/certificates.md)). An authority imported into Trusted Root Certification Authorities is trusted by Linux programs and by
Chromium, which takes it over while it is running. Deleting one ends that, for Debian's own too. An authority added in a terminal shows up in the console.

<img src="images/showcase/certificates-console.png" alt="XP's Certificates console for the local computer: Trusted Root Certification Authorities with Debian's certificates and, selected, LunaticOS Test Authority, which was imported there" width="800" />

*EeePC, 2026-12-29 (repo 4239ab03).*

## Linux Services in XP's Management Console

Start » All Programs » Accessories » System Tools » Linux Services opens XP's own Management Console (`mmc.exe`) with a snap-in of
ours: systemd's services, in the look of XP's Services. Start, Stop and Restart are in a service's menu and ask for an
administrator's password. They are greyed for the services that the desktop itself needs, such as `lightdm`
([plan](../plans/mmc.md)).

<img src="images/showcase/linux-services.png" alt="The Linux Services console: a tree with Linux Services on the left, a list with Name, Description and Status on the right, and the menu of the running bluetooth service with Start (grey), Stop, Restart, Refresh and Help" width="800" />

A double click opens a service's Properties: the program behind it, how it starts, since when it has been running, its memory, and on the
second page what it depends on. The third page shows its last messages. The buttons are also on the console's toolbar.

<img src="images/showcase/linux-services-properties.png" alt="Properties for bluetooth over the Linux Services console: service name, description, program, startup type Automatic, runs as root, memory, status Started with a date, and the buttons Start (grey), Stop and Restart" width="800" />

<img src="images/showcase/linux-services-log.png" alt="Properties for bluetooth at the page Log: what the service wrote, each message with date and time, the newest last" width="800" />

<img src="images/showcase/linux-services-start-menu.png" alt="The Start menu open at All Programs, Accessories, System Tools, with Linux Services selected and its tooltip" width="640" />

*EeePC, 2026-12-25 (repo ec7f72b6, the Properties 3b317ce8).*

## The Compatibility tab: another Windows, a window as the screen, and missing processor instructions, for one program

The Properties of a program, and of a shortcut to one, have a Compatibility tab, as on XP, but it is ours and goes further. It sets which
version of Windows the program finds, from Windows 95 to 11, for old programs that want an old one and new ones that refuse Windows XP:
a .NET 10 program starts that way. It can keep the program on one processor, for games from before there were several. And it can
give a game that wants the whole screen a window of 640x480 instead, while the real screen stays as it is. For a program that the
colorful look of Windows XP does not suit, it takes the visual theme away, and it can draw an old 2D game without Direct3D.

The last box is for .NET 11, which refuses the EeePC's processor of 2010: LunaticOS then does the work of the instructions that the
processor lacks, as Windows NT once did for computers without a floating point unit. The
programs that a program starts get the same settings ([plan](../plans/compatibility-tab.md), [limits](architecture.md#limits)).

<img src="images/showcase/compatibility-tab.png" alt="The Compatibility tab in the Properties of a program: Draw without Direct3D is ticked; the box for missing processor instructions and its text are grey" width="366" />

The same Calculator without its visual theme and with it:

<img src="images/showcase/no-visual-themes.png" alt="Two Calculators side by side: the left one with a square title bar and grey classic buttons, the right one in the blue Luna look" width="600" />

Half-Life Alpha of 1997, which wants the whole screen, in such a window:

<img src="images/showcase/game-in-window.png" alt="Half-Life Alpha running inside an XP window called enginegl.exe - Virtual Desktop, with a grey maximize button, on the XP desktop" width="1024" />

*The tab: bench, 2026-12-24. The Calculators and the game: EeePC, 2026-12-24 (the Calculators: repo b474e341).*

With Windows 10 chosen and the last box ticked a .NET 11 program opens its window on the Atom N550, 6 s after a double-click the first time and 4 s after that:

<img src="images/showcase/dotnet11-window.png" alt="A window of a .NET 11.0.1 program with an XP frame: Hello from .NET 11.0.1, 6.2 s after the start" width="419" />

Help and Support explains which instructions those are and how it works, on a page that "Learn more" leads to:

<img src="images/showcase/help-emulated-instructions.png" alt="The Help and Support Center with the page Emulated processor instructions: SSE4.1, SSE4.2 and POPCNT, what each does, and how it works" width="818" />

*EeePC, 2026-12-23 (repo bcaf74e7).*

## .NET Framework programs

Programs for the .NET Framework, 1.x to 4.x, as many small programs of XP's time are, run on Wine Mono, which setup now
installs ([plan](../plans/upstream-sync-2026-12-22.md)).

<img src="images/showcase/dotnet-framework.png" alt="The window of a small Windows Forms program that says it runs on .NET Framework 4.0 and Windows NT 5.1, with a button, a ticked check box and XP's green progress bar" width="338" />

*EeePC, 2026-12-23. The window comes 5 s after the start.*

## The Start menu's most used programs

The list under the line in the Start menu's left column is XP's own now: it counts the programs started from the menu and
changes at once, as on XP. Before, a helper of ours pinned programs there half a minute after each logon
([plan](../plans/upstream-sync-2026-12-22.md), from upstream).

<img src="images/showcase/start-menu-most-used.png" alt="The Start menu with Internet and E-mail, a line, and below it Solitaire and Minesweeper, which were just played" width="385" />

*Bench, 2026-12-23.*

## Modern .NET programs

Programs for .NET 5 and later start, with Windows Forms or WPF, in XP frames and XP's controls and fonts. They bring their own
runtime; the program's Windows version is set to Windows 10 in winecfg first ([plan](../plans/upstream-sync-2026-12-22.md),
from upstream).

<img src="images/showcase/dotnet-10.png" alt="Two windows of a small test program on .NET 10: Windows Forms with a button that counted to 1 and a ticked check box, and WPF with a button" width="800" />

*Bench, 2026-12-23. Not tried on the EeePC yet.*

## Linux windows fly to the taskbar

Minimizing, maximizing and restoring a Linux window with its title bar's buttons plays XP's animation, as for a Windows program, in 200 ms.
A click on the taskbar button brings either kind of window back the same way.
**Animate windows when minimizing and maximizing** (System Properties, Advanced, Performance) turns it off for both
([plan](../plans/upstream-sync-2026-12-31.md), from upstream).

<img src="images/showcase/linux-window-minimize.png" alt="The desktop in the middle of the animation: the title bar of a Linux terminal, with its icon and name, on its way down to its taskbar button" width="640" />

*EeePC, 2026-12-31 (repo dd32fe24). A click costs 0.2 s more of the Atom's CPU time with it.*

## Linux programs with their own title bar

A Linux program that draws its own title bar, such as GNOME's Calculator, keeps it and gets no XP frame around it, as
Winamp did on XP; one without keeps XP's frame. Both have a taskbar button, and the program's own buttons minimize and
maximize it ([plan](../plans/upstream-sync-2026-12-22.md), from upstream).

<img src="images/showcase/linux-own-title-bar.png" alt="Two Linux programs on the XP desktop: Mousepad in an XP frame, and in front of it GNOME's Calculator with only its own title bar and buttons; both have a taskbar button" width="800" />

*Bench, 2026-12-23.*

## Bluetooth Devices and the Add Bluetooth Device Wizard

Control Panel's Bluetooth Devices and XP's Bluetooth icon in the notification area, in XP SP2's own pages, texts and
pictures, on Wine's Bluetooth stack and BlueZ. The icon is there while there is a radio; its menu adds a device, shows the
devices or opens the settings. The Add Bluetooth Device Wizard searches, pairs and connects: a Bluetooth speaker plays
as soon as it finishes. A device's Properties show its type, address, connection and services, and rename it
([plan](../plans/bluetooth.md)).

<img src="images/showcase/bluetooth-tray-menu.png" alt="The notification area's Bluetooth icon with XP's menu: Add a Bluetooth Device, Show Bluetooth Devices in bold, Send a File, Receive a File and Join a Personal Area Network greyed, Open Bluetooth Settings, Remove Bluetooth Icon" width="190" />

<img src="images/showcase/bluetooth-wizard-search.png" alt="Add Bluetooth Device Wizard, Select the Bluetooth device that you want to add, listing JBL GO as a new device with the Bluetooth logo" width="501" />

<img src="images/showcase/bluetooth-wizard-done.png" alt="Completing the Add Bluetooth Device Wizard: the Bluetooth device was successfully connected to your computer, on XP's blue Bluetooth watermark" width="501" />

<img src="images/showcase/bluetooth-devices.png" alt="Bluetooth Devices, Devices tab, with JBL GO, Connected, and XP's grey speaker picture under the heading Audio devices" width="366" />

<img src="images/showcase/bluetooth-properties.png" alt="JBL GO Properties, General tab, with XP's speaker picture: Type of device Headset (Audio Device), its address, last connected 12/20/2026 at 8:20 PM, Connection Connected" width="367" />

*EeePC, 2026-12-20 (repo e6504a43; Bluetooth Devices and Properties f33ebd7d), with a JBL GO speaker, which played XP's
tada.wav right after the wizard. The wizard's list shows the speaker picture too since f33ebd7d (the picture above is older).*

Devices that need a passkey pair too: a Bluetooth 2.0 phone or headset gets the passkey chosen for it, the one from
its documentation or the user's own, as on XP; a keyboard shows the six digits to type on it, with XP's note about
ENTER; a device that shows a passkey gets it typed in the wizard.

<img src="images/showcase/bluetooth-wizard-passkey-choice.png" alt="Add Bluetooth Device Wizard, Do you need a passkey to add your device?, with Use the passkey found in the documentation chosen and 1111 typed beside it; Choose a passkey for me, Let me choose my own passkey and Don't use a passkey below" width="502" />

<img src="images/showcase/bluetooth-wizard-keyboard-passkey.png" alt="Windows is exchanging passkeys: Connecting, Please enter the passkey on your Bluetooth device now, Passkey 667149, and the note that a Bluetooth keyboard may need ENTER after the passkey" width="502" />

<img src="images/showcase/bluetooth-wizard-typed-passkey.png" alt="Windows is exchanging passkeys: Type the passkey that Sony Ericsson MBW shows, then click Next, with 319212 typed in the Passkey box and Next enabled" width="502" />

*Bench, 2026-12-20 (repo 21fdf5ad, Wine L0011), with tools/bench/bluez-mock.py's headset (printed PIN), keyboard and passkey
device.*

A device's Properties also have XP's Services page: the services Linux uses with it, each with a check box (unchecking
one disconnects it), and the General page renames the device (the name goes to BlueZ, so Linux shows it too; an empty
name gives the device its own back).

<img src="images/showcase/bluetooth-services.png" alt="JBL GO Properties, Services tab: This Bluetooth device offers the following services, with Audio Sink, Handsfree Telephony, Headset, Remote Control and Remote Control Target, all checked" width="367" />

*EeePC, 2026-12-21 (repo 84572bc7, Wine L0012), with the JBL GO speaker.*

## Print Screen copies the screen to the clipboard

Print Screen copies the whole screen, and Alt+Print Screen the active window, to the clipboard as on XP, for XP's Paint or any
other program to paste; a Linux window is copied with its XP frame ([plan](../plans/upstream-sync-2026-12-20.md), from upstream).

<img src="images/showcase/print-screen-paint.png" alt="XP's Paint, maximized, with a picture of the desktop and an open Notepad pasted into it after Print Screen" width="800" />

<img src="images/showcase/print-screen-window.png" alt="XP's Paint with only Notepad's window pasted over the earlier picture, after Alt+Print Screen with Notepad active" width="800" />

*EeePC, 2026-12-23.*

## My Pictures, My Music and the desktop are the Linux folders

XP's desktop, My Pictures, My Music, My Videos and Downloads are the Linux folders `~/Desktop`, `~/Pictures` and so on: a
picture saved by a Linux program is in My Pictures at once, without F5, with its thumbnail and XP's Picture Tasks, and in
the My Pictures Slideshow screen saver; what XP saves is in the Linux folder. My Documents is the home folder, with My
Pictures and My Music inside it as on XP ([plan](../plans/xdg-folders.md)).

<img src="images/showcase/xdg-my-pictures.png" alt="My Pictures at H:\Pictures with Picture Tasks (View as a slide show, Print this picture, Set as desktop background), showing a picture labelled Saved on Linux that was just copied into ~/Pictures" width="800" />

<img src="images/showcase/xdg-my-documents.png" alt="My Documents, the home folder, with My Music and My Pictures in XP's icons among the other folders of the home folder" width="800" />

<img src="images/showcase/xdg-slideshow.png" alt="Display Properties, Screen Saver tab, with My Pictures Slideshow chosen and the picture Saved on Linux in the preview" width="404" />

*EeePC, 2026-12-18 (repo 2907990); the picture was copied into `~/Pictures` over ssh.*

## Linux notifications as XP balloons

A Linux program's notification (`notify-send`, a chat or mail client, a low battery) shows as an XP balloon: on the
program's own icon in the notification area when it has one, otherwise on a temporary icon with the program's icon, which
goes away with the balloon. Critical notifications get XP's error balloon. Clicking the balloon does what the program
offers as its default, a right-click on a temporary icon lists its other choices, and several notifications show one after
another, each for as long as XP shows a balloon. From upstream win4wine's pull request #45, made cheaper for the Atom
([plan](../plans/notifications.md)).

<img src="images/showcase/notification-balloon-app-icon.png" alt="An XP balloon titled Disk check finished with the text No errors were found on drive C:, pointing at a blue square icon in the notification area" width="330" />

<img src="images/showcase/notification-balloon-temporary-icon.png" alt="An XP balloon titled Updates are ready with the text 12 packages can be installed. Click here to install them., pointing at a temporary gear icon in the notification area" width="420" />

<img src="images/showcase/notification-balloon-critical.png" alt="An XP error balloon with a red cross, titled Battery is low, with the text 7% remaining (about 9 minutes). Plug in the charger." width="410" />

*EeePC, 2026-12-18 (repo 584c84f), sent with `tools/bench/sni-notify.py`.*

## Maximized captions and Display Properties' sample as on XP

A maximized window's caption is drawn as XP draws it, inside the frame that lies off the screen, with the title moved in by
Luna's caption margins: My Computer's maximized caption below is pixel for pixel XP's at 96 DPI. Display Properties »
**Appearance** shows its sample (inactive window, active window, message box) placed and sized as on XP, with scroll bars and
8-point text, and dialog frames take the same columns of Luna's image as XP. From upstream win4wine, with fixes for Large
Fonts and 120 DPI ([plan](../plans/upstream-sync-2026-12-17.md)).

<img src="images/showcase/maximized-caption-luna.png" alt="The top of a maximized My Computer window: the blue Luna caption with the title My Computer and the minimize, restore and close buttons, then the menu bar, toolbar and address bar" width="1024" />

<img src="images/showcase/display-properties-appearance-sample.png" alt="Display Properties on the Appearance tab: the sample with an inactive window behind an active window with a scroll bar, and a Message Box with an OK button, above the Windows and buttons, Color scheme and Font size lists" width="406" />

*EeePC, 2026-12-18 (repo d8b9e38).*

## Search Companion with Rover

Start » Search, F3 or a folder's Search button show XP's Search Companion with Rover the dog. He sits by the balloon's
questions, sniffs around while a search runs, and the balloon then asks whether you found what you wanted. Searching for
files works again in the older pane too ([plan](../plans/search-companion.md)).

<img src="images/showcase/search-companion-rover.png" alt="A folder window with the Search Companion: What do you want to search for? with Pictures, music, or video, Documents, All files and folders, Computers or people, and Rover the dog sitting below the balloon" width="800" />

<img src="images/showcase/search-companion-searching.png" alt="Search Results while searching for notepad: Found 3 so far, a progress bar and a Stop button in the balloon, Rover sniffing the ground, and three files listed" width="800" />

*EeePC, 2026-12-13 (repo e52e215).*

## 3D screen savers in the preview

Display Properties » **Screen Saver** shows XP's OpenGL screen savers (3D Pipes, 3D Flying Objects, 3D Text) running in its
little monitor. Wine is now built with XComposite, taken from upstream win4wine, and Wine 0244 (in Wine itself since 12) puts the picture on the
preview, which the screen saver's own process draws into
([plans/upstream-followup-2026-12-13.md](../plans/upstream-followup-2026-12-13.md)).

<img src="images/showcase/screensaver-3d-pipes-preview.png" alt="Display Properties, Screen Saver tab: 3D Pipes selected, and its orange pipes drawn in the preview monitor's screen" width="404" />

*EeePC, 2026-12-13 (repo 12facd0, Wine up to 0244).*

## Windows Media Player 9 plays music and video

XP's own Windows Media Player 9 plays WMA and WMV files with XP's own decoders, and WAV and MP3 through Wine's DirectShow
with GStreamer: the position moves, the sound plays and a video shows its picture. Before, it opened but played nothing
(Wine 0243, [plans/upstream-followup-2026-12-13.md](../plans/upstream-followup-2026-12-13.md), "Task 5: media").

<img src="images/showcase/wmp9-plays-wmv.png" alt="Windows Media Player 9 on Now Playing, playing an 8-second test video (colour bars with a counter at 4); status Playing: 548 K bits/second, position 00:04 of 0:08" width="680" />

*EeePC, 2026-12-13 (repo 12facd0, Wine up to 0244).*

## Hardware tabs list the mice and keyboards

Control Panel » Mouse or Keyboard » **Hardware** lists the computer's own mice and keyboards from Linux, with XP's names
for them ("Standard 101/102-Key or Microsoft Natural PS/2 Keyboard", "HID-compliant mouse"), XP's class icons and its
driver details; **Properties** opens XP's device pages. Taken from upstream win4wine (Wine 0242,
[plans/upstream-followup-2026-12-13.md](../plans/upstream-followup-2026-12-13.md)).

<img src="images/showcase/hardware-tab-keyboard.png" alt="Keyboard Properties, Hardware tab: the device Standard 101/102-Key or Microsoft Natural PS/2 Keyboard, type Keyboards; below, Manufacturer (Standard keyboards), Location plugged into keyboard port, Device Status This device is working properly" width="405" />

<img src="images/showcase/hardware-tab-mouse.png" alt="Mouse Properties, Hardware tab: the device PS/2 Compatible Mouse (the EeePC's touchpad), type Mice and other pointing devices; Manufacturer Microsoft, Location plugged into PS/2 mouse port, Device Status This device is working properly" width="403" />

*EeePC, 2026-12-13 (repo 12facd0, Wine up to 0244): the EeePC's keyboard and touchpad.*

## Touchpads and the scrolling direction

Control Panel » Mouse » **Scrolling** is a tab XP did not have: "Tap to click" for touchpads (on, unless turned off here) and the scrolling direction,
for touchpads and mice apart, in Windows and Linux programs alike. The other tabs show what was changed in Linux meanwhile. Taken from upstream win4wine
([plans/upstream-sync-2027-01-02.md](../plans/upstream-sync-2027-01-02.md)).

<img src="images/showcase/mouse-scrolling.png" alt="Mouse Properties, Scrolling tab: a group Touchpad with Tap to click and Reverse the scrolling direction, a group Mouse with Reverse the scrolling direction, and the note that these settings apply to Linux applications too" width="404" />

*EeePC, 2027-01-02 (repo e128d346, Wine up to U0137): the EeePC's touchpad.*

## Mouse pointer schemes

Control Panel » Mouse » **Pointers** offers XP's own pointer schemes from the CD (3D-Bronze, Conductor, Dinosaur, Hands,
Magnified, Old Fashioned, Variations, Windows Animated and the rest), installed from XP's ACCESSOR.INF. Taken from upstream win4wine (Wine 0241, [plans/upstream-sync-2026-12-13.md](../plans/upstream-sync-2026-12-13.md)).

<img src="images/showcase/pointer-schemes-list.png" alt="Mouse Properties, Pointers tab, the Scheme list open: (None), 3D-Bronze, 3D-White, Conductor, Dinosaur, Hands 1, Hands 2, Magnified, Old Fashioned, Variations, Windows Animated and Windows Default, each a system scheme" width="404" />

<img src="images/showcase/pointer-schemes-dinosaur.png" alt="Mouse Properties, Pointers tab with the Dinosaur scheme: a yellow arrow for Normal Select and dinosaurs for Working In Background and Busy" width="404" />

*EeePC, 2026-12-13 (repo d3a65e3).*

## Colour schemes reach open windows

Display Properties » Appearance: a new style or colour scheme now changes the windows that are already open at once, as on
XP, not only the ones opened afterwards; in Windows Classic style the title bars have XP's colour gradient. Here Notepad was
open before Windows Classic style with the Rose scheme was applied. Taken from upstream win4wine (Wine 0239 and 0240,
[plans/upstream-sync-2026-12-13.md](../plans/upstream-sync-2026-12-13.md)).

<img src="images/showcase/classic-scheme-running-window.png" alt="The desktop in Windows Classic style with the Rose colour scheme: Display Properties on its Appearance tab, an already open Notepad with a pink-grey frame and an inactive grey gradient caption, and the taskbar and Start button in the classic look" width="800" />

*EeePC, 2026-12-13 (repo d3a65e3).*

## XP's own Command Prompt

Accessories » **Command Prompt** (or Start » Run » `cmd`) runs XP's own `cmd.exe` from the CD instead of Wine's, with XP's
banner and `ver`. Its window looks as on XP: the classic grey frame that XP gives a console under Luna too, the shortcut's name
and icon in the caption and on the taskbar, and light grey text. Taken from upstream win4wine
([plans/accessories.md](../plans/accessories.md), "Command Prompt"; the window: [plans/upstream-sync-2026-12-26.md](../plans/upstream-sync-2026-12-26.md), C2).

<img src="images/showcase/command-prompt.png" alt="Command Prompt window with the classic grey frame, the C:\ icon and the title Command Prompt: ver says Microsoft Windows XP [Version 5.1.2600], lx uname -sr says Linux 7.3.4+deb13-amd64, and echo prints Grüße aus Köln" width="669" />

Maximized, it is as wide as its 80 columns and as high as the screen has room for, as on XP:

<img src="images/showcase/command-prompt-maximized.png" alt="The desktop with the maximized Command Prompt: at the top left, 80 columns wide and down to the taskbar, the desktop beside it, and its taskbar button with icon and name" width="800" />

*EeePC, 2026-12-31 (repo e01394ee).*

**Properties** in its menu opens XP's own pages, with the raster fonts from the CD, and **Edit** has Paste, Scroll and Find as well
([plans/upstream-sync-2027-01-02.md](../plans/upstream-sync-2027-01-02.md)):

<img src="images/showcase/command-prompt-properties.png" alt="Properties of the Command Prompt, Font page: Window Preview, the sizes 4 x 6 to 12 x 16 with 8 x 12 selected, Lucida Console and Raster Fonts, and the selected font Terminal with a listing of C:\WINDOWS" width="376" />

*EeePC, 2027-01-02 (repo e128d346).*

## XP's own Task Manager

**Ctrl+Alt+Del** opens XP's own Task Manager from the CD instead of Wine's. Its Applications page has the windows of Linux programs beside
those of Windows programs, and End Task works on both, with XP's End Program for one that does not answer. Taken from upstream win4wine, and
made cheaper for the EeePC ([plans/upstream-sync-2026-12-31.md](../plans/upstream-sync-2026-12-31.md), task 6).

<img src="images/showcase/task-manager-applications.png" alt="XP's Windows Task Manager, Applications: Untitled - Notepad and a Linux terminal, both Running" width="404" />

End Task on a Linux program that does not answer:

<img src="images/showcase/task-manager-end-program.png" alt="XP's End Program dialog for the Linux terminal, with its icon, End Now and Cancel" width="356" />

The Processes page lists the Linux processes too, with their user, memory and share of the processor, and Go To Process finds the program of a
Linux window. Performance and Networking show the whole computer.

<img src="images/showcase/task-manager-processes.png" alt="Processes, sorted by CPU: System Idle Process with 76, then taskmgr.exe, wineserver, xp-explorer.exe and Linux processes such as redshift and dbus-daemon" width="404" />

*EeePC, 2027-01-01 (repo 11042471).*

## Linux programs in the Command Prompt: lx

`lx` before its name runs a Linux program in XP's Command Prompt as if it belonged there: `cmd.exe` pipes to and from it, waits for it
and gets its exit code, and what is typed reaches it, with Ctrl+C and Ctrl+Z ([plans/lx.md](../plans/lx.md)).

<img src="images/showcase/lx.png" alt="Command Prompt window: ver says Microsoft Windows XP [Version 5.1.2600], lx grep PRETTY /etc/os-release says Debian GNU/Linux 13 (trixie), lx uname -r the kernel 7.3.4, lx grep finds the Intel Atom N550 in /proc/cpuinfo, and dir /b | lx sort -r lists a folder backwards" width="664" />

*EeePC, 2026-12-29 (repo 4239ab03).*

## Linux programs from Run and from .desktop files

**Start » Run** knows the Linux programs by name when Windows has none of that name. One without a window opens in a terminal, which stays open
until Enter is pressed ([architecture.md](architecture.md#linux-programs-from-run-and-from-desktop-files-xp-explorerhelperslinuxrunc-sessionlinux-appsc)):

<img src="images/showcase/run-linux.png" alt="The Run dialog with cat /etc/os-release typed into it, and behind it the terminal window that this opened, with an XP frame: PRETTY_NAME is Debian GNU/Linux 13 (trixie), and at the end Finished. Press Enter to close" width="520" />

A double click on a `.desktop` file starts its program. One that is neither executable nor of an installed program shows its command first:

<img src="images/showcase/desktop-file.png" alt="Message box Linux Application: btop.desktop is not marked as a program. If you did not make it yourself or do not trust where it comes from, do not start it. It runs: btop. Start it? Yes and No, with No as the default" width="684" />

*EeePC, 2026-12-31 (repo dd32fe24).*

## XP's settings applets set up Linux

Control Panel now holds XP's own Date and Time, Mouse, Keyboard, Power Options, Sounds and Audio Devices and System, and what
they change reaches the Linux system through the permission prompt: the clock and time zone, network time, the pointer and key
repeat, the monitor's off time and standby, the volume, the screen resolution and DPI kept across logons, and the computer's
name. A network connection's TCP/IP Properties set its NetworkManager profile. Taken from upstream win4wine
([plans/upstream-sync-2026-12-08.md](../plans/upstream-sync-2026-12-08.md); how it works: [architecture.md](architecture.md),
"XP's settings dialogs set up Linux").

<img src="images/showcase/settings-control-panel.png" alt="Control Panel in Classic View: Date and Time, Display, Keyboard, Mouse, Power Options, Sounds and Audio Devices, System and the other applets" width="800" />

*Bench, 2026-12-08 (branch sync-1208).*

<img src="images/showcase/settings-time-zone.png" alt="Date and Time Properties, Time Zone tab: (UTC+02:00) Helsinki, Kyiv, Riga, Sofia, Tallinn, Vilnius over XP's world map" width="404" /> <img src="images/showcase/settings-permission-timezone.png" alt="Administrator permission: Linux needs your permission to continue, Authentication is required to set the system timezone, Program busctl, Action Set system timezone, with user name and password" width="330" />

<img src="images/showcase/settings-internet-time.png" alt="Date and Time Properties, Internet Time tab: Automatically synchronize with time.windows.com, The time has been successfully synchronized" width="404" /> <img src="images/showcase/settings-power-options.png" alt="Power Options Properties with the Hibernate tab: the Home/Office Desk scheme's monitor, hard disk, standby and hibernate times, plugged in and on batteries" width="404" />

*EeePC, 2026-12-08 (repo 9c91ef7). Applying the time zone asks for the password through the permission prompt; Internet
Time is Linux's network time; the Hibernate tab is there because Linux can hibernate on this machine.*

## Add a network place

My Network Places » Network Tasks » **Add a network place** runs XP's own Add Network Place Wizard: it takes a share such as
`\\futro\mntguest`, suggests the name "mntguest on futro", creates the place in My Network Places, where it is listed under
Local Network, and opens it at Finish, after XP's password dialog when the share needs one
([plans/mshtml.md](../plans/mshtml.md)).

<img src="images/showcase/add-network-place-completing.png" alt="Add Network Place Wizard, Completing page: You have successfully created this network place: mntguest on futro, with Open this network place when I click Finish ticked" width="586" />

<img src="images/showcase/add-network-place-local-network.png" alt="My Network Places: mntguest on futro under Local Network; the computers futro and mainframe64, My Web Sites on MSN and two web pages under Unspecified" width="1024" />

*EeePC, 2026-12-08 (repo 0c11d7f).*

## Print pictures

Picture Tasks » **Print pictures** opens XP's own Photo Printing Wizard: it lists the CUPS printers, shows XP's layouts with a
print preview, and prints. Its layout page is HTML, so XP's Explorer now loads Internet Explorer 6's engine when a wizard asks
for it ([plans/mshtml.md](../plans/mshtml.md)).

<img src="images/showcase/print-pictures-layout.png" alt="Photo Printing Wizard, Layout Selection: Full Page Prints with full page fax and photo print, and a print preview of the rolling green hills picture" width="566" />

*Bench, 2026-12-08.*

## Accessories, games and the New menu

XP's own accessories and games are installed from the user's CD, with XP's Start menu items: Paint, Calculator, Notepad,
WordPad, Command Prompt, Character Map, Sound Recorder, Volume Control, HyperTerminal, Magnifier and On-Screen Keyboard under
Accessories, and FreeCell, Hearts, Minesweeper, Pinball, Solitaire and Spider Solitaire under Games
([plans/accessories.md](../plans/accessories.md)).

<img src="images/showcase/accessories-start-menu.png" alt="Start, All Programs, Accessories open: Accessibility, Communications, Entertainment, System Tools, Calculator, Command Prompt, Notepad, Paint, UXTerm (Linux), WordPad, XTerm (Linux)" width="410" />

<img src="images/showcase/accessories-pinball.png" alt="3D Pinball for Windows - Space Cadet and the Calculator side by side on the desktop" width="752" />

Right click → **New** on the desktop or in a folder offers what XP offers: Folder, Shortcut (XP's Create Shortcut wizard),
Bitmap Image, Briefcase, Compressed (zipped) Folder, Rich Text Document, Text Document, Wave Sound and WordPad Document. With
Office installed, its documents join them.

<img src="images/showcase/accessories-new-menu.png" alt="The desktop's context menu with New open: Folder, Shortcut, Bitmap Image, Briefcase, Compressed (zipped) Folder, Rich Text Document, Text Document, Wave Sound, Wordpad Document" width="345" />

**MIDI music plays**, through a software synth with XP's own General MIDI sounds (`gm.dls`), as XP's Wavetable SW Synth
did, for every program that plays MIDI. A double click on a MIDI file plays it in Media Player
([architecture.md](architecture.md#midi-xp-explorerhelperslunaticsynthc-wine-0207)).

<img src="images/showcase/accessories-midi.png" alt="Media Player playing PINBALL.MID, 8:26 long, over the Pinball folder, where PINBALL and PINBALL2 are MIDI Sequences" width="800" />

*Bench, 2026-12-02 (the commit that added this section).*

## Programs that do not answer

A Windows program that hangs no longer takes the desktop with it: the taskbar, the Start menu, Alt+Tab and the other windows go on
working. As on XP, after a few seconds a **ghost** takes the hung window's place, with "(Not Responding)" in its title and the
program's last picture, and it can be moved, minimized and closed. The program's taskbar button stays where it was.

<img src="images/showcase/hung-ghost.png" alt="The desktop with Notepad, an xterm and the window Photo Archive (Not Responding), whose taskbar button says the same" width="800" />

Closing it, with Alt+F4, "Close" on its taskbar button or End Task in Task Manager, brings up XP's own **End Program** dialog.
End Now ends the program; if it answers again first, its window comes back where the ghost was.

<img src="images/showcase/hung-end-program.png" alt="XP's End Program - Photo Archive dialog: This program is not responding, with the buttons End Now and Cancel, in front of the ghost" width="420" />

*Bench, 2026-12-02 (repo 01dabbb and the commit that added this section, Wine up to 0201), with the test program `tests/hung-window.c`.*

## Printers

Start → **Printers and Faxes** lists the printers of the Linux underneath (CUPS), with the default marked, and a printer added
or removed on the Linux side comes or goes within seconds. Windows programs print to them: what goes to `PDF` lands as a PDF
in the user's `PDF` folder ([plans/printers.md](../plans/printers.md)).

<img src="images/showcase/printers-folder.png" alt="XP's Printers and Faxes with the printers Laser and PDF, PDF marked as the default" width="800" />

<img src="images/showcase/printers-notepad.png" alt="Notepad's Print dialog with the printer PDF, status Ready, comment PDF file" width="570" />

*EeePC, 2026-12-02 (repo b5e4c9e with Wine up to 0199).*

A printer's **Properties** are XP's own, with its Printing Preferences, and **Print Test Page** comes out of the `PDF`
printer as the Windows XP Printer Test Page, in a PDF that the Linux underneath has made.

<img src="images/showcase/printers-properties.png" alt="XP's PDF Properties with the tabs General, Sharing, Ports, Advanced and Device Settings, and the buttons Printing Preferences and Print Test Page" width="405" />

<img src="images/showcase/printers-test-page.png" alt="The top of the PDF: the Windows logo, Windows XP Printer Test Page, a congratulation naming the printer PDF, and its driver and port settings, among them the port CUPS:PDF" width="661" />

*EeePC, 2026-12-02 (repo b5e4c9e with Wine up to 0199). The test page is the PDF that the Linux underneath made, drawn at 80 dpi.*

Double-click a printer and its **queue window** lists CUPS's jobs, with owner, size and time. The window follows CUPS by itself: a job
that is sent from the Linux side, or cancelled there, comes and goes within seconds, and the title and the Printer menu say whether
the printer is paused or printing.

<img src="images/showcase/printers-queue.png" alt="XP's queue window of the paused printer Laser, with three documents: Holiday letter and Meeting notes of cr, Invoice 1042 of root, and the status line '3 document(s) in queue'" width="568" />

*EeePC, 2026-12-02 (repo b5e4c9e with Wine up to 0199): a paused printer with three jobs, one of them root's.*

Its menus work, too: **Pause Printing**, **Resume Printing**, **Cancel All Documents**, and a document's **Pause**, **Resume** and
**Cancel** are done in CUPS, and the window shows the result a moment later. Restart is not something CUPS can do and says so.

<img src="images/showcase/printers-queue-pause.png" alt="XP's queue window of the paused printer Laser, with the document Holiday letter marked Paused" width="568" />

*EeePC, 2026-12-02 (repo b5e4c9e with Wine up to 0199): Pause on a document in XP, and CUPS holds the job.*

A printer is added with the Linux program, **Print Settings (Linux)** in the Start menu, in a frame of XP's: Add, Enter URI,
a driver, Apply. It asks for no password, and the open folder shows the new printer by itself; Delete in XP's folder removes it
again, and Print Settings follows.

<img src="images/showcase/printers-print-settings.png" alt="Print Settings (Linux) in an XP frame, listing the printers Generic-Text-Only and Laser, the toolbar with Add and Refresh" width="508" />

<img src="images/showcase/printers-added.png" alt="XP's Printers and Faxes with the new printer Generic-Text-Only beside Laser and PDF (the default), which Print Settings (Linux) has just added" width="800" />

*EeePC, 2026-12-02 (repo b5e4c9e with Wine up to 0199).*

## Administrator permission

When something on the Linux side needs administrator rights, the desktop fades to XP's grey and a dialog in XP's look says
which program wants to do what, and asks for an administrator's password: XP's keys, Luna's frame and our own night-blue
shield. It holds for XP's User Accounts, which asks once for its whole Add wizard, and for Linux programs that use polkit,
such as `systemctl` and `pkexec` ([plans/uac.md](../plans/uac.md)).

<img src="images/showcase/permission-prompt.png" alt="At the end of XP's Add New User wizard the desktop is grey behind the dialog Administrator permission: Linux needs your permission to continue, program User Accounts, a user name and an empty password box" width="800" />

*EeePC, 2026-12-01 (repo 02efa4c).*

## Private folders

**Make this folder private** on a folder's Sharing tab leaves only you with access, to the folder, to everything in it and
to what is added later. It holds for Linux programs and for visitors from the network, not only for Windows programs
([plans/acl-overhaul.md](../plans/acl-overhaul.md)).

<img src="images/showcase/private-tab.png" alt="XP's Sharing tab of the folder Private with Make this folder private ticked and the network sharing greyed" width="367" />

A folder inside a private one shows it as XP does, ticked and greyed.

<img src="images/showcase/private-inside.png" alt="The Sharing tab of Inner, a folder inside Private: the box ticked and greyed, because the folder is in another folder that is private" width="367" />

In a Linux terminal the folder is closed to everyone else:

<img src="images/showcase/private-ls.png" alt="ls -l in Holiday Photos: the pictures are readable by all, the folder Private is drwx------+" width="492" />

A visitor who opens the shared folder above it from a second computer sees the pictures and no Private, and opening it by
name is refused (`NT_STATUS_ACCESS_DENIED`):

```
  .                                   D        0  Mon Nov 30 13:52:08 2026
  ..                                  D        0  Mon Nov 30 13:52:08 2026
  beach.bmp                           N     6968  Mon Nov 30 13:52:08 2026
  palmtree.bmp                        N     6968  Mon Nov 30 13:52:08 2026
  airplane.bmp                        N     6968  Mon Nov 30 13:52:08 2026
```

*Pictures: EeePC, 2026-11-30 (repo 5f29807). The visitor's listing: bench, 2026-11-30 (repo 027a4ce).*

## User accounts

**User Accounts** in Control Panel, or `control userpasswords2` in Run, opens XP's accounts dialog: add and remove
accounts, change their full name and type, and reset their passwords. A new account is for sharing only: another computer opens the shared folders with it, and the logon
screen leaves it out ([plans/samba.md](../plans/samba.md)).

<img src="images/showcase/accounts-list.png" alt="XP's User Accounts dialog listing anna in Users and cr in Administrators, with Add, Remove, Properties and Reset Password" width="404" />

**Add...** is XP's wizard: a name, a password and the level of access.

<img src="images/showcase/accounts-add.png" alt="XP's Add New User wizard with the user name jdoe and the full name John Doe" width="468" />

*EeePC, 2026-11-29 (repo 8da5f42).*

In Control Panel it is the **User Accounts** category, and in Classic View the icon of the same name. Both, and the user
picture in the Start menu, open this dialog in place of XP's HTML panel, which is not built. Opened this way it has no
Advanced tab, whose buttons do nothing here.

<img src="images/showcase/accounts-control-panel.png" alt="Control Panel with its User Accounts category, and the User Accounts dialog it opened listing cr in Administrators, with the Users tab only" width="800" />

*EeePC, 2026-11-29 (repo 5a38e6a).*

## Sharing folders

A folder's **Properties** has XP's **Sharing** tab, also reached with "Sharing and Security..." on its menu: tick "Share
this folder on the network" and other computers can open it, and change its files only if you allow that
([plans/samba.md](../plans/samba.md)).

<img src="images/showcase/sharing-tab.png" alt="XP's Sharing tab of Holiday Photos with Share this folder on the network ticked and the share name Photos" width="366" />

A shared folder carries XP's hand.

<img src="images/showcase/sharing-hand.png" alt="A folder window where Holiday Photos has the hand of a shared folder under its icon" width="798" />

*Bench, with Samba in the session's container and a second computer opening the share, 2026-11-28 (repo b9a7017).*

The home folder, which is My Documents, cannot be shared: it holds keys and passwords. The folders in it can
([plans/acl-overhaul.md](../plans/acl-overhaul.md)).

<img src="images/showcase/sharing-home-refused.png" alt="XP's Sharing error: An error occurred while trying to share tester. Access denied. The shared resource was not created at this time." width="378" />

*Bench, sharing the home folder of the user `tester`, 2026-11-30 (repo 2759b20 with this change).*

## Browsing the network

**View workgroup computers** in My Network Places shows the computers on the network that share files, found as they
announce themselves ([plans/samba.md](../plans/samba.md)).

<img src="images/showcase/network-browse-workgroup.png" alt="XP's Workgroup folder with the computer Visitor's laptop (laptop)" width="798" />

A computer opens to its shared folders, here with the Folders tree from **Entire Network** down. `\\laptop` typed into Run
goes the same place, and a share that wants a password asks for it in XP's "Connect to" dialog.

<img src="images/showcase/network-browse-shares.png" alt="The folder \\laptop with the shares Public and Visitor, and the Folders tree Entire Network, Microsoft Windows Network, Workgroup, laptop" width="798" />

Each such computer also has a shortcut in My Network Places itself, beside the web pages and printers the network announces.

<img src="images/showcase/network-places-shortcuts.png" alt="My Network Places with a computer laptop, a printer and a web page" width="798" />

*Bench, with a Samba server in a second container (`tools/bench/bench.sh smb`), 2026-11-28 (repo 733dd09).*

## Network drives

XP's own **Map Network Drive** (Tools menu, or My Computer's context menu) connects a folder shared by another computer to a
drive letter, and **Disconnect Network Drive** takes it away ([plans/samba.md](../plans/samba.md)).

<img src="images/showcase/netdrive-map.png" alt="XP's Map Network Drive wizard with drive Y:, folder \\laptop\Public and Reconnect at logon ticked" width="448" />

A share with a password asks in XP's "Connect to" dialog.

<img src="images/showcase/netdrive-password.png" alt="XP's Connect to laptop dialog with a user name, a hidden password and Remember my password" width="616" />

The drive appears under **Network Drives**, and its pictures have thumbnails.

<img src="images/showcase/netdrive-computer.png" alt="My Computer with Public on 'laptop' (Y:) under Network Drives, with XP's network drive icon" width="800" />

<img src="images/showcase/netdrive-share.png" alt="The network drive's folder window with thumbnails of the shared pictures and XP's picture tasks" width="800" />

While the other computer is away the drive shows as disconnected, and opening it says so, as on XP.

<img src="images/showcase/netdrive-offline.png" alt="My Computer with a Disconnected Network Drive and the message that Y: could not be reconnected: bad network path" width="800" />

<img src="images/showcase/netdrive-disconnect.png" alt="XP's Disconnect Network Drives dialog listing Y: on \\laptop\Public" width="456" />

*Bench, with a Samba server in a second container (`tools/bench/bench.sh smb`), 2026-11-28 (repo 8c99399).*

## Folders on SFTP, WebDAV, FTP and NFS servers

XP's network windows open the files of servers that are not Windows computers ([plans/network-folders.md](../plans/network-folders.md)).
Those that announce themselves are in My Network Places as **Files on** and their name.

<img src="images/showcase/servers-places.png" alt="My Network Places with Files on nas over FTP, NFS, SFTP and WebDAV, the computer laptop and SSH on nas" width="798" />

**Entire Network** has a network for each protocol. XP itself had the Microsoft Windows Network and the Web Client Network, and NFS as an
extra from Microsoft; the other two are ours, built the same way.

<img src="images/showcase/servers-entire-network.png" alt="Entire Network with FTP Network, Microsoft Windows Network, NFS Network, SFTP Network and Web Client Network" width="798" />

An address typed into the address bar or Run, here `sftp://visitor@nas/srv/files`, opens the folder with thumbnails and picture tasks.

<img src="images/showcase/servers-folder.png" alt="A folder window on \\nas@SFTP\srv\files with thumbnails of pictures and XP's picture tasks" width="798" />

**Map Network Drive** takes the addresses too.

<img src="images/showcase/servers-map.png" alt="XP's Map Network Drive wizard with drive Y: and the folder sftp://visitor@nas/" width="447" />

A server that this computer does not know is asked about first, with No as the default.

<img src="images/showcase/servers-alert.png" alt="A Security Alert: this computer has not connected to nas before, the fingerprint of its key, and the question whether to trust it" width="600" />

The drives come back at the next logon, as those on Windows computers do.

<img src="images/showcase/servers-computer.png" alt="My Computer with five network drives, on WebDAV, SFTP, NFS, FTP and secure WebDAV folders of nas" width="798" />

*Bench, with the servers in a second container (`tools/bench/bench.sh files`), 2026-12-30 (repo 47c298a1).*

## Encrypted USB drives

Plugging in a LUKS-encrypted stick asks for its password, in XP's "Unlock Computer" layout. With the right one the stick
goes the way any other does: Removable Disk, Found New Hardware, AutoPlay ([plans/usb-drives.md](../plans/usb-drives.md)).
**Show password** shows what was typed before it is tried, which takes half a minute on the EeePC.

<img src="images/showcase/usb-unlock-drive.png" alt="XP-style Unlock Drive dialog with a key icon: This drive is protected with a password, a password field, a ticked Show password box, OK and Cancel" width="417" />

<img src="images/showcase/usb-unlock-wrong.png" alt="XP's Logon Failed message over the dialog: The password is incorrect. Please retype your password." width="647" />

A stick that was pulled out while a program was using it names it when it is back (here the stand-in stick, which has none).

<img src="images/showcase/usb-unlock-held.png" alt="A message over the dialog: This drive was pulled out while a program was using it, and cannot be opened again yet. Close that program, then try again." width="509" />

*Bench with a stand-in stick (`tools/bench/udisks-mock.py --luks`), 2026-12-27.*

## USB sticks and memory cards

Plugging in a stick gets XP's "Found New Hardware" the first time, a **Removable Disk** in My Computer, and the **Safely
Remove Hardware** icon in the notification area ([plans/usb-drives.md](../plans/usb-drives.md)).

<img src="images/showcase/usb-found-new-hardware.png" alt="XP's Found New Hardware balloon saying USB Mass Storage Device" width="330" />

<img src="images/showcase/usb-my-computer.png" alt="My Computer with HOLIDAY (D:) under Devices with Removable Storage" width="800" />

Then XP's **AutoPlay** asks what to do with it: a slideshow of the pictures, play the music, open the folder. A disc image
with an AutoRun starts its setup instead.

<img src="images/showcase/usb-autoplay.png" alt="XP's AutoPlay dialog for HOLIDAY (D:): View a slideshow of the images, Open folder to view files, Take no action" width="348" />

<img src="images/showcase/usb-safely-remove.png" alt="The menu of the Safely Remove Hardware icon: Safely remove USB Mass Storage Device - Drive(D:)" width="360" />

<img src="images/showcase/usb-safe-to-remove.png" alt="XP's Safe To Remove Hardware balloon" width="400" />

*Bench with a stand-in stick (`tools/bench/udisks-mock.py`), 2026-11-28; the balloons, with their shadows, 2026-12-01.*

## Floppy disks

A disk in a USB floppy drive opens as XP's **3½ Floppy (A:)** ([plans/floppy.md](../plans/floppy.md)).

<img src="images/showcase/floppy-my-computer.png" alt="My Computer with 3½ Floppy (A:) and XP's floppy drive icon under Devices with Removable Storage" width="800" />

The drive is there without a disk too, and opening it asks for one and goes on by itself once it is in:

<img src="images/showcase/floppy-insert-disk.png" alt="My Computer with XP's dialog Insert disk: Please insert a disk into drive A:" width="800" />

A new disk waits while a program still uses the last one, as its files would be damaged otherwise.

<img src="images/showcase/floppy-in-use.png" alt="Message: The disk in drive A: cannot be used yet. setup.exe is still using the disk that was in the drive before." width="620" />

**Format...** in A:'s menu is XP's own dialog, and it does format the disk, with progress and Cancel. Hard disks, sticks and the home folder are refused.

<img src="images/showcase/floppy-format.png" alt="XP's Format dialog for 3½ Floppy (A:): its warning that all data will be erased, and the progress bar while it formats" width="800" />

*Bench with a stand-in drive (`tools/bench/udisks-mock.py --floppy`), 2026-12-25; not yet seen with a real one.*

The image of a floppy disk needs no drive. It has an icon of its own, and a double click opens it as A:, write-protected:

<img src="images/showcase/floppy-image-files.png" alt="Folder window with three floppy disk images, each a page with a blue floppy disk in front" width="800" />

<img src="images/showcase/floppy-image-open.png" alt="The image opened as 3½ Floppy (A:), with three letters and a picture on it" width="800" />

*Bench, 2026-12-25; the images are made up.*

## Alt+F4 on the desktop

With the desktop active (clicked, or after the last window was closed), Alt+F4 opens XP's "Turn off computer", as on XP.

<img src="images/showcase/desktop-alt-f4.png" alt="XP's Turn off computer dialog with Stand By, Turn Off and Restart over the faded desktop" width="500" />

*EeePC, 2026-11-28 (repo 5805617).*

## The desktop on the EeePC

The whole desktop on the machine it is made for: an xterm with screenfetch on Debian 13, Excel 2002 from Office XP, XP's folder
window on `/usr/bin` with the Linux details, and Wine's About box, side by side on XP's taskbar. It is the README's main picture.

<img src="images/showcase/desktop-eeepc.png" alt="LunaticOS on the EeePC 1015PEM: screenfetch on Debian 13 in an xterm with an XP frame, Excel 2002, an XP folder window on /usr/bin with Linux permissions, and Wine's About box" width="800" />

*EeePC, 2026-11-27 (repo dc08256).*

## Open in Linux Terminal

The context menu of a folder's background opens a Linux terminal in that folder. The terminal gets an XP frame and a taskbar
button like any Windows program ([plans/linux-terminal.md](../plans/linux-terminal.md)).

<img src="images/showcase/linux-terminal-menu.png" alt="The context menu of /usr/bin's background with Open in Linux Terminal" width="624" />

<img src="images/showcase/linux-terminal.png" alt="An xterm with an XP Luna frame in /usr/bin, over the XP folder window" width="800" />

*Bench, 2026-11-27 (repo f21ec45).*

## Disc images

An `.iso` file has its own icon, and a double click mounts it as a CD drive; Eject takes it away again
([plans/iso-mount.md](../plans/iso-mount.md)). The icon is ours, drawn after the
[icon guide](../XP-Style%20Icon%20Guide.md).

<img src="images/showcase/iso-icon.png" alt="An .iso file named Office XP on the desktop, with a disc icon" width="110" />

*Bench, 2026-11-27 (repo f21ec45): the icon only, because the bench cannot mount (no UDisks2 or loop devices).*

## Linux columns

XP's folder windows show a Linux file's permissions, owner, group and path (the header's context menu adds them)
([plans/linux-columns.md](../plans/linux-columns.md)).

<img src="images/showcase/linux-columns.png" alt="XP Explorer on Z:\usr\bin in Details view with the Linux Permissions, Owner and Group columns" width="800" />

*Bench, 2026-11-27 (repo f21ec45).*

## Recycle Bin

Deleted files go to XP's Recycle Bin, from drive C: and from the home folder (drive H:), and can be restored or emptied for
good. The desktop icon shows whether it is empty, and its menu has Empty Recycle Bin
([plans/recycle-bin.md](../plans/recycle-bin.md)).

<img src="images/showcase/recycle-bin.png" alt="The Recycle Bin window in Details view, listing two deleted files with their original location and the date" width="800" />

<img src="images/showcase/recycle-bin-full.png" alt="The desktop's Recycle Bin icon, full" width="76" /> <img src="images/showcase/recycle-bin-empty.png" alt="The desktop's Recycle Bin icon, empty" width="76" /> <img src="images/showcase/recycle-bin-menu.png" alt="The Recycle Bin's context menu with Empty Recycle Bin" width="174" />

*EeePC, 2026-11-28 (repo 05e7ff0).*

## System Properties

My Computer's Properties (desktop icon, Start menu, and System Tasks » View system information) open XP's own System
Properties, with the CPU, memory and the account's name under "Registered to"
([plans/dead-ends.md](../plans/dead-ends.md)).

<img src="images/showcase/system-properties.png" alt="System Properties, General tab: Microsoft Windows XP Professional, Service Pack 3, registered to the account, with CPU and memory" width="420" />

*EeePC, 2027-01-02.*

## Network connections

My Network Places » Properties and Network Tasks » View network connections (and Control Panel's Network Connections) open
NetworkManager's connection editor, as a Linux window with an XP frame and a taskbar button. The wizards that XP builds
on Microsoft's services say "Not implemented yet" ([plans/dead-ends.md](../plans/dead-ends.md)).

<img src="images/showcase/network-connections.png" alt="My Network Places with NetworkManager's connection editor open in front of it" width="800" />

*Bench, 2026-12-06.*

## Help and Support

Help and Support in the Start menu, F1 and a folder's Help menu open LunaticOS's own Help and Support Center: what LunaticOS
is, the keyboard shortcuts, Linux programs, the Windows programs that run, sharing, USB sticks, printing and the known
problems, with tasks that open Control Panel. The pages are ours, shown by XP's own HTML application host and IE6's engine;
the icon is ours too, drawn after the [icon guide](../XP-Style%20Icon%20Guide.md) ([plan](../plans/p2-bugs.md), task 5).

<img src="images/showcase/help-start-page.png" alt="Help and Support Center with the LunaticOS banner, Back, Forward and Home, Pick a Help topic on the left, Ask for assistance, Pick a task and Did you know? on the right" width="800" />

<img src="images/showcase/help-keyboard.png" alt="The Keyboard shortcuts page of Help and Support: Win, Win+D, Win+E, Win+R, Win+L, Alt+Tab, Alt+F4, Ctrl+Alt+Del, Ctrl+Shift+Esc, F1 and the volume keys" width="640" />

*Bench, 2026-12-10.*

## Folder Options » View » Advanced settings

The list that XP's shell32.dll builds from its own registration (Files and Folders, Hidden files and folders, …) is
filled again, so "Show hidden files and folders" and the other rows are there ([plan](../plans/p2-bugs.md)).

<img src="images/showcase/folder-options-advanced.png" alt="Folder Options, View tab, with the Advanced settings list" width="500" />

*Bench, 2026-12-06.*

## Not pictured yet

These are built and on the EeePC, and still need their picture, best taken there: My Network Places with the home network's
devices ([plan](../plans/network-places.md)), the screen savers and the lock screen ([plan](../plans/screensaver-and-lock.md)),
Internet Explorer 6, Customize Notifications and the notification area's chevron, and the Start menu's Linux apps.
