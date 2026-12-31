#!/bin/bash
# Starts the test build with its own settings and a made-up vault (password: demo).
# A second one, Work (same password), is there to try switching between vaults.
# "run.sh reset" puts the demo vaults and settings back to the start first.
here=$(cd "$(dirname "$0")" && pwd)
if [ "$1" = reset ]; then cp "$here/original.kdbx" "$here/Demo.kdbx"; cp "$here/work-original.kdbx" "$here/Work.kdbx"; rm -f "$here/settings.ini" "$here/local.ini"; fi
[ -f "$here/settings.ini" ] || printf '[GUI]\nInterface=modern\nApplicationTheme=dark\n' > "$here/settings.ini"
[ -f "$here/local.ini" ] || printf '[GUI]\nScalePercent=115\n' > "$here/local.ini"
[ -f "$here/Demo.kdbx" ] || cp "$here/original.kdbx" "$here/Demo.kdbx"
[ -f "$here/Work.kdbx" ] || cp "$here/work-original.kdbx" "$here/Work.kdbx"
# Both vaults are in the list of recent ones
if ! grep -q '^LastDatabases=.*Work\.kdbx' "$here/local.ini"; then
  sed -i '/^LastDatabases=/d' "$here/local.ini"
  grep -q '^\[General\]' "$here/local.ini" || sed -i '1i [General]' "$here/local.ini"
  sed -i "/^\[General\]/a LastDatabases=$here/Demo.kdbx, $here/Work.kdbx" "$here/local.ini"
fi
# Own temporary folder, so it runs next to the installed app instead of handing over to it
mkdir -p -m 700 "$here/tmp"; export TMPDIR="$here/tmp"
# The installed desktop file gives the window its name and icon in the taskbar and the switcher
# The package as it is released, with its own Qt (scripts/dev/test-package.sh builds it). "run.sh tags": a vault with 60 tags
vault="$here/Demo.kdbx"; [ "$1" = tags ] && vault="$here/Tags.kdbx"
[ -x "$here/../build-package/app/AppRun" ] || { echo "Build it first: scripts/dev/test-package.sh"; exit 1; }
exec "$here/../build-package/app/AppRun" --app-id io.github.shatyrko.KeeWarden --config "$here/settings.ini" --localconfig "$here/local.ini" "$vault"
