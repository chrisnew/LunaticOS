# IPX: network games against old PCs

A sheet for a table with a LunaticOS netbook and real Windows 9x machines. How it works and what was tested:
[plans/ipx.md](../plans/ipx.md).

**What you need:** LunaticOS set up with `scripts/setup.sh --ipx`, and a **network cable** from every machine to one switch
(or router). Not Wi-Fi. No internet, server or IP address is needed for IPX.

## 1. The Windows 95/98/ME machine

1. Control Panel → Network → Add → Protocol → Microsoft → **IPX/SPX-compatible Protocol**. Windows may ask for its CD.
2. In the list, select **IPX/SPX-compatible Protocol -> (the network card)**, not the one for the dial-up adapter.
   Properties → Advanced → **Frame Type** → **Ethernet 802.2**. Do not leave it on Auto.
3. Restart.

## 2. The netbook

Nothing to do: IPX is there from the start, on the network card that has the cable. To check, in a Linux terminal:

```sh
cat /proc/net/ipx/interface        # one line with the network card and 802.2
journalctl -u win4wine-ipx -n 5    # what the service did last
```

## 3. The game

- Both sides need the **same game in the same version** (its patches too).
- Age of Empires II: Multiplayer → **IPX Connection For DirectPlay** → one side creates a game, the other one sees and joins it.
- After plugging in a cable, wait about five seconds before looking for games.

## If they do not see each other

Work down the list.

1. **Cables:** do the lights at both network sockets and at the switch glow?
2. **Does anything arrive?** Run this on the netbook, then open the list of games on the old machine:

   ```sh
   sudo tcpdump -eni enp1s0 ipx      # enp1s0: the card from step 2; if missing: sudo apt install tcpdump
   ```

   Look for these words. (Lines for 802.2 begin with "802.3, length" as well: that does not count.)

   | It shows | Meaning |
   |---|---|
   | nothing | the cable or switch, or the old machine has no IPX yet (did it restart?) |
   | `IPX 802.2:` | the frame type is right; go on with 3 |
   | `IPX 802.3:` | the old machine uses 802.3: see below |
   | `NOV-ETHII`, without `SNAP` | it uses EtherII |
   | `SNAP` | it uses SNAP |

3. Let the **other side** create the game.
4. Take **TCP/IP** instead: choose "Internet TCP/IP Connection For DirectPlay" and leave the address empty, or type the other
   machine's address. This needs IP addresses. On a switch without a router, give every machine one by hand
   (`192.168.77.1`, `192.168.77.2` …, mask `255.255.255.0`), and on the netbook also a gateway (any other address
   of that range): without one, Linux does not send the game's search out.

## Another frame type

Every machine on the table must use the same one. On the netbook (`802.2`, `802.3`, `EtherII` or `SNAP`), in the checkout's folder:

```sh
sudo .local/bridge/ipx-setup --frame 802.3
```

It holds from then on, also after a restart. Leave and restart a game that is open.

## Turning it off

```sh
sudo systemctl stop win4wine-ipx                          # until the next start of the netbook
sudo .local/bridge/ipx-setup --undo                       # for good (setup.sh --ipx brings it back)
```

## What does not work

- Games that need **SPX** and not only IPX.
- Games that use an IPX socket number below 0x4000: Linux keeps those for root ("access denied"). None is known yet.
- IPX over Wi-Fi is untested, and many access points drop some frame types.
