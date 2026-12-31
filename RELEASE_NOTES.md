# Release Notes

## 2.11.1

- Menus open right beside the one before again. In the packages since 2.9.0 there was a gap between them.
- **Long menus scroll**: many tags or folders no longer run off the screen. This works with the wheel, a touchpad and the arrow keys.

## 2.11.0

- **The sidebar can be a narrow column of icons**: with F9, with Appearance > Narrow Sidebar, or by pulling its edge to the left. A button at its lower end leads back. The menu, the vault and the lock are one below the other then. Folders without an icon of their own show their first letter, all tags are behind one icon with a menu, and the name stands beside the pointer. All Items and Favorites stay in place while the other icons scroll.
- Simple look: every other entry in the list has a slightly different background. Appearance > Striped Rows switches it off.

## 2.10.0

- **A new icon**: a golden snake around a key, also in the tray and larger in "About".
- **The form of an entry is new**: title, username, password and URL come first. No more big fields for folder, type, tags and expiration.
- **Folder, type, tags and expiration are changed right on the page of the entry**, with a small button for each, and saved at once. Only a new entry has them in the form.
- The menus for folder, type and tags show the icons of the sidebar, your own ones too. Tags are ticked in a menu that stays open, and a new one is typed right there.
- Expiration is chosen in words, such as "In 90 days", or in a calendar.
- How strong a password is stands beside the word "Password", slim, and only while there is a password. A button shows the password in large type.
- The plus beside the URL opens a field for another website or app of the same login.
- Custom fields: the list and the form beside it are level, name and value are equally high, and the buttons to add and remove a field are above the list.
- **Attachments have a picture**: a small one of an image or of the first page of a PDF, beside it the name, the kind, the size and the buttons to view and save. Files with text show no picture, as they can hold codes or keys.
- **A new viewer for attachments**: images fit in and get larger with a click, a PDF shows all its pages. Files can be viewed while the entry is edited, too, also before they are saved.
- Earlier versions are in one line with the dates "Modified" and "Created", at the end of the entry, and open right there.
- The standard types, such as Secure Note, stay built-in when their fields are changed, and "Reset" brings the standard fields back.
- The system keyring can be turned off: Settings > Appearance > Sidebar. Then its passwords are not read at all.
- **Entries can be dragged** into a folder and onto a tag, also several at once. A small card goes along, and the line that takes the entry gets a frame.
- The password in large type and the QR code of a one-time password come up when they open and sink away when they close.
- An entry that expires within 30 days says so in a warm color.
- Custom fields come after the attachments.
- When something is missing in the form, the message stands right beside that field and goes away while you type.
- Auto-Type, browser and SSH agent open with a click on their title and say in plain words what they do.
- Only one question, not two, when an entry is still being changed and the vault is left: "Save" saves it for good.
- Copying shows in the lock for a moment, as a clipboard with a tick. The message with the countdown at the bottom is gone. So is the one that the database was saved, as the disk in the lock shows it.
- What you copied stays in the clipboard for 30 seconds instead of 10. Change it in Settings > Security > Clear.
- Glass: in the sidebar, the lists and the form of an entry, what scrolls out at the top goes on behind the controls there, more and more blurred, until it is gone.
- A circle beside the buttons shows how long a one-time password is still valid. The number of seconds is gone.
- One-time passwords: everything of the format fits in one line, with small minus and plus buttons for the numbers.
- The list of entries has more room: its name and number are only in the sidebar, and the button to sort is beside the search. Its menu has icons.
- The scroll bar of the entries lies beside the list, no longer on the selected entry.
- The looks Simple and Glass have icons that fit.
- Fixed: small gray corners in the light Glass look, most of all in full screen.
- Fixed: thin lines of the desktop shone through the window at a scale such as 115 %, for example while scrolling in the settings.
- Fixed: the list of entries fell behind when an arrow key was held.
- Glass: while an arrow key is held, the list and the selected row glide evenly.
- Fixed: in the sidebar the arrow keys got stuck at the title of a section.
- Fixed: round buttons were square in the compact view of the Simple look.
- Fixed: a part of the form flashed when it was opened.
- Fixed: "OK" was higher than "Cancel" beside it.
- Fixed: the password field changed its width with "Show" and "Hide".

## 2.9.0

- **Glass works in the light theme, too**, and in full screen the desktop still shines through (Umbriel needs `opaque_fullscreen = false`, see `share/umbriel`).
- **One line goes through everything at the top**: the vault, the search, the new button and the entry, which starts with its icon and its name, right above the fields. Its menu is a round button beside the name, the star one beside "Edit". The top stays the same while editing, and there a click on the icon changes it.
- **Menus have depth.** They cast a soft shadow, also on the menu before them, and fade in.
- Sections and folders of the sidebar slide open and shut.
- Notes and other long texts start as a small box that grows while you type, and scroll only when they get long.
- App passwords of the system keyring show the icon of their app when it is installed, and the selected one looks like in the list of entries.
- **The lock shows when the vault is being saved**: it turns into a green disk that fills up, then into a lock again.
- **Dialogs can be made larger and smaller** at the right and bottom edge. Small questions open inside of the window and look like the other dialogs.
- "Show Password in Large Type" opens inside of the window. Esc or the cross closes it.
- Secure notes use the whole width of the window. The menu of the text styles shows each one the way it looks.
- The page to unlock a vault is simpler: a round padlock opens it, and in Glass two doors slide apart.
- Switches are green when on, and warnings in the settings are quieter.
- Icons of entries without an empty border, thinner scroll bars, and a round button for new entries.
- The modern interface is always the default. Classic is only used when it was chosen in the settings.
- Fixed: cut off letters on some buttons, and lines left behind by a dialog that was moved.
- Fixed: the round buttons to choose one of several, such as Password and Passphrase in the generator, were cut off at the top and bottom.
- Fixed: Return now presses the preselected answer of a question. In some, such as deleting for good, that is "Cancel", but it pressed "Yes".
- Fixed: ticking a box in a secure note removed the custom fields of that note.
- Fixed: changed tags, "Clone with options" and moving an entry up or down were not saved automatically.
- Fixed: after answering "Save changes?", the space key could lock the vault.
- Fixed: starting the app with settings of its own left an empty settings file in the usual folder.

## 2.8.2

- **A second look: Glass.** The window becomes a dark pane of glass, and the desktop shines through. Choose it under Appearance in the main menu. It needs the dark theme and a Wayland desktop that can blur behind windows. The look so far is called Simple.
- On the Umbriel desktop, a shader and a few lines of configuration also bend the picture along the edge: see `share/umbriel`.
- **Dialogs can be moved over the main window.** Before, dragging the title of the settings moved all of KeeWarden.
- The lines between the columns are thinner.
- The choice between the classic and the modern interface is now in Settings > Appearance > Classic interface.
- About lists the people who wrote and translated KeePassXC, but no longer its donors.
- **The app is now called KeeWarden** (before: KeeCraft). The program is `keewarden`, the app ID `io.github.shatyrko.KeeWarden` and the settings folder `~/.config/keewarden`. The first start of the AppImage copies the settings, paired devices and recovery copies from the folders of KeeCraft, which stay as they were.
- The project moved to github.com/shatyrko/KeeWarden-linux. The old addresses still work.
- With the built-in SSH agent, change `keecraft-ssh-agent.sock` to `keewarden-ssh-agent.sock` in `~/.ssh/config` and in `SSH_AUTH_SOCK`.
- The Noctalia widget is now `shatyrko/keewarden`: install it again as its README says. If the desktop manages the Auto-Type shortcut, set it there again for KeeWarden.

## 2.8.1

- **Secure notes are pages of formatted text**: titles, lists, checklists, tables, quotes, code and links. Edit them in place, tick a checklist without opening the editor, search in a note, and export it as Markdown or PDF. An exported file is not encrypted. The note itself is stored as plain Markdown, so other KeePass apps can still read it.
- **Devices have a funny name and a picture**, such as Clever Panda, instead of the name of the computer. Get another one with a click, or type your own, on the Sync page.
- Versions are plain numbers from now on.
- **Sync works only while the vault is unlocked on both devices.** So every file that arrives is checked before it replaces anything: the right vault, the same password, and not damaged.
- Sync has been reviewed for security. A paired device that misbehaves can no longer push out the good backups, bring back an old version, replace a vault with another one, or send a file that uses up the memory. A stranger in the network can no longer block sync or pairing.
- Fixed: a possible crash when the connection ended at a bad moment, and changes that could get lost if a vault was saved at the moment of a sync.
- Fixed: Sync did nothing if there were unsaved changes and the page was still checking a device.
- Besides the last 10 backups of a synced vault, the first one of each day is kept for 30 days.
- Please update KeeCraft on all devices that sync with each other.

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
