# The driver for the Eee PC's Wi-Fi, with three fixes

Linux's `brcmsmac` (Broadcom BCM4313 and relatives), from Linux 7.3.4,
<https://git.kernel.org/pub/scm/linux/kernel/git/stable/linux.git>, `drivers/net/wireless/broadcom/brcm80211/`: the folder `brcmsmac` here, and `include`.
The licence stands at the top of each file. `dkms.conf` and this file are ours. Changed, each marked "LunaticOS" where it is code:

- **`ampdu.c`: a lost frame counts.** A frame that ran out of tries was reported with 0 tries and without
  `IEEE80211_TX_STAT_AMPDU`, and the rate control (minstrel_ht) skips such a report. So when the connection got worse it stayed at the fastest
  rate and went on losing frames. Now the tries are kept and the flag is set.
- **`ampdu.c`: each frame gets its own tries.** The driver counts the tries per sequence number modulo 64 and left the count behind when it gave up on a frame, so a later
  frame with the same count had only one try. Now it starts at 0 again. By crazycusti, from pull request 1 at <https://github.com/winhistory/brcmsmac>, where all three fixes are
  published: a change here goes there too. Never install both, they replace the same module.
- **`main.c`: the priorities at the start go to the right queues.** The table of defaults is in the order of the standard (best effort
  first), the function that takes them expects mac80211's (voice first). mac80211 normally sets them again soon after.
- **`Makefile`**: built outside the kernel, without the LED support (off in Debian's kernel; `led.c` is left out).

`scripts/setup.sh --eeepc` installs it with DKMS on a computer that has a BCM4313 ([plans/wifi.md](../../plans/wifi.md) has the measurements). After a
change here, raise `PACKAGE_VERSION`.

**A new kernel series** has to be added to `BUILD_EXCLUSIVE_KERNEL` by hand: take the driver from that series, make the changes again, and
check that it builds. When Linux itself has the fix, this folder can go.
