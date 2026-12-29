# Plan: an Exchange server for Outlook on the EeePC

Status (2026-12-29): **parked by the user.** Tasks 1 and 2 are done: the German Server 2003 is a working domain controller, shut down, with a copy of its disk.
Nothing was changed on the EeePC, this machine's network or the LAN. **To go on: task 3, and first where Exchange comes from** (section "Media": A, A2, B or C; A is suggested).

Goal: Outlook XP on the EeePC shows a real Exchange mailbox (mail, calendar, contacts, address list) at the event. The server is
Windows Server 2003 with Exchange 2003 in a VM on the development machine, on the same wired LAN as the EeePC.
[outlook.md](outlook.md) comes first: Outlook does not run without its fixes. Its D3 said "no mail server for now"; the user asked for this one later the same day.

## Media

The user's media, checked 2026-12-29 (where they are is not in Git):

- **German Server 2003 R2 Enterprise with SP1, 32-bit, CD 1**: bootable, used for the VM. Its CD 2 (the R2 add-ons) is not needed.
- A CD with Service Pack 2 for Server 2003, **English**: it cannot install Windows, and does not fit the German server.
- German Server 2008 R2 with SP1, 64-bit, also as an evaluation edition, which needs no key for a limited time.
- Exchange 2010: the first release, and SP2 as an installer. **No Exchange 2003 or 2007.**

Look into a disc image before using it: one that was called "Exchange 2003 Server Standard (Outlook Standard 2003)" held only the Outlook 2003 client. Product keys are the
user's own; none from the internet.

The ways to an Exchange:

- **A: Exchange 2007 SP3 as a trial** (suggested). It installs without a key, for 120 days, and Microsoft's documentation says that nothing stops working afterwards.
  It officially supports Outlook 2002, and runs on Server 2008 R2 (SP3 only; its later rollups are not needed): a new VM (64-bit, more memory). Not period-correct, but
  only the server's own screen shows it. **Open: the download.** Microsoft's page (`download/details.aspx?id=24111`) now leads to an error page, and the search found no other.
- **A2: Exchange 2010 as a trial**, on the same Server 2008 R2. Microsoft supports Outlook 2003 SP2 and later with it, not 2002. Whether 2002 connects all the same is not known.
- **B: Exchange Server 2003**, Standard or Enterprise, with its SP2 and a key of the user's own, onto the German server as it is. German fits best; English should work too.
- **C: Small Business Server 2003** with a key of the user's own. It has Exchange 2003, but brings its own Windows, so the VM is made anew from it.

## How it is built

`tools/exchange-vm.sh` (its head has the usage): plain QEMU, everything in `.local/exchange-vm` of the main checkout (so it outlives a worktree). An answer file on a virtual
floppy installs Windows with IIS, SMTP, NNTP, ASP.NET and DNS, and the first logon makes it the domain controller of `lunatic.local` (computer `EXCHANGE`).
The Administrator's password is random, in `.local/exchange-vm/password`; the product key is in `config/` there. Neither goes into Git.

The LAN: `sudo tools/exchange-vm.sh bridge` makes a macvtap interface on the wired card. It leaves this machine's own network as it is and needs
no libvirt, but this machine cannot reach the server over it (only its window), and it does not work over Wi-Fi.

## Tasks

| # | Task | Status |
|---|---|---|
| 1 | Install the server without questions | done 2026-12-29, about 7 minutes. The key was accepted; 30 days to activate |
| 2 | Domain controller and DNS; check after a restart; keep a copy of the disk from before Exchange | done 2026-12-29: after the restart DNS finds `exchange.lunatic.local`, SYSVOL and NETLOGON are shared, SMTP, NNTP and the web service run. Copy: `disk-before-exchange.qcow2`. The first try stopped: `netsh` refuses 127.0.0.1 as DNS address. The script now sets the server's own address; that was tried by hand, not yet from a new installation |
| 3 | Install Exchange 2003 and its SP2, two or three mailboxes with some mail and appointments | waits for A, B or C |
| 4 | On the LAN: `bridge` (the user, sudo), a fixed address that the router does not give out, the EeePC finds `EXCHANGE` by name | open |
| 5 | Outlook on the bench, then on the EeePC: Exchange profile, Inbox, address list, calendar | open. The user asked for it (2026-12-29), before parking the plan; needs tasks 3 and 4. The EeePC only with the user's go-ahead |
| 6 | For the event: how both machines are connected (a cable or a small switch), addresses without the router there | open |

## Risks

- **Outlook with Exchange has never been tried on our Wine.** It talks to the server with its own RPC over TCP, through `rpcrt4`, with an NTLM logon. Task 5 on the
  bench, as soon as the server is there, decides whether this works for the event. POP3, IMAP and SMTP of the same server are the way out.
- **Activation:** the German server wants to be activated within 30 days of 2026-12-29.
- **The server has no security updates.** Only on a LAN that the user trusts, and never reachable from the internet.
