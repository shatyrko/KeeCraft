#!/usr/bin/env bash
# check-package-qt.sh <unpacked AppImage>: the package has the Qt it was tested with, and the app asks nothing of it
# that this version does not know. Qt says nothing about an unknown property: the menus of 2.9.0 to 2.11.0 stood apart
# only in the package, as the Qt on the developer's computer was newer.
set -euo pipefail

# Change this only together with a look at the finished package on a Wayland desktop.
EXPECTED_QT="6.10.2"

APPDIR="$1"
LIB="$APPDIR/usr/lib"

found="$(grep -aoE 'Qt [0-9]+\.[0-9]+\.[0-9]+ \(' "$LIB/libQt6Core.so.6" | head -n 1 | grep -oE '[0-9.]+' || true)"
if [[ "$found" != "$EXPECTED_QT" ]]; then
    echo "ERROR: the package has Qt '${found:-unknown}' and not $EXPECTED_QT. Check the finished package, then change EXPECTED_QT in $0." >&2
    exit 1
fi

missing=0
while read -r property; do
    if ! grep -rqaF --include='*.so*' "$property" "$LIB"; then
        echo "ERROR: the app uses '$property', which Qt $found in the package does not know." >&2
        missing=1
    fi
done < <(grep -aoE '_q_[A-Za-z]+' "$APPDIR/usr/bin/keewarden" | sort -u)
[[ "$missing" -eq 0 ]] || exit 1
echo "OK [qt]: Qt $found, and it knows everything that the app asks for."
