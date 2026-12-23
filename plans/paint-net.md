# Plan: Paint.NET 5.1, and the modern Windows classes it needs

Status (2026-12-23): **parked** at the user's wish, who would like to see whether it can be made to work. Nothing is built for it beyond
the two fixes below. Next, when it is picked up: task 1, on the bench.

Goal: Paint.NET 5.1.12 installs and opens on LunaticOS, set to Windows 10 on the Compatibility tab. First on the bench, then on the
EeePC. It is a try, not a promise: stop where the stop conditions say, and write down how far it got.

## What is known

Found with the installer `paint.net.5.1.12.install.x64.exe` (.NET 9.0.13 inside), 2026-12-23, bench:

| Step | Result |
|---|---|
| The Windows version check | passes with Windows 10 on the tab (Wine L0017, L0018) |
| Direct2D loads | since 4ba35d0a (`d3dcompiler_47` is built) |
| A .NET program's own Direct2D effect | since Wine L0020 (d7036440) |
| The installer's window | **stops here**: COMException 0x80040154, "Class not registered" |

The stack at that point: `WinRT.ActivationFactory.Get` ← `Windows.System.DispatcherQueue` (static) ←
`PaintDotNet.Display.DisplayInformationImpl..ctor(GdiMonitor)` ← `DisplayInformation.CreateForMonitor`. Continue in the error box brings
the same error again.

What Wine 11.0 has: `include/windows.system.idl` declares `IDispatcherQueue`, `IDispatcherQueue2`, `IDispatcherQueueStatics` and
`IDispatcherQueueTimer`. `dlls/coremessaging` implements only the controller, as a stub: its `get_DispatcherQueue` returns
`E_NOTIMPL`, and it registers no `Windows.System.DispatcherQueue`. There is no DLL and no IDL for `Windows.Graphics.Display`, which
the name `DisplayInformationImpl` suggests comes next (a guess, not seen in a trace).

## Tasks

| # | Task | Status |
|---|---|---|
| 1 | `Windows.System.DispatcherQueue` in `dlls/coremessaging`: registered in `classes.idl`, `GetForCurrentThread` returns the queue of a thread that has a controller (else NULL), `TryEnqueue` runs the callback from the thread's message loop. A probe in `tests/` | open |
| 2 | Run the installer again and list every class and function it then stops at (`WINEDEBUG=+combase,err+all,fixme+all`); decide with the user whether to go on | open |
| 3 | What task 2 finds, one patch each | open |
| 4 | Install, start `paintdotnet.exe` (its own entry on the tab, Windows 10), draw, save a file | open |
| 5 | The EeePC: does it run without SSE4.1, SSE4.2 and POPCNT, how long does it take to start, does it fit in 2 GB | open |

**Stop conditions:** task 2 finds that it needs the modern compositor (`Windows.UI.Composition`, DirectComposition) for its window; or
task 5 ends with an illegal instruction. The second one would then wait for tasks 5 to 7 of
[compatibility-tab.md](compatibility-tab.md), which emulate those instructions.

It can be cheaper to do the start of task 5 first: the installer's .NET 9 already starts on the N550.

## How to try it

The installer is the user's download, `~/Downloads/paint.net.5.1.12.install.x64.zip` on the EeePC (5.2.1 is beside it, not tried).
Copy it from there; it does not go into Git. In the bench's prefix, set the installer to Windows 10 (`WIN10RTM` under
`HKCU\Software\win4wine\Compatibility`, the value named by its full path), and start it with `WINEDLLOVERRIDES=winedbg.exe=d`. The
error box shows after about 20 s, and its Details button gives the stack.
