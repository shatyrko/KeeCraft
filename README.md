# KeeCraft

KeeCraft is a password manager for Linux. It keeps your logins, one-time codes, passkeys and SSH keys in an encrypted [KeePass](https://keepass.info) file (`.kdbx`) that you store where you want.

It has its own interface and is built on [KeePassXC](https://keepassxc.org): encryption, the file format and Auto-Type come from there. KeeCraft is a separate project, not made or endorsed by KeePassXC or KeePass.

There is also [KeeCraft for Mac](https://github.com/shatyrko/KeeCraft-mac), a separate program that opens the same files.

## What is different

- **Its own window.** Navigation, the list and the entry side by side, in a light and a dark theme, with settings, reports and dialogs in the same style.
- **Several vaults open at once.** Switch between unlocked vaults without typing the password again, or let the app lock a vault when you leave it.
- **Tray menu and bar widget.** Search and copy without opening the window. The widget is for the [Noctalia](share/noctalia/keecraft/README.md) bar.
- **Item templates** for cards, bank accounts, notes, Wi-Fi networks, identities and SSH keys.
- **The classic window is still there.** Switch to it in the settings.

## Build

[INSTALL.md](INSTALL.md) lists what is needed, the same as for KeePassXC. Then:

```bash
git clone https://github.com/shatyrko/KeeCraft-linux.git
cd KeeCraft-linux
./scripts/dev/configure.sh
cmake --build build
./build/src/keecraft
```

KeeCraft can be installed next to KeePassXC: it has its own settings and opens the same files. It works with the official [KeePassXC-Browser](https://github.com/keepassxreboot/keepassxc-browser) extension. That is why `keepassxc-cli`, `keepassxc-proxy` and the names of the browser connection stay as they are.

## Problems

Report them [here](https://github.com/shatyrko/KeeCraft-linux/issues), not to the KeePassXC developers. For a vulnerability see [SECURITY.md](SECURITY.md).

## Credits and license

- KeeCraft: Copyright © 2026 Oleksiy Shatyrko
- [KeePassXC](https://github.com/keepassxreboot/keepassxc): Copyright © 2016–2026 KeePassXC Team
- KeePassX: Copyright © 2010–2012 Felix Geyer and others
- [KeePassWM](https://github.com/wmdanor/keepasswm-desktop): Copyright © 2026 wmdanor

KeeCraft started from KeePassWM, wmdanor's modern take on KeePassXC. The design is new, but much of the code behind the interface comes from there. Thank you!

KeeCraft is free software under the GNU General Public License, version 2 or version 3, without any warranty. [COPYING](COPYING) lists the authors and the licenses of icons, fonts and other files. If you find it useful, consider [supporting KeePassXC](https://keepassxc.org/donate/).
