#!/usr/bin/env bash
set -euo pipefail

script_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd -- "$script_dir/../.." && pwd)"

build_dir="${1:-$repo_root/build}"
out_dir="${2:-$build_dir}"
version="${LOGI_DEB_VERSION:-}"
arch="amd64"
pkg="logi-options-open"

mkdir -p "$build_dir" "$out_dir"

if [[ ! -f "$build_dir/CMakeCache.txt" ]]; then
    cmake -S "$repo_root" -B "$build_dir" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
fi

if [[ -z "$version" ]]; then
    version="$(sed -n 's/^CMAKE_PROJECT_VERSION:STATIC=//p' "$build_dir/CMakeCache.txt")"
    : "${version:?Missing project version}"
fi
cmake --build "$build_dir" --parallel 2

stage="$(mktemp -d "${TMPDIR:-/tmp}/logi-deb-stage.XXXXXX")"
trap 'rm -rf -- "$stage"' EXIT

DESTDIR="$stage" cmake --install "$build_dir" --prefix /usr

# Ensure standard Debian/Ubuntu system integration paths and permissions.
install -d "$stage/usr/lib/udev/rules.d"
install -m 0644 "$repo_root/linux/70-logi-options-open.rules" \
    "$stage/usr/lib/udev/rules.d/70-logi-options-open.rules"

install -d "$stage/usr/lib/systemd/user"
install -m 0644 "$repo_root/linux/logi-options-open.service" \
    "$stage/usr/lib/systemd/user/logi-options-open.service"

install -d "$stage/usr/share/applications"
install -m 0644 "$script_dir/logi-options-open.desktop" \
    "$stage/usr/share/applications/logi-options-open.desktop"

install -d "$stage/usr/share/icons/hicolor/256x256/apps"
install -m 0644 "$repo_root/assets/project.png" \
    "$stage/usr/share/icons/hicolor/256x256/apps/logi-options-open.png"

install -d "$stage/usr/share/doc/$pkg"
install -m 0644 "$repo_root/README.md" "$stage/usr/share/doc/$pkg/README.md"
install -m 0644 "$repo_root/THIRD_PARTY.md" "$stage/usr/share/doc/$pkg/THIRD_PARTY.md"
install -m 0644 "$repo_root/linux/README.md" "$stage/usr/share/doc/$pkg/README.linux.md"
rm -rf "$stage/usr/share/doc/LogiOptionsOpen"

cat >"$stage/usr/share/doc/$pkg/copyright" <<'EOF'
Format: https://www.debian.org/doc/packaging-manuals/copyright-format/1.0/
Upstream-Name: logi-options-open
Source: https://github.com/zybin7890/logi-options-open

Files: *
Copyright: 2026 Logi Options Open contributors
License: AGPL-3.0-or-later
 This program is free software: you can redistribute it and/or modify
 it under the terms of the GNU Affero General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.
 .
 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU Affero General Public License for more details.
 .
 On Debian systems, the full text of the GNU Affero General Public License
 version 3 can be found in '/usr/share/common-licenses/AGPL-3' or in the
 upstream LICENSE file.
EOF
chmod 0644 "$stage/usr/share/doc/$pkg/copyright"

# Normalize executable permissions on binaries and scripts.
for bin in "$stage/usr/bin/logi-options-open" "$stage/usr/bin/logi-cli" \
           "$stage/usr/bin/logi-kde-provider" "$stage/usr/share/logi-options-open/bridge.py"; do
    chmod 0755 "$bin"
done

# Compute shared library dependencies dynamically for Ubuntu 26.04.
shlib_deps="libc6, libstdc++6"
if command -v dpkg-shlibdeps >/dev/null 2>&1; then
    shlib_work="$(mktemp -d "${TMPDIR:-/tmp}/logi-shlib.XXXXXX")"
    mkdir -p "$shlib_work/debian"
    cat >"$shlib_work/debian/control" <<'EOF'
Source: logi-options-open
Section: utils
Priority: optional
Maintainer: Logi Options Open contributors <noreply@example.invalid>

Package: logi-options-open
Architecture: amd64
Description: Open-source HID++ mouse configuration tool
EOF
    (
        cd "$shlib_work"
        dpkg-shlibdeps -O \
            "$stage/usr/bin/logi-options-open" \
            "$stage/usr/bin/logi-cli" \
            "$stage/usr/bin/logi-kde-provider" >"$shlib_work/substvars"
    )
    parsed_deps="$(sed -n 's/^shlibs:Depends=//p' "$shlib_work/substvars" | head -n1)"
    rm -rf -- "$shlib_work"
    if [[ -n "$parsed_deps" ]]; then
        shlib_deps="$parsed_deps"
    fi
fi

installed_size="$(du -sk "$stage/usr" | awk '{print $1}')"
install -d "$stage/DEBIAN"
cat >"$stage/DEBIAN/control" <<EOF
Package: $pkg
Version: $version
Section: utils
Priority: optional
Architecture: amd64
Installed-Size: $installed_size
Maintainer: Logi Options Open contributors <noreply@example.invalid>
Depends: $shlib_deps, python3 (>= 3.10)
Recommends: bluez, xdg-utils, libsqlite3-0, qt6-wayland
Suggests: solaar
Description: Experimental native C++26/Qt6 Logitech HID++ mouse configurator
 Native C++26 HID++ backend (hidraw + uinput) and Qt6 Widgets settings GUI
 for Logitech Master series mice (targeting MX Master 3S). Includes Smart
 Actions, Actions Ring, Wayland GNOME/KDE bridges, DBus HUD notifications,
 system tray support, Options+ settings.db import, and Flow LAN sync.
EOF

cat >"$stage/DEBIAN/postinst" <<'EOF'
#!/bin/sh
set -e
if [ "$1" = "configure" ]; then
    if command -v udevadm >/dev/null 2>&1; then
        udevadm control --reload-rules >/dev/null 2>&1 || true
    fi
fi
exit 0
EOF
chmod 0755 "$stage/DEBIAN/postinst"

find "$stage" -type d -exec chmod 0755 {} +
chmod 0755 "$stage/DEBIAN/postinst"
deb_path="$out_dir/${pkg}_${version}_${arch}.deb"
dpkg-deb --root-owner-group --build "$stage" "$deb_path"

echo "Built Debian package: $deb_path"
dpkg-deb -I "$deb_path"
dpkg-deb -c "$deb_path"
