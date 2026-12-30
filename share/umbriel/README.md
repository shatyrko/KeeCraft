# Liquid glass on Umbriel

The Glass look (main menu > Appearance > Glass, dark theme) works on every Wayland desktop that can blur behind a
window (`ext-background-effect-v1`). On [Umbriel](https://github.com/noctalia-dev/umbriel) the window can also bend the
desktop along its edge, like a thick pane. That needs this shader and a few lines in your `~/.config/umbriel/umbriel.toml`.

Copy `keewarden-glass.glsl` to a folder of your choice and add, with the full path of the file:

```toml
[effects.preset.keewarden-glass]
kind = "backdrop"
shader = "/home/you/.config/umbriel/keewarden-glass.glsl"

[[window_rule]]
match.app_id = "^io[.]github[.]shatyrko[.]KeeWarden$"
backdrop_effect = "keewarden-glass"
blur_optimized = false
```

Umbriel paints black behind windows in full screen. To see the desktop through KeeWarden there too, switch that off. It
applies to all see-through windows:

```toml
[appearance]
opaque_fullscreen = false
```

Tested with Umbriel 1.1. The license of the adapted parts is in `LICENSE-liquid-glass.txt`.
