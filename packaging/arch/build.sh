#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
git diff --quiet HEAD -- LICENSE THIRD_PARTY_NOTICES.md VERSION CMakeLists.txt src packaging plasmoid translations docs/DISTRIBUTION.md docs/LICENSE-*.txt ||
    { echo "Commit packaging inputs first" >&2; exit 1; }
mkdir -p dist build/packaging
work=$(mktemp -d "$PWD/build/packaging/arch.XXXXXX")
version=$(<VERSION)
arch_version=${version/-rc./rc}
archive="battery-monitor-$arch_version.tar"
inputs=(VERSION CMakeLists.txt src plasmoid translations packaging/udev
    LICENSE THIRD_PARTY_NOTICES.md packaging/battery-monitor.{desktop,svg} docs/DISTRIBUTION.md docs/LICENSE-*.txt)
revision=$(git log -1 --format=%H -- "${inputs[@]}" packaging/arch)
git archive --prefix=source/ "$revision" "${inputs[@]}" >"$work/$archive"
export SOURCE_DATE_EPOCH=$(git log -1 --format=%ct "$revision")
dest=$PWD/dist/$version
mkdir -p "$dest" "$work/packages"
export MAKEFLAGS="-j${JOBS:-6}" CMAKE_BUILD_PARALLEL_LEVEL=${JOBS:-6}
qt=$(qmake6 -query QT_VERSION)
sed -e "s/@ARCH_VERSION@/$arch_version/" -e "s/@QT_MINOR@/${qt%.*}/g" \
    -e "s/@SHA256@/$(sha256sum "$work/$archive" | cut -d' ' -f1)/" \
    packaging/arch/PKGBUILD.in >"$work/PKGBUILD"
echo "$work"
# Limit the visible Pacman database to build inputs and their providers.
# makepkg otherwise publishes the user's whole software inventory in .BUILDINFO.
db=$work/local
mkdir "$db"
cp /var/lib/pacman/local/ALPM_DB_VERSION "$db/"
for dep in base-devel cmake ninja pkgconf qt6-tools qt6-svg qt6-declarative hidapi systemd-libs; do
    pactree -ug "$dep"
done | awk -F'"' '/ -> / { print $4 }' | LC_ALL=C sort -u >"$work/deps"
pacman -Q | awk 'NR==FNR {wanted[$1]=1; next} $1 in wanted {print $1 "-" $2}' "$work/deps" - |
    while read -r package; do cp -r "/var/lib/pacman/local/$package" "$db/"; done
# makepkg records both working directories in .BUILDINFO. Use fixed private paths.
bwrap --die-with-parent --ro-bind / / --dev /dev --proc /proc --tmpfs /tmp \
    --bind "$work" /tmp/battery-build --bind "$work/packages" /tmp/packages \
    --ro-bind "$db" /var/lib/pacman/local --unshare-net --tmpfs /sys \
    --setenv PACKAGER "Battery Monitor" \
    --dir /tmp/home --setenv HOME /tmp/home --setenv PKGDEST /tmp/packages \
    --unsetenv XDG_CONFIG_HOME --unsetenv DBUS_SESSION_BUS_ADDRESS \
    --chdir /tmp/battery-build makepkg
for file in "$work"/packages/*.pkg.tar.zst; do
    target=$dest/${file##*/}
    if [[ -e $target ]]; then
        cmp "$file" "$target"
        echo "Reproduced ${file##*/}"
    else
        cp --no-clobber "$file" "$target"
    fi
done
