#!/usr/bin/env bash
# Run a build or audit with six verified stock Arch inputs on the CachyOS host.
# No system install. Only the temporary root sees the alternative /usr and DB.
set -euo pipefail
cd "$(dirname "$0")/../.."
repo=$PWD
cache=$repo/build/packaging/baseline
mkdir -p "$cache" "$repo/build/evidence"
(cd "$cache" && sha256sum -c "$repo/packaging/arch/baseline.sha256")
mkdir -p dist
bwrap --die-with-parent --unshare-net --ro-bind / / --dev /dev --proc /proc --tmpfs /sys --tmpfs /tmp \
    --bind "$repo/build" "$repo/build" --bind "$repo/dist" "$repo/dist" \
    --dir /tmp/home --setenv HOME /tmp/home --unsetenv DBUS_SESSION_BUS_ADDRESS \
    --unsetenv XDG_RUNTIME_DIR --chdir "$repo" bash -euo pipefail -s -- "$@" <<'STAGE'
mkdir -p /tmp/{root,db/local,packages,empty}
while read -r hash file; do
    cp "build/packaging/baseline/$file" /tmp/packages/
    bsdtar -xf "/tmp/packages/$file" -C /tmp/root usr
done <packaging/arch/baseline.sha256
# Keep package data separate from the extracted files, including all hooks.
printf '[options]\nArchitecture = auto\nLocalFileSigLevel = Optional\n' >/tmp/pacman.conf
fakeroot pacman --config /tmp/pacman.conf --root /tmp/empty --dbpath /tmp/db --cachedir /tmp/packages \
    --logfile /tmp/pacman.log --noconfirm --noscriptlet --dbonly -Udd /tmp/packages/*.zst
# Fill the remaining metadata from the host for makepkg and pacman -Q.
while read -r name ver; do
    case $name in glibc|libstdc++|libgcc|qt6-declarative|qt6-svg|hidapi) continue;; esac
    cp -r "/var/lib/pacman/local/$name-$ver" /tmp/db/local/
done < <(pacman -Q)
mounts=(--overlay-src /usr --overlay-src /tmp/root/usr --ro-overlay /usr)
if ! grep -qw overlay /proc/filesystems; then
    # A kernel without overlayfs can bind individual replacements when the
    # host tree has exactly the required paths and symlink targets.
    mounts=()
    while IFS= read -r -d '' source; do
        target=${source#/tmp/root}
        if [[ -L $source ]]; then
            [[ -L $target && $(readlink "$source") == "$(readlink "$target")" ]] || exit 1
        elif [[ -f $source ]]; then
            [[ -f $target && ! -L $target ]] || exit 1
            if ! cmp -s "$source" "$target"; then mounts+=(--ro-bind "$source" "$target"); fi
        else
            [[ -d $target && ! -L $target ]] || exit 1
        fi
    done < <(find /tmp/root/usr -print0)
fi
bwrap --die-with-parent --bind / / --dev /dev --proc /proc "${mounts[@]}" \
    --ro-bind /tmp/db/local /var/lib/pacman/local --chdir "$PWD" \
    bash -euc '
        readelf -n /usr/lib/Scrt1.o | grep -E "ISA needed: x86-64-baseline$"
        pacman -Q glibc libstdc++ libgcc qt6-declarative qt6-svg hidapi
        exec "$@"
    ' -- "$@"
STAGE
