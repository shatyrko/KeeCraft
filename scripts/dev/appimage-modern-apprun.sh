#!/usr/bin/env bash
set -euo pipefail

APPDIR="${APPDIR:-$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)}"
export PATH="${APPDIR}/usr/bin:${PATH}"

# Clear host Qt plugin overrides so bundled Qt6 plugins always match bundled libQt6*.
unset QT_PLUGIN_PATH QT_QPA_PLATFORM_PLUGIN_PATH QML2_IMPORT_PATH

if [[ -z "${SSL_CERT_FILE:-}" ]]; then
    for ca in \
        /etc/ssl/certs/ca-certificates.crt \
        /etc/pki/tls/certs/ca-bundle.crt \
        /etc/ssl/ca-bundle.pem \
        /etc/ssl/certs/ca-bundle.crt; do
        if [[ -f "$ca" ]]; then
            export SSL_CERT_FILE="$ca"
            break
        fi
    done
fi

base_argv0="$(basename "${ARGV0:-$0}")"
if [[ "${1:-}" == "cli" ]] || [[ "$base_argv0" == "keepassxc-cli" ]] || [[ "$base_argv0" == "keepassxc-cli.AppImage" ]]; then
    [[ "${1:-}" == "cli" ]] && shift
    exec "${APPDIR}/usr/bin/keepassxc-cli" "$@"
elif [[ "${1:-}" == "proxy" ]] || [[ "$base_argv0" == "keepassxc-proxy" ]] || [[ "$base_argv0" == "keepassxc-proxy.AppImage" ]]; then
    [[ "${1:-}" == "proxy" ]] && shift
    exec "${APPDIR}/usr/bin/keepassxc-proxy" "$@"
elif [[ -v CHROME_WRAPPER ]] || [[ -v MOZ_LAUNCHED_CHILD ]] || [[ "${1:-}" == chrome-extension://* ]] || [[ "${2:-}" == "keepassxc-browser@keepassxc.org" ]]; then
    exec "${APPDIR}/usr/bin/keepassxc-proxy" "$@"
fi

export QT_QPA_PLATFORMTHEME="${KEEPASSXC_QT_PLATFORMTHEME:-xdgdesktopportal}"
export KEEPASSXC_APP_ID="${KEEPASSXC_APP_ID:-io.github.shatyrko.KeeWarden}"
export KEEPASSXC_APP_NAME="${KEEPASSXC_APP_NAME:-KeeWarden}"

cfg_dir="${XDG_CONFIG_HOME:-$HOME/.config}/keewarden"
data_dir="${XDG_DATA_HOME:-$HOME/.local/share}/keewarden"
cfg_file="${cfg_dir}/keepassxc.ini"
local_cfg_file="${cfg_dir}/keepassxc-local.ini"

has_app_id=0
has_config=0
has_localconfig=0
for arg in "$@"; do
    case "$arg" in
    --app-id | --app-id=*) has_app_id=1 ;;
    --config | --config=*) has_config=1 ;;
    --localconfig | --localconfig=*) has_localconfig=1 ;;
    esac
done

# On the first start, take over the settings, paired devices and recovery copies from before the app was renamed. The old
# folders stay as they were.
copy_once() {
    local new_dir="$1" old_dir="$2" tmp_dir
    tmp_dir="$(mktemp -d "${new_dir}.XXXXXX")"
    cp -a "${old_dir}/." "$tmp_dir"
    mv -T "$tmp_dir" "$new_dir"
}
for old_name in keecraft keepasswm; do
    if [[ "$has_config" -eq 0 && ! -f "$cfg_file" && -f "${cfg_dir%/*}/${old_name}/keepassxc.ini" ]]; then
        if [[ -d "$cfg_dir" ]]; then
            cp -a --update=none "${cfg_dir%/*}/${old_name}/." "$cfg_dir" # The folder is there, but without settings
        else
            copy_once "$cfg_dir" "${cfg_dir%/*}/${old_name}"
        fi
    fi
    if [[ ! -e "$data_dir" && -d "${data_dir%/*}/${old_name}" ]]; then
        copy_once "$data_dir" "${data_dir%/*}/${old_name}"
    fi
done

extra_args=()
if [[ "$has_app_id" -eq 0 ]]; then
    extra_args+=(--app-id "$KEEPASSXC_APP_ID")
fi
if [[ "$has_config" -eq 0 ]]; then
    mkdir -p "$cfg_dir"
    extra_args+=(--config "$cfg_file")
fi
if [[ "$has_localconfig" -eq 0 ]]; then
    mkdir -p "$cfg_dir"
    extra_args+=(--localconfig "$local_cfg_file")
fi

# Never write to ~/.local/share/applications/ so watched AppImage folders own desktop registration.
if command -v systemd-run >/dev/null 2>&1 \
    && [[ -n "${XDG_RUNTIME_DIR:-}" && -d "${XDG_RUNTIME_DIR}/systemd" ]] \
    && [[ -n "${DBUS_SESSION_BUS_ADDRESS:-}" ]]; then
    unit_suffix="$(tr -d '-' </proc/sys/kernel/random/uuid 2>/dev/null || printf '%s' "$$")"
    exec systemd-run --user --scope --slice=app.slice \
        --unit="app-${KEEPASSXC_APP_ID}-${unit_suffix}.scope" \
        "${APPDIR}/usr/bin/keewarden" "${extra_args[@]}" "$@"
fi

exec "${APPDIR}/usr/bin/keewarden" "${extra_args[@]}" "$@"
