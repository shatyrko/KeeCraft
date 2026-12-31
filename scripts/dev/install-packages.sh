#!/usr/bin/env bash
# install-packages.sh [package]: what Ubuntu 26.04 needs to build and test KeeWarden, with "package" also to pack the
# AppImage. The workflow and test-package.sh both use this, so that they build the same.
set -euo pipefail

packages=(
    build-essential cmake ninja-build ccache libbotan-3-dev libargon2-dev libminizip-dev zlib1g-dev libqrencode-dev
    libxi-dev libxkbcommon-dev libxtst-dev libpcsclite-dev libusb-1.0-0-dev libkeyutils-dev libreadline-dev
    qt6-base-dev qt6-base-dev-tools qt6-svg-dev qt6-svg-plugins qt6-tools-dev qt6-l10n-tools xvfb xauth
    qt6-base-private-dev qt6-pdf-dev libwayland-dev libwayland-bin pkg-config
)
if [[ "${1:-}" == package ]]; then
    packages+=(
        qt6-wayland libqt6wlshellintegration6 qt6-xdgdesktopportal-platformtheme qt6-image-formats-plugins
        patchelf squashfs-tools desktop-file-utils
    )
else
    packages+=(xclip xdotool dbus-x11 openssh-client)
fi

root=()
[[ "$(id -u)" -eq 0 ]] || root=(sudo)
"${root[@]}" apt-get update
"${root[@]}" env DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends "${packages[@]}"
