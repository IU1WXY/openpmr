# Pairing only on the same home network, a fixed rule (pair-near)
29 Dec 2026, branch `remote-link` (draft #487), from ed13299e7. No radio. The owner: "the pairing needs to happen first with the devices together in the same network", and "we can make device pairing mandatory on a home network. If that is the secure route".
## The rule (`app/link/src/near.rs`)
A key that isn't on the list gets past TLS only when a code is open **and** the device is near. Near means all of these:
- The other end's address is private or link-local IPv4 and lies in the subnet of the card its connection came in on. 100.64.0.0/10, public addresses and IPv6 (the app doesn't listen on it) are never near.
- That card is real. Linux: type 1, with a `device` in /sys (which a bridge, a container's card and a tap don't have), not point-to-point, no `tun_flags`, not a mobile modem. Windows: type 6 or 71, and marked as hardware.
- The other end is neither this computer's gateway nor this computer.
- What the system doesn't say counts as not near. On macOS nothing pairs: no build for it exists here.

Linux takes the card from the kernel's own record of the connection (`IP_PKTOPTIONS`), not from the address that was asked for: a VPN's far end that uses an address of the home network still came in on the VPN's card. Windows takes the card with the address that was asked for, and the way back must lie over the same card (`GetBestInterface`).
- **At home** (`remote.rs`): each connection gets its answer once, before TLS, and one of two TLS settings by it. A stranger from elsewhere hears the refusal every stranger hears, and uses up no try. A paired device that sends "pair" from elsewhere is closed unanswered, also without a try; its ordinary connection goes on from anywhere `lan()` takes, 100.64.0.0/10 included, as before.
- **At the device** (`road.rs`): it looks before it sends anything, so that the person hears why. This look is for the words; the home's is the one that counts.
- No setting, argument, environment word or build option reaches the rule. `nothing_turns_the_rule_off` and `no_setting_reaches_the_rule` fail when one is added.
## One computer, both ends
A finished connector and the finished app on one computer: **refused**, by the app, over 127.0.0.1 and over the computer's own network address. It is safe because the app never counts itself as near: a program that passes on a line from the internet would look just like that. The connector's own look lets 127.0.0.1 pass, since `run.py` and Dashboard's tests need it; the app at the other end still decides. The tests' home end takes 127.0.0.1 because it is a test program (`cfg(test)`), which no app or connector holds.
## What a person sees
- Device: "Both devices have to be on the same home network to pair. Put this device on the Wi-Fi or cable network of the computer at home, with no VPN in between, and type the address and the code its app shows there. If both are on it already, one of them may reach it through a virtual switch or a network bridge, as computers with virtual machines do: pairing needs a plain Wi-Fi or cable connection."
- Home, under the code, which stays good: "A device that is not on this home network asked to pair, and was refused. ..." with the same advice. After the code ran out it says so too.
- When only the home end finds the two apart, the device can't be told so without telling every stranger that a code is open: it says "The code was not taken", which names the home network now.
- The manual, the two pages' hints and the changelog say it too.
## Two changes the rule made necessary
- **The address shown at home** is the home network's, also with a VPN up. Before, it was the VPN's then, over which nothing can pair now.
- **A new address without a new pairing**: a device paired over the home network had no way in the app to use its private-network address afterwards. The same name, the new address and an empty code change it; the computer's certificate stays pinned. In the connector the `address` setting does that already.
## Choices to look at
- **A phone's hotspot** with both devices on it counts as the same network, by the rule itself. Wanted, in our view: the person holds both devices, and the code is still needed. The device that makes the hotspot can't be one of the two: it is the other's gateway.
- **"Home" is any network of a real card**, a café's Wi-Fi too. There the 8 digits, 3 tries and 5 minutes are the guard, as before.
- **A virtual switch or a bridge** (Hyper-V's external switch, a Linux `br0`) is refused though the devices are together. Windows' word on the card behind the switch could not be looked at: there is no Windows computer here. So the limit is in the words at both ends. The code is one place, `real`.
## Limits
- A VPN that ends in the router and puts the far device on the home network itself, with an address of it, looks like a device at home. So does one behind another box that puts its own address on what it passes in, when that box isn't the gateway.
- What Windows says of a card is Microsoft's documented mark, not tried on a Windows computer; whether every VPN driver there leaves the mark off is not known.
- Two computers with real cards, the case that must work, were not tried: this job had one computer. On made-up networks and over loopback it works.
