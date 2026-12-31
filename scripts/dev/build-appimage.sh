#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"
BUILD_DIR="$REPO_ROOT/build"
OUTPUT=""
CACHE_DIR="/tmp/kpxc-appimage-cache"
SKIP_GUI_SMOKE=0
UNPACKED=""

APPIMAGETOOL_URL="https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage"
APPIMAGETOOL_SHA256="ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0"
RUNTIME_URL="https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64"
RUNTIME_SHA256="2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d"

while [[ $# -gt 0 ]]; do
    case "$1" in
    --build-dir)
        BUILD_DIR="$2"
        shift 2
        ;;
    --output)
        OUTPUT="$2"
        shift 2
        ;;
    --cache-dir)
        CACHE_DIR="$2"
        shift 2
        ;;
    --unpacked)
        UNPACKED="$2"
        shift 2
        ;;
    --skip-gui-smoke)
        SKIP_GUI_SMOKE=1
        shift
        ;;
    -h | --help)
        cat <<'EOF'
Usage: ./scripts/dev/build-appimage.sh [--build-dir <dir>] [--output <path>] [--cache-dir <dir>] [--skip-gui-smoke] [--unpacked <dir>]

Packages a built KeeWarden tree into a self-contained single-file x86_64
Type-2 AppImage with isolated io.github.shatyrko.KeeWarden desktop metadata,
Qt6 Wayland + XCB plugins, and pinned SHA-256-verified appimagetool/runtime.
With --unpacked the same files are only put into this new folder, to try them: start AppRun in it.
EOF
        exit 0
        ;;
    *)
        echo "Unknown argument: $1" >&2
        exit 2
        ;;
    esac
done

if [[ -z "$OUTPUT" ]]; then
    OUTPUT="$REPO_ROOT/KeeWarden-local-x86_64.AppImage"
fi
OUTPUT="$(realpath -m "$OUTPUT")"
BUILD_DIR="$(realpath "$BUILD_DIR")"

for tool in cmake patchelf curl sha256sum python3; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        echo "ERROR: required tool '$tool' not found." >&2
        exit 1
    fi
done

download_verified() {
    local url="$1"
    local expected_sha="$2"
    local dest="$3"
    if [[ -f "$dest" ]]; then
        if echo "${expected_sha}  ${dest}" | sha256sum -c - >/dev/null 2>&1; then
            return 0
        fi
        rm -f "$dest"
    fi
    mkdir -p "$(dirname "$dest")"
    local tmp="${dest}.tmp.$$"
    curl --fail --location --silent --show-error --proto '=https' --tlsv1.2 -o "$tmp" "$url"
    echo "${expected_sha}  ${tmp}" | sha256sum -c - >/dev/null
    mv -f "$tmp" "$dest"
}

if [[ -n "$UNPACKED" && -e "$UNPACKED" ]]; then
    echo "ERROR: '$UNPACKED' is already there." >&2
    exit 1
fi
if [[ -z "$UNPACKED" ]]; then
    mkdir -p "$CACHE_DIR"
    APPIMAGETOOL="$CACHE_DIR/appimagetool-1.9.1-x86_64.AppImage"
    RUNTIME="$CACHE_DIR/runtime-20251108-x86_64"
    download_verified "$APPIMAGETOOL_URL" "$APPIMAGETOOL_SHA256" "$APPIMAGETOOL"
    download_verified "$RUNTIME_URL" "$RUNTIME_SHA256" "$RUNTIME"
    chmod 0755 "$APPIMAGETOOL"
fi

WORK_DIR="$(mktemp -d)"
trap 'rm -rf "$WORK_DIR"' EXIT
APPDIR="$WORK_DIR/AppDir"
mkdir -p "$APPDIR/usr"

echo "Installing $BUILD_DIR into $APPDIR/usr..."
cmake --install "$BUILD_DIR" --prefix "$APPDIR/usr"

# The AppImage has its own menu entry below.
rm -f "$APPDIR/usr/share/applications/io.github.shatyrko.KeeWarden.desktop"
mkdir -p "$APPDIR/usr/share/applications" "$APPDIR/usr/share/icons/hicolor/scalable/apps"

cat >"$APPDIR/io.github.shatyrko.KeeWarden.desktop" <<'EOF'
[Desktop Entry]
Name=KeeWarden
GenericName=Password Manager
Comment=Password manager for KeePass vaults
Exec=AppRun %f
TryExec=AppRun
Icon=keewarden
StartupWMClass=io.github.shatyrko.KeeWarden
StartupNotify=true
Terminal=false
Type=Application
Version=1.5
Categories=Utility;Security;Qt;
MimeType=application/x-keepass2;
SingleMainWindow=true
X-GNOME-SingleWindow=true
Keywords=security;privacy;password-manager;yubikey;password;keepass;modern;
EOF

cp "$APPDIR/io.github.shatyrko.KeeWarden.desktop" "$APPDIR/usr/share/applications/io.github.shatyrko.KeeWarden.desktop"
if command -v desktop-file-validate >/dev/null 2>&1; then
    desktop-file-validate "$APPDIR/io.github.shatyrko.KeeWarden.desktop"
fi

ICON_SVG="$REPO_ROOT/share/icons/application/scalable/apps/keepassxc.svg"
cp "$ICON_SVG" "$APPDIR/keewarden.svg"
cp "$ICON_SVG" "$APPDIR/.DirIcon"
cp "$ICON_SVG" "$APPDIR/usr/share/icons/hicolor/scalable/apps/keewarden.svg"
for size in 16 22 24 32 48 64 128 256; do
    install -D -m 0644 "$REPO_ROOT/share/icons/application/${size}x${size}/apps/keepassxc.png" \
        "$APPDIR/usr/share/icons/hicolor/${size}x${size}/apps/keewarden.png"
done

install -m 0755 "$SCRIPT_DIR/appimage-modern-apprun.sh" "$APPDIR/AppRun"

# Bundle Qt6 plugins + qt.conf (no LD_LIBRARY_PATH exported at runtime).
QT_PLUGINS_DIR=""
if command -v qtpaths6 >/dev/null 2>&1; then
    QT_PLUGINS_DIR="$(qtpaths6 --query QT_INSTALL_PLUGINS 2>/dev/null || true)"
fi
if [[ -z "$QT_PLUGINS_DIR" || ! -d "$QT_PLUGINS_DIR" ]]; then
    for cand in /usr/lib/x86_64-linux-gnu/qt6/plugins /usr/lib64/qt6/plugins; do
        if [[ -d "$cand" ]]; then
            QT_PLUGINS_DIR="$cand"
            break
        fi
    done
fi
if [[ -z "$QT_PLUGINS_DIR" || ! -d "$QT_PLUGINS_DIR" ]]; then
    echo "ERROR: could not locate Qt6 plugins directory." >&2
    exit 1
fi

DEST_PLUGINS="$APPDIR/usr/lib/qt6/plugins"
copy_plugin_file() {
    local rel="$1"
    if [[ -f "$QT_PLUGINS_DIR/$rel" ]]; then
        mkdir -p "$DEST_PLUGINS/$(dirname "$rel")"
        cp -L "$QT_PLUGINS_DIR/$rel" "$DEST_PLUGINS/$rel"
    fi
}
copy_plugin_dir() {
    local rel="$1"
    if [[ -d "$QT_PLUGINS_DIR/$rel" ]]; then
        mkdir -p "$DEST_PLUGINS/$rel"
        find "$QT_PLUGINS_DIR/$rel" -maxdepth 1 -type f -name '*.so' -exec cp -L {} "$DEST_PLUGINS/$rel/" \;
    fi
}

for p in \
    platforms/libqxcb.so \
    platforms/libqwayland.so \
    platforms/libqwayland-generic.so \
    platforms/libqwayland-egl.so \
    platforms/libqoffscreen.so \
    platforms/libqminimal.so \
    platformthemes/libqxdgdesktopportal.so \
    iconengines/libqsvgicon.so \
    tls/libqopensslbackend.so; do
    copy_plugin_file "$p"
done
for d in \
    wayland-shell-integration \
    wayland-decoration-client \
    wayland-graphics-integration-client \
    platforminputcontexts \
    imageformats \
    xcbglintegrations; do
    copy_plugin_dir "$d"
done

# Without these the app still starts, but has no icons, no native Wayland or no desktop file dialogs.
for p in \
    platforms/libqxcb.so \
    platforms/libqwayland*.so \
    wayland-shell-integration/libxdg-shell.so \
    iconengines/libqsvgicon.so \
    imageformats/libqsvg.so \
    platformthemes/libqxdgdesktopportal.so \
    tls/libqopensslbackend.so; do
    if ! compgen -G "$DEST_PLUGINS/$p" >/dev/null; then
        echo "ERROR: Qt plugin '$p' was not found in $QT_PLUGINS_DIR." >&2
        exit 1
    fi
done

cat >"$APPDIR/usr/bin/qt.conf" <<'EOF'
[Paths]
Prefix = ..
Plugins = lib/qt6/plugins
EOF

# Recursively copy non-excluded shared libraries into usr/lib/ and patch RUNPATH.
mkdir -p "$APPDIR/usr/lib"
python3 - "$APPDIR" <<'PY'
import os
import re
import shutil
import subprocess
import sys

appdir = sys.argv[1]
usr_lib = os.path.join(appdir, "usr", "lib")

# Host system libraries excluded per AppImage best practices so host GPU/Wayland/glibc always match.
EXCLUDED_RE = re.compile(
    r"^(?:"
    r"ld-linux.*|"
    r"libc\.so\..*|"
    r"libm\.so\..*|"
    r"libdl\.so\..*|"
    r"librt\.so\..*|"
    r"libpthread\.so\..*|"
    r"libresolv\.so\..*|"
    r"libnss_.*\.so\..*|"
    r"libstdc\+\+\.so\..*|"
    r"libgcc_s\.so\..*|"
    r"libGL.*\.so\..*|"
    r"libEGL.*\.so\..*|"
    r"libOpenGL.*\.so\..*|"
    r"libdrm.*\.so\..*|"
    r"libgbm\.so\..*|"
    r"libvulkan.*\.so\..*|"
    r"libwayland-.*\.so\..*|"
    r"libX11.*\.so\..*|"
    r"libxcb\.so\..*|"
    r"libXext\.so\..*|"
    r"libXfixes\.so\..*|"
    r"libXi\.so\..*|"
    r"libXtst\.so\..*|"
    r"libXrender\.so\..*|"
    r"libXrandr\.so\..*|"
    r"libXcursor\.so\..*|"
    r"libXinerama\.so\..*|"
    r"libXdamage\.so\..*|"
    r"libXcomposite\.so\..*|"
    r"libfontconfig\.so\..*|"
    r"libfreetype\.so\..*|"
    r"libexpat\.so\..*|"
    r"libdbus-1\.so\..*|"
    r"libuuid\.so\..*|"
    r"libz\.so\..*|"
    r"libgpg-error\.so\..*|"
    r"libgcrypt\.so\..*|"
    r"libsystemd\.so\..*|"
    r"libudev\.so\..*|"
    r"libgmp\.so\..*|"
    r"libcom_err\.so\..*|"
    r"libk5crypto\.so\..*|"
    r"libkrb5\.so\..*|"
    r"libkrb5support\.so\..*|"
    r"libgssapi_krb5\.so\..*|"
    r"libpcsclite\.so\..*|"
    r"libusb-1\.0\.so\..*|"
    r"libasound\.so\..*|"
    r"libpipewire-.*\.so\..*|"
    r"libthai\.so\..*|"
    r"libharfbuzz\.so\..*"
    r")$"
)

def parse_ldd(path: str) -> list[tuple[str, str]]:
    proc = subprocess.run(["ldd", path], capture_output=True, text=True, check=False)
    out = []
    for line in proc.stdout.splitlines():
        m = re.match(r"^\s*(\S+)\s*=>\s*(\S+)\s+\(", line)
        if m:
            soname, resolved = m.group(1), m.group(2)
            if resolved.startswith("/") and os.path.isfile(resolved):
                out.append((soname, resolved))
    return out

queue = []
bin_dir = os.path.join(appdir, "usr", "bin")
for name in sorted(os.listdir(bin_dir)):
    p = os.path.join(bin_dir, name)
    if os.path.isfile(p) and os.access(p, os.X_OK) and name != "qt.conf":
        queue.append(p)

for root, _, files in os.walk(usr_lib):
    for f in sorted(files):
        if ".so" in f:
            p = os.path.join(root, f)
            if os.path.isfile(p):
                queue.append(p)

seen_scanned = set()
copied = set(os.listdir(usr_lib))
while queue:
    item = queue.pop(0)
    if item in seen_scanned:
        continue
    seen_scanned.add(item)
    for soname, resolved in parse_ldd(item):
        if EXCLUDED_RE.match(soname):
            continue
        dest = os.path.join(usr_lib, soname)
        if soname not in copied and not os.path.exists(dest):
            shutil.copy2(resolved, dest)
            os.chmod(dest, 0o755)
            copied.add(soname)
            queue.append(dest)

# Patch RUNPATH cleanly so AppRun never exports LD_LIBRARY_PATH to host subprocesses.
for name in sorted(os.listdir(bin_dir)):
    p = os.path.join(bin_dir, name)
    if os.path.isfile(p) and os.access(p, os.X_OK) and name != "qt.conf":
        subprocess.run(["patchelf", "--force-rpath", "--set-rpath", "$ORIGIN/../lib", p], check=True)

for name in sorted(os.listdir(usr_lib)):
    p = os.path.join(usr_lib, name)
    if os.path.isfile(p) and ".so" in name:
        subprocess.run(["patchelf", "--force-rpath", "--set-rpath", "$ORIGIN", p], check=True)

plugins_root = os.path.join(usr_lib, "qt6", "plugins")
if os.path.isdir(plugins_root):
    for root, _, files in os.walk(plugins_root):
        for f in sorted(files):
            if f.endswith(".so"):
                p = os.path.join(root, f)
                subprocess.run(["patchelf", "--force-rpath", "--set-rpath", "$ORIGIN/../../..", p], check=True)

kpxc_plugin_dir = os.path.join(usr_lib, "keepassxc")
if os.path.isdir(kpxc_plugin_dir):
    for f in sorted(os.listdir(kpxc_plugin_dir)):
        if ".so" in f:
            p = os.path.join(kpxc_plugin_dir, f)
            if os.path.isfile(p):
                subprocess.run(["patchelf", "--force-rpath", "--set-rpath", "$ORIGIN/..", p], check=True)

# Kerberos libraries share a private, versioned ABI. Mixing bundled and host copies breaks startup on other distros.
mixed = sorted(n for n in os.listdir(usr_lib) if re.match(r"lib(krb5|k5crypto|gssapi_krb5|com_err)", n))
if mixed:
    sys.exit(f"ERROR: Kerberos libraries must come from the host, but these were bundled: {', '.join(mixed)}")

print(f"Bundled {len([n for n in os.listdir(usr_lib) if '.so' in n])} shared libraries into usr/lib/.")
PY

"$SCRIPT_DIR/check-package-qt.sh" "$APPDIR"

# Firefox starts the AppImage with <manifest path> <extension ID> and Chromium with <extension origin>, which must reach the proxy and not the GUI.
STUB_DIR="$WORK_DIR/launcher-test"
mkdir -p "$STUB_DIR/usr/bin"
printf '#!/bin/sh\necho proxy\n' >"$STUB_DIR/usr/bin/keepassxc-proxy"
printf '#!/bin/sh\necho gui\n' >"$STUB_DIR/usr/bin/keewarden"
chmod 0755 "$STUB_DIR/usr/bin/keepassxc-proxy" "$STUB_DIR/usr/bin/keewarden"
for browser_args in \
    "/path/to/native-host.json keepassxc-browser@keepassxc.org" \
    "chrome-extension://mmcienfgemainnfncakgjkfbjjnihbnh/"; do
    read -ra launch_args <<<"$browser_args"
    target="$(env -u CHROME_WRAPPER -u MOZ_LAUNCHED_CHILD -u ARGV0 -u XDG_RUNTIME_DIR \
        HOME="$STUB_DIR" XDG_CONFIG_HOME="$STUB_DIR" APPDIR="$STUB_DIR" \
        "$APPDIR/AppRun" "${launch_args[@]}")"
    if [[ "$target" != "proxy" ]]; then
        echo "ERROR: AppRun sent '$browser_args' to '$target' instead of the proxy." >&2
        exit 1
    fi
done
echo "OK [launcher]: browser extensions reach the proxy."

# The first start copies the settings and paired devices from before the app was renamed. Later starts must not copy them again.
run_launcher_stub() {
    env -u CHROME_WRAPPER -u MOZ_LAUNCHED_CHILD -u ARGV0 -u XDG_RUNTIME_DIR HOME="$STUB_DIR" \
        XDG_CONFIG_HOME="$STUB_DIR/$1/config" XDG_DATA_HOME="$STUB_DIR/$1/data" APPDIR="$STUB_DIR" "$APPDIR/AppRun" >/dev/null
}
for old_name in keecraft keepasswm; do
    old_config="$STUB_DIR/$old_name/config/$old_name"
    new_config="$STUB_DIR/$old_name/config/keewarden"
    old_data="$STUB_DIR/$old_name/data/$old_name"
    new_data="$STUB_DIR/$old_name/data/keewarden"
    mkdir -p "$old_config/wordlists" "$old_data/sync"
    chmod 0700 "$old_data/sync"
    echo "old settings" >"$old_config/keepassxc.ini"
    echo "words" >"$old_config/wordlists/custom.txt"
    echo "old key" >"$old_data/sync/device.key"
    chmod 0600 "$old_data/sync/device.key"
    run_launcher_stub "$old_name"
    if ! diff -r "$old_config" "$new_config" || ! diff -r "$old_data" "$new_data" \
        || [[ "$(stat -c %a "$new_data/sync" "$new_data/sync/device.key" | xargs)" != "700 600" ]]; then
        echo "ERROR: AppRun did not copy everything from $old_name." >&2
        exit 1
    fi
    echo "new settings" >"$new_config/keepassxc.ini"
    echo "new key" >"$new_data/sync/device.key"
    run_launcher_stub "$old_name"
    if [[ "$(cat "$new_config/keepassxc.ini" "$new_data/sync/device.key" | xargs)" != "new settings new key" ]] \
        || [[ "$(cat "$old_config/keepassxc.ini" "$old_data/sync/device.key" | xargs)" != "old settings old key" ]]; then
        echo "ERROR: AppRun changed something that was already in use." >&2
        exit 1
    fi
done
# Someone who had both keeps the newer one
mkdir -p "$STUB_DIR/both/config/keecraft" "$STUB_DIR/both/config/keepasswm"
echo "newer" >"$STUB_DIR/both/config/keecraft/keepassxc.ini"
echo "older" >"$STUB_DIR/both/config/keepasswm/keepassxc.ini"
run_launcher_stub both
if [[ "$(cat "$STUB_DIR/both/config/keewarden/keepassxc.ini")" != "newer" ]]; then
    echo "ERROR: AppRun did not prefer the newer settings." >&2
    exit 1
fi
echo "OK [launcher]: settings and paired devices from before the rename are copied once."

if [[ -n "$UNPACKED" ]]; then
    mkdir -p "$(dirname "$UNPACKED")"
    cp -a "$APPDIR" "$UNPACKED"
    echo "Unpacked package: $UNPACKED/AppRun"
    exit 0
fi

mkdir -p "$(dirname "$OUTPUT")"
rm -f "$OUTPUT"
APPIMAGE_EXTRACT_AND_RUN=1 ARCH=x86_64 "$APPIMAGETOOL" --no-appstream --runtime-file "$RUNTIME" "$APPDIR" "$OUTPUT"
chmod 0755 "$OUTPUT"

# Verify ELF + AppImage Type-2 magic bytes.
python3 - "$OUTPUT" <<'PY'
import sys
with open(sys.argv[1], "rb") as fh:
    hdr = fh.read(16)
assert len(hdr) >= 11 and hdr[:4] == b"\x7fELF" and hdr[8:11] == b"AI\x02", f"Invalid AppImage header: {hdr!r}"
print("OK [header]: ELF + AppImage Type-2 magic verified.")
PY

echo "Smoke testing CLI via APPIMAGE_EXTRACT_AND_RUN=1..."
APPIMAGE_EXTRACT_AND_RUN=1 "$OUTPUT" cli --version

if [[ "$SKIP_GUI_SMOKE" -eq 0 ]] && command -v xvfb-run >/dev/null 2>&1; then
    echo "Smoke testing Modern GUI launch under Xvfb..."
    SMOKE_DIR="$(mktemp -d)"
    mkdir -p "$SMOKE_DIR/home" "$SMOKE_DIR/cfg" "$SMOKE_DIR/run" "$SMOKE_DIR/tmp"
    chmod 700 "$SMOKE_DIR/run"
    set +e
    APPIMAGE_EXTRACT_AND_RUN=1 \
        HOME="$SMOKE_DIR/home" \
        XDG_CONFIG_HOME="$SMOKE_DIR/cfg" \
        XDG_RUNTIME_DIR="$SMOKE_DIR/run" \
        TMPDIR="$SMOKE_DIR/tmp" \
        timeout -s TERM 4s \
        xvfb-run -a --server-args="-screen 0 1280x800x24" "$OUTPUT" >"$SMOKE_DIR/out.log" 2>"$SMOKE_DIR/err.log"
    rc=$?
    set -e
    # The app still saves its settings while it closes, so let it finish before its folder is removed.
    # It is unpacked inside SMOKE_DIR, which makes its processes easy to recognise.
    for _ in $(seq 100); do
        pgrep -f "$SMOKE_DIR" >/dev/null || break
        sleep 0.1
    done
    if pgrep -f "$SMOKE_DIR" >/dev/null; then
        echo "ERROR: the app did not close within 10 seconds" >&2
        pgrep -af "$SMOKE_DIR" >&2 || true
        exit 1
    fi
    if [[ "$rc" -ne 124 && "$rc" -ne 143 && "$rc" -ne 0 ]]; then
        echo "ERROR: AppImage GUI smoke test failed with exit code $rc" >&2
        cat "$SMOKE_DIR/err.log" >&2
        rm -rf "$SMOKE_DIR"
        exit 1
    fi
    rm -rf "$SMOKE_DIR"
    echo "OK [gui smoke]: AppImage launched cleanly under Xvfb."
fi

echo "Built verified AppImage: $OUTPUT"
