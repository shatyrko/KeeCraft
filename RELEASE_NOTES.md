# Release Notes

## 2.8.0-own.8

- **Fixed:** entries that were permanently deleted in one copy of a vault came back when it was merged with another copy.
- **Sync with Devices**, in the main menu: pair computers in the local network with a code that both show, see which copy of a vault is newer, and sync it. If both copies changed, the changes are shown before they are merged. A backup is made before a file is replaced.
- Sync is off until you choose Internal for a vault. Choose External if Syncthing or another program moves the file. KeeCraft uses TCP port 47823, and only while a vault is set to Internal or the Sync page is open.
- Sync is new and has only been tested between copies of KeeCraft on Linux. Keep your own backups.

## 2.8.0-own.7

- The app is now called **KeeCraft**. The program is `keecraft`, the app ID `io.github.shatyrko.KeeCraft` and the settings folder `~/.config/keecraft`. The first start of the AppImage copies the settings from `~/.config/keepasswm`, which stays as it was.
- With the built-in SSH agent, change `keepasswm-ssh-agent.sock` to `keecraft-ssh-agent.sock` in `~/.ssh/config` and in `SSH_AUTH_SOCK`.
- New window: settings, reports, tags, health lists, database settings, About and all dialogs have the look of the main window, in light and dark.
- The menu stays in the top left corner when the vault is locked.
- Several vaults can stay unlocked at once. Settings > Security has a switch to lock a vault when you leave it.
- Tray menu with search, and a widget for the Noctalia bar.
- Saved Wi-Fi passwords of the computer are shown under System Keyring.
- Unsaved changes are kept when the vault locks, and changes from the browser are no longer lost when the file reloads.
- Memory that held secrets is overwritten when it is freed.
- Check for Updates looks for new releases on GitHub. It never installs anything by itself.

KeeCraft is based on KeePassWM at commit `7329a4c`. Everything before that is in the [KeePassWM](https://github.com/wmdanor/keepasswm-desktop) and [KeePassXC](https://github.com/keepassxreboot/keepassxc) repositories.
