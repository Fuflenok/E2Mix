#!/usr/bin/env bash
# Executed only in disposable CI build containers.
set -euo pipefail
export QT_QPA_PLATFORM=offscreen
target="$1"
version=0.30.1
mkdir -p /tmp/e2mix-src /out
cp -a /src/. /tmp/e2mix-src/
cd /tmp/e2mix-src
chmod +x postinst
case "$target" in
  ubuntu24.04|ubuntu26.04|debian13)
    export DEBIAN_FRONTEND=noninteractive
    apt-get update
    apt-get install -y --no-install-recommends build-essential cmake pkg-config qt6-base-dev libhidapi-dev dpkg-dev python3 pipewire-bin pulseaudio-utils ca-certificates file
    bash build-linux.sh
    package="build-linux/e2mix_${version}_amd64.deb"
    test -f "$package"
    apt-get install -y "./$package"
    test -x /usr/bin/E2Mix
    cp "$package" "/out/E2Mix-${version}-${target}-amd64.deb"
    ;;
  fedora)
    dnf -y install gcc-c++ cmake make pkgconf-pkg-config qt6-qtbase-devel hidapi-devel rpm-build python3 pipewire-utils pulseaudio-utils
    cmake -S . -B build-linux -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
    cmake --build build-linux --parallel 2
    ctest --test-dir build-linux --output-on-failure
    python3 -m unittest test_clock test_mint_profile -q
    printf '%s\n' 'if command -v udevadm >/dev/null 2>&1; then udevadm control --reload-rules || :; fi' > rpm-postinstall.sh
    cpack --config build-linux/CPackConfig.cmake -G RPM -B build-linux \
      -D CPACK_RPM_PACKAGE_LICENSE=GPL-3.0-only \
      -D CPACK_RPM_PACKAGE_REQUIRES="python3, pipewire-utils, pulseaudio-utils" \
      -D CPACK_RPM_POST_INSTALL_SCRIPT_FILE="$PWD/rpm-postinstall.sh" \
      -D CPACK_RPM_EXCLUDE_FROM_AUTO_FILELIST_ADDITION="/etc/xdg;/etc/xdg/autostart;/usr/lib/udev;/usr/lib/udev/rules.d;/usr/share/icons;/usr/share/icons/hicolor;/usr/share/icons/hicolor/128x128;/usr/share/icons/hicolor/128x128/apps;/usr/share/licenses"
    package=$(find build-linux -maxdepth 1 -name '*.rpm' -print -quit)
    test -f "$package"
    dnf -y install "./$package"
    test -x /usr/bin/E2Mix
    . /etc/os-release
    cp "$package" "/out/E2Mix-${version}-fedora${VERSION_ID}-x86_64.rpm"
    ;;
  arch)
    pacman -Syu --noconfirm --needed base-devel cmake qt6-base hidapi python pipewire libpulse wireplumber pipewire-pulse
    useradd -m builder
    chown -R builder:builder /tmp/e2mix-src
    runuser -u builder -- makepkg --noconfirm --clean
    package=$(find . -maxdepth 1 -name 'e2mix-*.pkg.tar.zst' ! -name '*debug*' -print -quit)
    test -f "$package"
    pacman -U --noconfirm "$package"
    test -x /usr/bin/E2Mix
    cp "$package" /out/
    ;;
  *) echo "Unsupported build target: $target" >&2; exit 1 ;;
esac
test -f /usr/lib/udev/rules.d/70-e2mix.rules
test -f /etc/xdg/autostart/e2mix-autostart.desktop
test -f /usr/lib/e2mix/mint.py
