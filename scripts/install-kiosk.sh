#!/usr/bin/env bash
# Build and install Safe Exam Browser for Linux with the seb-kiosk compositor.
#
#   git clone --recurse-submodules https://github.com/Ahorts/seb-linux.git
#   cd seb-linux && scripts/install-kiosk.sh
#
# Installs build dependencies (apt, dnf or pacman), builds the hardened Cage
# (third_party/cage, with wlroots 0.20 built in), our pinned build of
# xdg-desktop-portal-wlr and SEB itself, then installs everything (sudo) to the
# fixed, root-owned paths the kiosk checks.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD="${ROOT}/build-kiosk"
LIBDIR=/usr/lib/safe-exam-browser
SKIP_DEPS=0
[[ "${1:-}" == "--no-deps" ]] && SKIP_DEPS=1

install_deps() {
    if command -v apt-get >/dev/null; then
        sudo apt-get update
        sudo apt-get install -y \
            build-essential cmake ninja-build meson pkg-config git \
            qt6-base-dev qt6-webengine-dev qt6-webchannel-dev libqt6svg6-dev qt6-tools-dev-tools \
            libsecret-1-dev libssl-dev zlib1g-dev \
            libwayland-dev wayland-protocols libxkbcommon-dev libinput-dev libpixman-1-dev \
            libdrm-dev libgbm-dev libegl-dev libgles-dev libseat-dev libudev-dev hwdata libdisplay-info-dev \
            libpipewire-0.3-dev libinih-dev libsystemd-dev \
            dbus xdg-desktop-portal pipewire wireplumber
    elif command -v dnf >/dev/null; then
        sudo dnf install -y \
            gcc-c++ cmake ninja-build meson pkgconf git \
            qt6-qtbase-devel qt6-qtwebengine-devel qt6-qtwebchannel-devel qt6-qtsvg-devel \
            libsecret-devel openssl-devel zlib-devel \
            wayland-devel wayland-protocols-devel libxkbcommon-devel libinput-devel pixman-devel \
            libdrm-devel mesa-libgbm-devel mesa-libEGL-devel mesa-libGLES-devel libseat-devel systemd-devel \
            hwdata hwdata-devel libdisplay-info-devel \
            pipewire-devel inih-devel \
            dbus-daemon xdg-desktop-portal pipewire wireplumber
    elif command -v pacman >/dev/null; then
        sudo pacman -S --needed --noconfirm \
            base-devel cmake ninja meson git \
            qt6-base qt6-webengine qt6-webchannel qt6-svg libsecret openssl zlib \
            wayland wayland-protocols libxkbcommon libinput pixman libdrm mesa libglvnd seatd \
            hwdata libdisplay-info pipewire libinih systemd-libs \
            dbus xdg-desktop-portal wireplumber
    else
        echo "Unknown package manager: install the dependencies yourself and rerun with --no-deps." >&2
        exit 1
    fi
}

[[ "${SKIP_DEPS}" == 1 ]] || install_deps

git -C "${ROOT}" submodule update --init --recursive

echo "==> Building the seb-kiosk compositor (Cage + wlroots 0.20)"
meson setup --reconfigure "${BUILD}/cage" "${ROOT}/third_party/cage" \
    --buildtype=release --force-fallback-for=wlroots \
    -Dwlroots:default_library=static -Dwlroots:backends=drm,libinput \
    -Dwlroots:renderers=gles2 -Dwlroots:xwayland=disabled -Dwlroots:examples=false \
    -Dman-pages=disabled
ninja -C "${BUILD}/cage"

echo "==> Building xdg-desktop-portal-wlr"
meson setup --reconfigure "${BUILD}/xdpw" "${ROOT}/third_party/xdg-desktop-portal-wlr" \
    --buildtype=release -Dsd-bus-provider=libsystemd -Dman-pages=disabled
ninja -C "${BUILD}/xdpw"

echo "==> Building Safe Exam Browser"
cmake -S "${ROOT}" -B "${BUILD}/seb" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr -DSEB_FORCE_QTWEBENGINE=ON
cmake --build "${BUILD}/seb"

echo "==> Installing (sudo)"
sudo install -d -o root -g root -m 755 "${LIBDIR}"
sudo install -o root -g root -m 755 "${BUILD}/cage/cage" "${LIBDIR}/seb-kiosk"
sudo install -o root -g root -m 755 "${BUILD}/xdpw/xdg-desktop-portal-wlr" "${LIBDIR}/xdg-desktop-portal-wlr"
sudo cmake --install "${BUILD}/seb"
sudo update-desktop-database -q 2>/dev/null || true
sudo update-mime-database /usr/share/mime 2>/dev/null || true
sudo systemctl daemon-reload 2>/dev/null || true

cat <<'EOF'

Done. To take an exam in kiosk mode:
  1. Press Ctrl+Alt+F3 (or F4...) and log in on the text console.
  2. Run:  seb-kiosk '<exam .seb file or seb(s):// link>'
  3. To leave the kiosk: Ctrl+Alt+Backspace twice (never SysRq+K).
Exams without kiosk settings also open normally from your desktop.
EOF
