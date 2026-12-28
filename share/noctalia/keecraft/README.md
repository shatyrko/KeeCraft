# KeeCraft for the Noctalia bar

A key in the bar. Click it to search the open vault and copy a username, a password or a one-time code.

1. Copy this folder to `~/.local/share/noctalia/plugins/keecraft`.
2. Run `noctalia msg plugins enable shatyrko/keecraft`.
3. Add the widget to `~/.config/noctalia/config.toml`:

   ```toml
   [widget.keecraft]
   type = "shatyrko/keecraft:button"
   ```

   and `"keecraft"` to one of the lists `start`, `center` or `end` of the bar.
4. In KeeCraft choose Appearance > Widget. Without that the key stays hidden.

KeeCraft writes `~/.local/state/keecraft-bar.json` with its state and the name of the vault. Everything else goes over the
session bus (`org.keecraft.Bar`). The widget receives titles and usernames only: it asks for something to be copied, and
KeeCraft copies it and clears the clipboard after the time set in its settings.
