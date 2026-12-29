#!/usr/bin/env bash
set -euo pipefail

REPO="wxm0394/barrier"
SCRIPT_RAW_URL="https://raw.githubusercontent.com/${REPO}/master/scripts/install-linux.sh"
INSTALL_DIR="${BARRIER_INSTALL_DIR:-$HOME/Applications}"
APPIMAGE_PATH="${INSTALL_DIR}/Barrier.AppImage"
BIN_DIR="${HOME}/.local/bin"
STATE_DIR="${HOME}/.local/share/barrier-appimage"
VERSION_FILE="${STATE_DIR}/version"
DESKTOP_FILE="${HOME}/.local/share/applications/barrier.desktop"
AUTOSTART_FILE="${HOME}/.config/autostart/barrier.desktop"

FORCE=0
CHECK_ONLY=0
ENABLE_AUTOSTART=0

usage() {
  cat <<'EOF'
Usage: install-linux.sh [OPTIONS]

Install or update Barrier (AppImage) from GitHub Releases (wxm0394/barrier)
with SHA-256 verification and desktop/CLI integration.

Options:
  --check       Check latest version vs installed version without modifying files
  --force       Re-download and reinstall even if already on the latest version
  --autostart   Create/update ~/.config/autostart/barrier.desktop for login autostart
  -h, --help    Show this help message
EOF
}

while [ $# -gt 0 ]; do
  case "$1" in
    --force) FORCE=1 ;;
    --check) CHECK_ONLY=1 ;;
    --autostart) ENABLE_AUTOSTART=1 ;;
    -h|--help) usage; exit 0 ;;
    *) echo "Unknown option: $1" >&2; usage >&2; exit 2 ;;
  esac
  shift
done

need_cmd() {
  if ! command -v "$1" >/dev/null 2>&1; then
    echo "Error: required command '$1' not found. Please install it first." >&2
    exit 1
  fi
}

need_cmd curl
need_cmd sha256sum

ARCH_RAW="$(uname -m)"
case "$ARCH_RAW" in
  x86_64|amd64) ARCH="x86_64" ;;
  aarch64|arm64) ARCH="aarch64" ;;
  *)
    echo "Error: unsupported Linux architecture: ${ARCH_RAW} (supported: x86_64, aarch64)" >&2
    exit 1
    ;;
esac

CURL_AUTH_ARGS=(-A "${BARRIER_USER_AGENT:-barrier-linux-installer}")
if [ -n "${GITHUB_TOKEN:-}" ]; then
  CURL_AUTH_ARGS=(-H "Authorization: Bearer ${GITHUB_TOKEN}")
fi

echo "[barrier] Checking latest release from ${REPO} (${ARCH})..."
RELEASE_JSON="$(curl -fsSL \
  -H "Accept: application/vnd.github+json" \
  "${CURL_AUTH_ARGS[@]}" \
  "https://api.github.com/repos/${REPO}/releases/latest")"

parse_release_info() {
  if command -v python3 >/dev/null 2>&1; then
    RELEASE_JSON="$RELEASE_JSON" python3 - "$ARCH" <<'PYEOF'
import json, os, sys
arch = sys.argv[1]
data = json.loads(os.environ["RELEASE_JSON"])
tag = data.get("tag_name", "").strip()
suffix = f"-linux-{arch}.AppImage"
app_name = app_url = sums_url = ""
for asset in data.get("assets", []):
    name = asset.get("name", "")
    url = asset.get("browser_download_url", "")
    if name.endswith(suffix):
        app_name, app_url = name, url
    elif name == "SHA256SUMS.txt":
        sums_url = url
print(tag)
print(app_name)
print(app_url)
print(sums_url)
PYEOF
  else
    local tag app_url app_name sums_url
    tag="$(printf '%s\n' "$RELEASE_JSON" | grep -oE '"tag_name"[[:space:]]*:[[:space:]]*"[^"]+"' | head -n1 | sed -E 's/.*"([^"]+)"$/\1/')"
    app_url="$(printf '%s\n' "$RELEASE_JSON" | grep -oE '"browser_download_url"[[:space:]]*:[[:space:]]*"[^"]+-linux-'"${ARCH}"'\.AppImage"' | head -n1 | sed -E 's/.*"([^"]+)"$/\1/')"
    app_name="${app_url##*/}"
    sums_url="$(printf '%s\n' "$RELEASE_JSON" | grep -oE '"browser_download_url"[[:space:]]*:[[:space:]]*"[^"]+/SHA256SUMS\.txt"' | head -n1 | sed -E 's/.*"([^"]+)"$/\1/')"
    printf '%s\n%s\n%s\n%s\n' "$tag" "$app_name" "$app_url" "$sums_url"
  fi
}

mapfile -t REL_INFO < <(parse_release_info)
LATEST_TAG="${REL_INFO[0]:-}"
ASSET_NAME="${REL_INFO[1]:-}"
ASSET_URL="${REL_INFO[2]:-}"
SUMS_URL="${REL_INFO[3]:-}"

if [ -z "$LATEST_TAG" ] || [ -z "$ASSET_NAME" ] || [ -z "$ASSET_URL" ] || [ -z "$SUMS_URL" ]; then
  echo "Error: failed to locate linux-${ARCH}.AppImage or SHA256SUMS.txt in latest release." >&2
  exit 1
fi

INSTALLED_TAG=""
if [ -f "$VERSION_FILE" ] && [ -x "$APPIMAGE_PATH" ]; then
  INSTALLED_TAG="$(tr -d '[:space:]' < "$VERSION_FILE")"
fi

if [ "$CHECK_ONLY" -eq 1 ]; then
  echo "Installed: ${INSTALLED_TAG:-none}"
  echo "Latest:    ${LATEST_TAG} (${ASSET_NAME})"
  if [ "$INSTALLED_TAG" = "$LATEST_TAG" ]; then
    echo "Status:    up to date"
  else
    echo "Status:    update available"
  fi
  exit 0
fi

if [ "$FORCE" -eq 0 ] && [ "$INSTALLED_TAG" = "$LATEST_TAG" ] && [ -x "$APPIMAGE_PATH" ]; then
  echo "[barrier] Already on latest version (${LATEST_TAG}): ${APPIMAGE_PATH}"
  echo "[barrier] Use --force to reinstall."
  exit 0
fi

mkdir -p "$INSTALL_DIR" "$BIN_DIR" "$STATE_DIR" "$(dirname "$DESKTOP_FILE")"

TMP_DIR="$(mktemp -d "${INSTALL_DIR}/.barrier-update.XXXXXX")"
cleanup() {
  rm -rf "$TMP_DIR"
}
trap cleanup EXIT

echo "[barrier] Downloading ${ASSET_NAME} (${LATEST_TAG})..."
curl -fL --progress-bar "${CURL_AUTH_ARGS[@]}" -o "${TMP_DIR}/${ASSET_NAME}" "$ASSET_URL"
curl -fsSL "${CURL_AUTH_ARGS[@]}" -o "${TMP_DIR}/SHA256SUMS.txt" "$SUMS_URL"

EXPECTED_SHA="$(awk -v f="$ASSET_NAME" '$2 == f || $2 == "*"f {print $1; exit}' "${TMP_DIR}/SHA256SUMS.txt")"
if [ -z "$EXPECTED_SHA" ]; then
  echo "Error: ${ASSET_NAME} not found in SHA256SUMS.txt; aborting." >&2
  exit 1
fi

ACTUAL_SHA="$(sha256sum "${TMP_DIR}/${ASSET_NAME}" | awk '{print $1}')"
if [ "$EXPECTED_SHA" != "$ACTUAL_SHA" ]; then
  echo "Error: SHA-256 mismatch for ${ASSET_NAME}!" >&2
  echo "  expected: ${EXPECTED_SHA}" >&2
  echo "  actual:   ${ACTUAL_SHA}" >&2
  exit 1
fi
echo "[barrier] SHA-256 verified: ${ACTUAL_SHA}"

WAS_RUNNING=0
if pgrep -x barrier >/dev/null 2>&1 || pgrep -x barriers >/dev/null 2>&1 || pgrep -x barrierc >/dev/null 2>&1; then
  WAS_RUNNING=1
  echo "[barrier] Stopping running Barrier processes before swap..."
  pkill -x barrier 2>/dev/null || true
  pkill -x barriers 2>/dev/null || true
  pkill -x barrierc 2>/dev/null || true
  for _ in 1 2 3 4 5; do
    if ! pgrep -x barrier >/dev/null 2>&1 && ! pgrep -x barriers >/dev/null 2>&1 && ! pgrep -x barrierc >/dev/null 2>&1; then
      break
    fi
    sleep 0.5
  done
fi

chmod 755 "${TMP_DIR}/${ASSET_NAME}"
mv -f "${TMP_DIR}/${ASSET_NAME}" "$APPIMAGE_PATH"
printf '%s\n' "$LATEST_TAG" > "$VERSION_FILE"

cat > "${BIN_DIR}/barrier" <<EOF
#!/usr/bin/env bash
set -euo pipefail
APP="${APPIMAGE_PATH}"
if [ ! -e /dev/fuse ] || ! { /sbin/ldconfig -p 2>/dev/null || ldconfig -p 2>/dev/null; } | grep -q 'libfuse\.so\.2'; then
  export APPIMAGE_EXTRACT_AND_RUN=1
fi
exec "\$APP" "\$@"
EOF
chmod 755 "${BIN_DIR}/barrier"

cat > "${BIN_DIR}/barrier-update" <<EOF
#!/usr/bin/env bash
set -euo pipefail
curl -fsSL "${SCRIPT_RAW_URL}" | bash -s -- "\$@"
EOF
chmod 755 "${BIN_DIR}/barrier-update"

cat > "$DESKTOP_FILE" <<EOF
[Desktop Entry]
Type=Application
Name=Barrier
Comment=Open-source KVM software (Keyboard & Mouse Sharing)
Exec=${BIN_DIR}/barrier
Icon=barrier
Terminal=false
Categories=Utility;Network;
StartupNotify=false
EOF

if [ "$ENABLE_AUTOSTART" -eq 1 ]; then
  mkdir -p "$(dirname "$AUTOSTART_FILE")"
  cp "$DESKTOP_FILE" "$AUTOSTART_FILE"
  echo "[barrier] Enabled login autostart: ${AUTOSTART_FILE}"
fi

if command -v update-desktop-database >/dev/null 2>&1; then
  update-desktop-database "$(dirname "$DESKTOP_FILE")" 2>/dev/null || true
fi

echo "[barrier] Installed ${LATEST_TAG} -> ${APPIMAGE_PATH}"
echo "[barrier] Launcher: ${BIN_DIR}/barrier"
echo "[barrier] Updater:  ${BIN_DIR}/barrier-update"

case ":${PATH}:" in
  *":${BIN_DIR}:"*) ;;
  *)
    echo "[barrier] Note: ${BIN_DIR} is not in PATH. Add 'export PATH=\"\$HOME/.local/bin:\$PATH\"' to ~/.bashrc or ~/.zshrc."
    ;;
esac

if [ "$WAS_RUNNING" -eq 1 ] && { [ -n "${DISPLAY:-}" ] || [ -n "${WAYLAND_DISPLAY:-}" ]; }; then
  echo "[barrier] Restarting Barrier..."
  nohup "${BIN_DIR}/barrier" >/dev/null 2>&1 &
fi
