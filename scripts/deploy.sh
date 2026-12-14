#!/usr/bin/env bash
set -euo pipefail

EBOOT_PATH="${1:?Usage: deploy.sh <path/to/eboot.bin> <TITLE_ID> [path/to/app.vpk]}"
TITLE_ID="${2:?Usage: deploy.sh <path/to/eboot.bin> <TITLE_ID> [path/to/app.vpk]}"
VPK_PATH="${3:-}"

if [ -z "${VITA_IP:-}" ]; then
    echo "Set VITA_IP first, e.g.: VITA_IP=192.168.0.172 cmake --build build --target deploy" >&2
    exit 1
fi

send_cmd() {
    local cmd="$1"
    local timeout="${2:-2}"
    if command -v socat >/dev/null 2>&1; then
        printf '%s\n' "$cmd" | socat -T "$timeout" -t "$timeout" - "TCP:${VITA_IP}:1338,connect-timeout=2"
    elif command -v nc >/dev/null 2>&1; then
        printf '%s\n' "$cmd" | nc -w "$timeout" "$VITA_IP" 1338
    else
        echo "Error: neither socat nor nc is installed." >&2
        exit 1
    fi
}

echo "Quitting ${TITLE_ID} on ${VITA_IP} (if running)..."
send_cmd "quit ${TITLE_ID}" || true

# Check if app is already installed on the Vita; if not, auto-install via vitacompanion `promote`
if curl --fail --silent "ftp://${VITA_IP}:1337/ux0:/app/${TITLE_ID}/" >/dev/null 2>&1; then
    echo "Hot-uploading eboot.bin -> ux0:/app/${TITLE_ID}/eboot.bin..."
    curl --fail --silent --show-error -T "$EBOOT_PATH" "ftp://${VITA_IP}:1337/ux0:/app/${TITLE_ID}/eboot.bin"
else
    if [ -z "$VPK_PATH" ] || [ ! -f "$VPK_PATH" ]; then
        echo "Error: ${TITLE_ID} is not installed on the Vita and no VPK was provided for initial promote." >&2
        exit 1
    fi
    echo "${TITLE_ID} not installed yet — staging VPK contents and promoting..."
    TMPDIR="$(mktemp -d)"
    trap 'rm -rf "$TMPDIR"' EXIT
    unzip -oq "$VPK_PATH" -d "$TMPDIR"
    while IFS= read -r -d '' file; do
        rel="${file#"$TMPDIR"/}"
        curl --fail --silent --show-error --ftp-create-dirs \
            -T "$file" "ftp://${VITA_IP}:1337/ux0:/temp/${TITLE_ID}/${rel}"
    done < <(find "$TMPDIR" -type f -print0)
    send_cmd "promote ux0:temp/${TITLE_ID}" 10
fi

echo "Waking screen and launching ${TITLE_ID}..."
send_cmd "screen on" || true
send_cmd "launch ${TITLE_ID}"
