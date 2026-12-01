#!/usr/bin/env bash
# Local aarch64 testing only; redistribution review is still outstanding.
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
base='https://repo.sailfishos.org/obs/sailfishos:/chum/5.0_aarch64/aarch64'
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
for tool in curl rpm2cpio cpio patchelf; do command -v "$tool" >/dev/null || { echo "Missing $tool" >&2; exit 1; }; done
mkdir -p "$tmp/extracted" "$tmp/private/lib" "$tmp/private/qml/MapboxMap"
for rpm in mapboxgl-qml-3.2.1-1.8.1.bso.aarch64.rpm qmaplibregl-3.0.0+git2-1.8.1.bso.aarch64.rpm; do
    curl -fL --retry 2 "$base/$rpm" -o "$tmp/$rpm"
    (cd "$tmp/extracted" && rpm2cpio "$tmp/$rpm" | cpio -id --no-absolute-filenames)
done
cp "$tmp/extracted/usr/lib64/qt5/qml/MapboxMap/"{qmldir,MapboxMapGestureArea.qml,libqmlmapboxglplugin.so} "$tmp/private/qml/MapboxMap/"
cp -L "$tmp/extracted/usr/lib64/libQMapLibre.so.3" "$tmp/private/lib/libQMapLibre.so.3"
sed -i 's/QtPositioning 5.3/QtPositioning 5.4/g' "$tmp/private/qml/MapboxMap/MapboxMapGestureArea.qml"
patchelf --set-rpath '$ORIGIN/../../lib' "$tmp/private/qml/MapboxMap/libqmlmapboxglplugin.so"
chmod 0644 "$tmp/private/lib/libQMapLibre.so.3" "$tmp/private/qml/MapboxMap/"*
mkdir -p "$root/private-map"
cp -a "$tmp/private/." "$root/private-map/"
echo "Private aarch64 map renderer staged in private-map/ for local testing."
echo "Do not redistribute until corresponding source and licensing requirements are satisfied."
