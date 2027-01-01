# Plan: the EeePC's Wi-Fi in a crowded hall

Status (2027-01-01): **finished.** The patched driver, version 20261231 with all three fixes, is on the EeePC, in `next`, and public as
[winhistory/brcmsmac](https://github.com/winhistory/brcmsmac) 7.3.4.2. It slows down when frames get lost, and each frame gets its own retries ([measured](#the-patch-measured)).
**It does not cure what happened at the big event**, where the card mostly could not join any network: for that, D1 below is open, for the user to pick up. What is [left](#left) is small.

## The hardware and its driver

Broadcom BCM4313 (`14e4:4727`, AzureWave board `1a3b:2047`, external amplifier, shared with Bluetooth), **2.4 GHz only**. Driver
`brcmsmac`, kernel 7.3.4. `b43` refuses this chip (error -524), and Debian builds it without support for its radio (LCN).

## Findings

| What | How it was seen |
|---|---|
| Of 638 join frames in the journal (since 2026-11-23), 535 got **no result at all** from the driver before the kernel's timer (0.5 to 1.5 s) ran out, 77 were answered (39 of them after more than 0.2 s), 26 were refused quickly or acknowledged without an answer | kernel log with microseconds, gaps between the tries |
| The driver does report a frame that nobody acknowledges, after 7 to 44 ms. So a weak signal or an access point that does not answer is not the reason for the silence: the frames had not left the card | `tools/eeepc/wifi-acktest.py` |
| In a quiet place joining works: 11 of 11 in about 1.6 s, every result after 1 to 6 ms | `tools/eeepc/wifi-jointrace.sh`, `nmcli con up` |
| With one other device loading the channel (35 Mbit/s received) the median wait rises from 1.4 to 12 ms, the longest from 30–44 to 178 ms | `wifi-acktest.py` during the load, one run of 16 s |
| Bluetooth on or off makes no difference (idle, nothing connected) | six rounds in turns, retries and ping |

**Most likely cause (not proven):** the card waits for a free channel and finds none for longer than the join timer. A full hall was not
reproduced here. Whether another card would have got through at 2.4 GHz is open too: the USB stick joined there, but nearly always at 5 GHz.

## Bugs in the driver's source (7.3.4)

1. `ampdu.c`, `brcms_c_ampdu_dotxstatus_complete`: an aggregated frame that runs out of retries is reported after
   `ieee80211_tx_info_clear_status()`, so with 0 tries, and without `IEEE80211_TX_STAT_AMPDU`. `minstrel_ht_tx_status()` skips a report for either
   reason: the rate control never hears of lost frames. It affects speed after joining, not joining. **Fixed.**
2. `main.c`, `brcms_c_edcf_setparams`: the default priorities are numbered BE, BK, VI, VO, but `wme_ac2fifo[]` is VO, VI, BE, BK, so they go to the wrong
   queues. mac80211 sets them again when the interface opens, so it probably does no harm. **Fixed** too, without a difference to see.
3. `ampdu.c`, same function: when the driver gives up on a frame, `ini->txretry[index]` (sequence number modulo 64) keeps its count, so later frames with the same index have
   one try instead of several, until one is acknowledged. Found and **fixed** by crazycusti (pull request 1 at winhistory/brcmsmac), [measured](#the-third-fix-measured).

Looked at and not a fault: `ampdu_len = 1` (each frame is counted as 1 of 1; only the airtime estimate is off), MCS 23 in the FIFO table (no
underflows counted), the firmware watchdog (it never fired in the journal), power saving (off), the hotspot's advertised limit of 0 dBm.

## The patch, measured

`third_party/brcmsmac` ([ORIGIN.md](../third_party/brcmsmac/ORIGIN.md)), installed by `session/wifi-setup.c` through DKMS with `setup.sh --eeepc`, only for a BCM4313 and kernels 7.3.

[winhistory/brcmsmac](https://github.com/winhistory/brcmsmac) has the same three fixes for others: Linux's folders unchanged except for them, a DKMS package of its own
(`brcmsmac/7.3.4.2`) and the fixes as patches for Linux. Checked in a Debian 13 container: it installs, is refused for another kernel, can be removed, and its
code is the same as this folder's. A change here should go there too. Never install both: they replace the same module.

**When the connection gets worse** (UDP to the router as fast as it goes; from second 2 on, two test builds treated every frame faster than MCS 2 as not received; each
driver twice, in turns):

| | Rate reported | Lost |
|---|---|---|
| Linux's driver | stays at 72.2 Mbit/s for all 6 s | about half of the frames, in every second |
| Patched | about 20 Mbit/s after 1 to 2 s | about half in the first second, 6 to 10 % in the next, then none |

The loss was simulated in the driver; walking away from a real access point was not tried.

**With a good connection** nothing changes: 36.8 and 38.4 Mbit/s with Linux's driver, 40.9 and 36.3 with the patched one (5 s each, at −35 dBm, no
frame lost for good). TCP through the hotspot back to the development machine was about 6 Mbit/s with both.

**As built, on the EeePC** (2026-12-30): `wifi-setup` took 147 s there. The module that DKMS built loads, joined three times in 1.4 to 1.7 s, answered
60 of 60 pings to the router and sent 32 to 36 Mbit/s; the kernel log shows no errors. It came up by itself after a restart and after a suspend the same day.

## The third fix, measured

On the EeePC, 2026-12-30/31, connected to the user's phone at 2412 MHz (−53 to −68 dBm), `tools/eeepc/wifi-retrytest.sh 2`: every try missed for 0.4 s, then only each frame's first try for 1.3 s.

| Lost while only the first try is missed | Round 1 | Round 2 |
|---|---|---|
| Fixes 1 and 2 | 363 of 709 | 486 of 959 |
| All three | 1 of 836 | 0 of 1002 |

No errors in the kernel log. The pull request is merged, published as 7.3.4.2, and its author thanked there with these numbers. `third_party/brcmsmac` has the fix as version 20261231: it compiles to
the same code as the public one. **On the EeePC** since 2026-12-31, 00:31, by
`setup.sh` (the fourth deployment in [LOG.md](../tools/eeepc/LOG.md)), loaded by hand at 00:35. It connected to the phone by itself and stayed connected until the phone's Wi-Fi went away at 12:44.
Checked on 2027-01-01: `wifi-setup --check` passes, `dkms status` names only 20261231, the loaded driver is ours (`O`).

## Left

- **A restart with 20261231** has not happened yet. 20261230 came up by itself after one.
- **One kernel warning**, seen once (2026-12-31, 11:57): `UBSAN: shift-out-of-bounds in phy/phy_cmn.c:2196`, "shift exponent -1", in `wlc_phy_compute_dB`. When the measured power is exactly 1, it shifts by −1 to look at
  a second bit that is not there. The file is unchanged from Linux. The value goes only into the noise reading, and on x86 it comes out right (0). A fix would be one condition (`msb > 0` after the
  decrement); not made, the user can ask for it.
- **A new kernel series** needs the driver taken from it again ([ORIGIN.md](../third_party/brcmsmac/ORIGIN.md)); until then that kernel uses its own.
- No name servers on the cable after the Wi-Fi drops: the machine's network setup, not the driver (BUGS.md).

## D1: what to do for the event, where the card may not join at all?

| Option | What it means |
|---|---|
| **A 5 GHz USB stick** (recommended) | avoids the crowded band; the user's stick (`rtw88`) already worked there, and its firmware package is installed |
| The cable | the safest at a fixed table |
| Broadcom's own driver `wl` | in Debian's `non-free`, which is not switched on; it may not build for kernel 7.3, and has no WPA3 |

## Working on it

ssh over the direct cable, as the tests cut the Wi-Fi. Both ends need only a link-local address. On the development machine
NetworkManager otherwise gives up after 45 s without DHCP and takes the address away (and Yggdrasil with it): use a profile with
`ipv4.method link-local ipv6.method link-local`.
