# Plan: Paint.NET 5.1, and the modern Windows classes it needs

Status (2026-12-23): **parked until LunaticOS is on Wine 12** (the user's decision, 2026-12-23: Wine 12 first, once it is released;
12.0-rc3 is the newest now). Nothing is built for it beyond the two fixes below. Task 1 is scoped (section "Task 1: what it takes"):
small, one patch in one DLL. Next, after the move to Wine 12: check whether its `dlls/coremessaging` has the queue by then (12.0-rc3 does
not, its `main.c`, `classes.idl` and test are the same as 11.0's), and whether it has any of `Windows.UI.Composition` (12.0-rc3: no); then task 1, on
the bench. The move is [wine-12.md](wine-12.md). No question is open.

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
`E_NOTIMPL`, and it registers no `Windows.System.DispatcherQueue`. Wine's master (12.0-rc3, 2026-12-23) has the same `main.c`, so there is
nothing to backport; a search of WineHQ's merge requests found no open one for the queue.

What Paint.NET 5.1.12 refers to, read from the type and member names in its assemblies' metadata (2026-12-23, nothing run or decompiled):

| Windows class | Members used | In Wine |
|---|---|---|
| `Windows.System.DispatcherQueue` | `GetForCurrentThread`, `TryEnqueue`, `HasThreadAccess`; no timer, no shutdown events | no: task 1 |
| `DispatcherQueueController` | made with `CreateDispatcherQueueController` (`FromAbi`), `ShutdownQueueAsync` | half: task 1 |
| `Windows.Graphics.Display.DisplayInformation` | `GetForMonitor`, `GetAdvancedColorInfo`, `AdvancedColorInfoChanged` | no. Probably not needed: Paint.NET has a class `DisplayInformationWin10` beside `DisplayInformationWin11v22H2`, and `GetForMonitor` needs Windows 11 build 22621. Wine reports 19045 for Windows 10 and 22000 for Windows 11. The Windows 10 class goes by its method names through `QueryDisplayConfig`, which Wine has, without the SDR white level (its reader is called `TryGet...`) |
| `Windows.UI.Composition` | `CompositorController`, `Compositor`, `SpriteVisual`, `DesktopWindowTarget`, a surface brush | no, and `CreateSwapChainForComposition` returns `E_NOTIMPL`: **the real risk**. Its controls have three kinds of swap chain, `LegacyBlt`, `Flip` and `CompositionFlip`; only the last should need it. Which one the canvas takes, and whether it falls back, only task 2 or 4 can tell |

## Task 1: what it takes

All in `dlls/coremessaging` (`main.c`, `classes.idl`, `Makefile.in` with `user32` added), one L patch:

1. A queue object with `IDispatcherQueue` and `IDispatcherQueue2`, agile, reference counted: a locked list for each priority (high,
   normal, low), and the ID of its thread.
2. `CreateDispatcherQueueController` for the current thread: makes the queue, a message-only window on that thread, and remembers the
   queue for the thread (TLS). `get_DispatcherQueue` returns it. What a second controller on the same thread gets on Windows is not
   known: Wine's test makes four in a row and expects `S_OK`.
3. `TryEnqueue` from any thread: adds the callback and posts a message to that window; the thread's own message loop (WinForms' here)
   then runs it. FALSE after the shutdown. No lock is held while a callback runs, since it may enqueue again.
4. `Windows.System.DispatcherQueue` registered in `classes.idl`, `GetForCurrentThread`: `S_OK` and NULL on a thread without a queue.
5. `ShutdownQueueAsync`: runs what is queued, then the `ShutdownCompleted` handlers, then completes. Today it completes on a pool thread
   without either.
6. A dedicated thread (`CreateOnDedicatedThread`, `DQTYPE_THREAD_DEDICATED`): Paint.NET does not refer to the first. It is the same queue
   with a thread and a loop of its own, and Wine's own test in `dlls/coremessaging/tests` covers it (now `todo_wine`), so it is worth
   doing for that check. `CreateTimer` can stay a stub.

Checks: a probe `tests/dispatcher-queue.c` (NULL without a controller; order by priority; enqueued from another thread, run on the
queue's; a callback that enqueues; FALSE after the shutdown), Wine's own test, then the installer. WineHQ verdict: likely `good`.
A registered class reaches an existing prefix only when Wine updates it, so check the registry key in the bench's prefix first.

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
