# KeeWarden for the Noctalia bar

A key in the bar. Click it to search the open vault and copy a username, a password or a one-time code.

1. Copy this folder to `~/.local/share/noctalia/plugins/keewarden`.
2. Run `noctalia msg plugins enable shatyrko/keewarden`.
3. Add the widget to `~/.config/noctalia/config.toml`:

   ```toml
   [widget.keewarden]
   type = "shatyrko/keewarden:button"
   ```

   and `"keewarden"` to one of the lists `start`, `center` or `end` of the bar.
4. In KeeWarden choose Appearance > Widget. Without that the key stays hidden.

KeeWarden writes `~/.local/state/keewarden-bar.json` with its state and the name of the vault. Everything else goes over the
session bus (`org.keewarden.Bar`). The widget receives titles and usernames only: it asks for something to be copied, and
KeeWarden copies it and clears the clipboard after the time set in its settings.
