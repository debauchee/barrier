# Barrier (Modernized Fork)

[![CI](https://github.com/wxm0394/barrier/actions/workflows/ci.yml/badge.svg)](https://github.com/wxm0394/barrier/actions/workflows/ci.yml)
[![Release](https://github.com/wxm0394/barrier/actions/workflows/release.yml/badge.svg)](https://github.com/wxm0394/barrier/actions/workflows/release.yml)

**Barrier** is open-source KVM software that lets you share a single mouse, keyboard, and clipboard across multiple Linux, macOS, and Windows machines over your local network.

This fork (`wxm0394/barrier`) modernizes upstream `debauchee/barrier` for current operating systems:

- **Qt6 + C++17 + OpenSSL 3** across Linux (`x86_64` & `aarch64`), macOS (`arm64` Apple Silicon & `x86_64` Intel), and Windows (`x64`).
- **Native Linux Wayland support** via `libei` and `xdg-desktop-portal`:
  - Multi-monitor outer-edge `InputCapture` pointer barriers (automatically excludes shared interior edges between adjacent monitors).
  - Persistent `XdpRestoreToken` (`0600`) so you aren't prompted on every reconnect, plus one-click reset in Settings.
  - Clipboard text (including full UTF-8 / Emoji), HTML, and **PNG image** sync (`libpng` ↔ Barrier DIB).
  - Horizontal scroll wheel and mouse side buttons (Back/Forward).
- **Low-latency, resilient networking**:
  - `5s` default connect timeout, fast reconnect backoff (`0.5s → 1s → 2s → 5s`), silent reconnect log deduplication, kernel TCP keepalive + `TCP_USER_TIMEOUT` + `IPTOS_LOWDELAY`.
  - Multi-server address failover (`host1, host2:port`) for automatic fallback across multiple server IPs/interfaces.
  - Configurable timeouts in both CLI (`--connect-timeout`, `--keepalive-timeout`) and GUI.
- **Security hardening**: TLS 1.2+ enforcement, `SSL_OP_NO_COMPRESSION`, `0600` atomic PEM key generation, 63-bit random certificate serials, and one-click SHA-256 fingerprint copy.
- **Polished Qt6 GUI/UX**:
  - Complete Simplified Chinese (`zh-CN`) localization with automatic system locale normalization (`zh_CN` → `zh-CN`).
  - Cross-platform **Start Barrier on system login** (Linux XDG autostart with AppImage support, macOS LaunchAgent, Windows `HKCU\...\Run`).
  - Adaptive dark/light tray icons on Linux & Windows (native mask on macOS), single-click tray restore, and tray quick actions (**Reload** & **Lock Cursor to Screen**).
  - Single-instance guard (activates existing window instead of spawning duplicates), persistent MainWindow & resizable LogWindow geometry, live LogWindow search bar, and live session backend/TLS badge (e.g. `[Wayland (libei) · TLS]`).

---

## Downloads

Pre-built binaries and `SHA256SUMS.txt` are published on the [GitHub Releases](https://github.com/wxm0394/barrier/releases) page:

| Platform | Package | Notes |
| --- | --- | --- |
| **Linux (`x86_64` & `aarch64`)** | `.AppImage` / `.deb` / `.tar.gz` | Native Wayland (statically linked `libportal 0.11.0` + `libei` + `libpng`) and X11. |
| **macOS Apple Silicon (`arm64`)** | `barrier-*-macos-arm64.dmg` | Native Apple Silicon `Barrier.app` (ad-hoc signed). |
| **macOS Intel (`x86_64`)** | `barrier-*-macos-x86_64.dmg` | Native Intel `Barrier.app` (ad-hoc signed). |
| **Windows (`x64`)** | `barrier-*-windows-x64-setup.exe` / `.zip` | 64-bit NSIS installer (English & 简体中文, auto firewall rule) or portable `.zip`. |

### First-Run Notes

- **Linux (Wayland)**: On first start, approve the desktop portal prompt once; the restore token is saved automatically (`0600`) for future sessions. You can revoke/reset it anytime in **Settings → Reset Wayland Permissions**.
- **macOS**: Because the `.dmg` uses ad-hoc signing (not Apple notarized), if Gatekeeper warns on first launch, run:
  ```bash
  xattr -dr com.apple.quarantine /Applications/Barrier.app
  ```
  Then grant **Accessibility** permission under *System Settings → Privacy & Security → Accessibility*.
- **Windows**: Run `barrier-*-windows-x64-setup.exe` for a standard install (includes Start Menu shortcuts and TCP 24800 firewall rule), or extract the portable `.zip` and launch `barrier.exe`.

---

## Building from Source

### Linux (Ubuntu 24.04 / Debian — `x86_64` & `aarch64`)

> **Wayland note (`libportal >= 0.10`)**: Full Wayland support (`InputCapture` multi-monitor outer-edge barriers, portal clipboard, and persistent `XdpRestoreToken`) requires **`libportal >= 0.10`** (pre-built Release packages bundle `libportal 0.11.0` statically). Ubuntu 24.04's apt `libportal-dev` (`0.7.1`) lacks these symbols and will automatically downgrade to legacy `PortalRemoteDesktop`. To build from source with full Wayland support on Ubuntu 24.04, build static `libportal 0.11.0` first and pass `-DBARRIER_REQUIRE_FULL_WAYLAND=ON`:

```bash
sudo apt-get install -y \
  cmake ninja-build meson pkg-config \
  qt6-base-dev qt6-tools-dev qt6-tools-dev-tools qt6-wayland \
  libssl-dev libcurl4-openssl-dev libavahi-compat-libdnssd-dev \
  libx11-dev libxtst-dev libxext-dev libxrandr-dev libxinerama-dev libxi-dev \
  libei-dev libglib2.0-dev libxkbcommon-dev libpng-dev \
  libgtest-dev libgmock-dev

# Build static libportal 0.11.0 into /opt/libportal
curl -fSL -o /tmp/libportal-0.11.0.tar.gz \
  https://github.com/flatpak/libportal/archive/refs/tags/0.11.0.tar.gz
tar -xzf /tmp/libportal-0.11.0.tar.gz -C /tmp
meson setup /tmp/libportal-build /tmp/libportal-0.11.0 \
  --prefix=/opt/libportal --libdir=lib -Ddefault_library=static \
  -Dbackend-gtk3=disabled -Dbackend-gtk4=disabled -Dbackend-qt5=disabled -Dbackend-qt6=disabled \
  -Dintrospection=false -Dvapi=false -Ddocs=false -Dtests=false -Dportal-tests=false
ninja -C /tmp/libportal-build && sudo ninja -C /tmp/libportal-build install

PKG_CONFIG_PATH=/opt/libportal/lib/pkgconfig cmake -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DBARRIER_USE_EXTERNAL_GTEST=ON \
  -DBARRIER_BUILD_GUI=ON \
  -DBARRIER_BUILD_LIBEI=ON \
  -DBARRIER_REQUIRE_FULL_WAYLAND=ON \
  -DBARRIER_BUILD_TESTS=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

### macOS (`arm64` & `x86_64`)

```bash
brew install cmake ninja qt@6 openssl@3 googletest

QT6_PREFIX="$(brew --prefix qt@6)"
OPENSSL_PREFIX="$(brew --prefix openssl@3)"
GTEST_PREFIX="$(brew --prefix googletest)"
export PATH="${QT6_PREFIX}/bin:${PATH}"

cmake -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="${QT6_PREFIX};${GTEST_PREFIX}" \
  -DOPENSSL_ROOT_DIR="${OPENSSL_PREFIX}" \
  -DBARRIER_USE_EXTERNAL_GTEST=ON \
  -DBARRIER_BUILD_GUI=ON \
  -DBARRIER_BUILD_TESTS=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

### Windows (`x64` MSVC + vcpkg + Qt6)

From a **Developer PowerShell for VS**:

```powershell
vcpkg install openssl:x64-windows gtest:x64-windows

cmake -B build -G Ninja `
  -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_INSTALLATION_ROOT/scripts/buildsystems/vcpkg.cmake" `
  -DCMAKE_PREFIX_PATH="$env:QT_ROOT_DIR" `
  -DBARRIER_USE_EXTERNAL_GTEST=ON `
  -DBARRIER_BUILD_GUI=ON `
  -DBARRIER_BUILD_TESTS=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

---

## License

Barrier is released under the GNU General Public License v2 (with OpenSSL exception). See [LICENSE](LICENSE) for details.
