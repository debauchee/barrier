# Changelog

## v2.5.0

First modernized cross-platform release of `wxm0394/barrier` with Qt6, C++17, OpenSSL 3, and native Linux Wayland support.

### Highlights
- **Modern Build & Toolchain (PR #1, #2, #3)**: Upgraded to CMake 3.20+, C++17 (`std::filesystem`), Qt6 (`-DQT_NO_KEYWORDS`), external GoogleTest/CTest, and OpenSSL 3.
- **Native Linux Wayland Support (PR #2, #3, #5, #7)**:
  - Implemented `libei` + `xdg-desktop-portal` input capture and remote desktop (`EiScreen`, `PortalRemoteDesktop`, `PortalInputCapture`).
  - Added Wayland clipboard synchronization (`EiClipboard`, `PortalClipboard`).
  - Persisted `XdpRestoreToken` with `0600` atomic writes (`PortalRestoreToken`) to avoid repeated desktop authorization dialogs across reconnects.
- **Security & Network Hardening (PR #4, #8, #9)**:
  - Fixed CVE-2026-100230 / NotCVE-2026-0010, removed vendored OpenSSL 1.0.2l, and migrated to OpenSSL 3.
  - Hardened TLS certificate generation (`0600` atomic PEM private key write, 63-bit random serial) and TLS options (`SSL_OP_NO_COMPRESSION`, `SSL_MODE_RELEASE_BUFFERS`).
  - Added stack-buffered `pollSocket`, kernel TCP keepalive, `TCP_USER_TIMEOUT`, `IPTOS_LOWDELAY`, and larger read buffers.
  - Reduced client stutter and reconnect delays: `5s` default connect timeout, `0.5s → 1s → 2s → 5s` reconnect backoff, `--connect-timeout` / `--keepalive-timeout` CLI flags, proper `m_active` reset on disconnect, and full `EiEventQueueBuffer` wakeup pipe drain with `POLLERR|POLLHUP` handling.
- **Qt6 GUI / UX Improvements (PR #10)**:
  - Removed obsolete Wayland warning when built with `WINAPI_LIBEI`.
  - Added single-click tray restore/raise, GUI network timeout spinboxes, live session badge (`[Wayland (libei) · TLS]`), "Reset Wayland Permissions" button, and one-click SHA-256 fingerprint copy.
- **Cross-Platform CI & Automated Release Packaging (PR #6, #11, #12)**:
  - Verified Linux (`ubuntu-24.04`), macOS (`x86_64` / Qt6), and Windows (`x64` / MSVC / Qt6) builds and unit tests in GitHub Actions.
  - Automated GitHub Release packaging for Linux (`.deb`, `.tar.gz`, `.AppImage` with Qt6 Wayland plugins), macOS (ad-hoc signed `.dmg`), Windows (self-contained portable `.zip` with Qt6, OpenSSL 3, and VC++ runtime DLLs), and unified `SHA256SUMS.txt`.
