#!/usr/bin/env bash
# Make the application's icon for each desktop platform from its two sources in app-icon/:
#
#   Kirpich.icon       the Icon Composer document, compiled by actool into app-icon/macos/
#   kirpich-icon.png   the 1024 x 1024 picture, scaled into app-icon/windows/kirpich.ico and app-icon/linux/
#
# Runs on a Mac with Xcode installed: actool ships with Xcode, not with the command line tools, and sips with macOS.
# The build uses what this makes and needs neither, so run it again after changing either source and commit what
# it changes.
#
#   scripts/make-app-icons.sh

set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
icon="$root/app-icon"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

# macOS: the asset catalog macOS 26 and later draw the icon from, and the .icns earlier releases read. Both are named
# Kirpich, as the bundle's Info.plist names them (cmake/KirpichBundleInfo.plist.in).
mkdir -p "$work/macos" "$icon/macos"
xcrun actool "$icon/Kirpich.icon" \
    --compile "$work/macos" \
    --app-icon Kirpich \
    --enable-on-demand-resources NO \
    --development-region en \
    --target-device mac \
    --platform macosx \
    --minimum-deployment-target 11.0 \
    --output-partial-info-plist "$work/partial-info.plist" \
    --output-format human-readable-text >/dev/null
cp "$work/macos/Assets.car" "$work/macos/Kirpich.icns" "$icon/macos/"

# Windows: one .ico holding the picture at every size Explorer and the taskbar ask for, each stored as a PNG.
sizes=(16 24 32 48 64 128 256)
for size in "${sizes[@]}"; do
    sips -z "$size" "$size" "$icon/kirpich-icon.png" --out "$work/$size.png" >/dev/null
done
mkdir -p "$icon/windows"
python3 - "$icon/windows/kirpich.ico" "$work" "${sizes[@]}" <<'PYTHON'
import pathlib
import struct
import sys

out, work, sizes = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]), [int(s) for s in sys.argv[3:]]
images = [(work / f"{size}.png").read_bytes() for size in sizes]
header = struct.pack("<HHH", 0, 1, len(images))
offset = len(header) + 16 * len(images)
entries = b""
for size, image in zip(sizes, images):
    side = 0 if size == 256 else size  # a side of 256 is written as 0
    entries += struct.pack("<BBBBHHII", side, side, 0, 0, 1, 32, len(image), offset)
    offset += len(image)
out.write_bytes(header + entries + b"".join(images))
PYTHON

# Linux: the picture the game sets on its window, which is all the desktop shows for it.
mkdir -p "$icon/linux"
sips -z 256 256 "$icon/kirpich-icon.png" --out "$icon/linux/kirpich-window-icon.png" >/dev/null

echo "Made app-icon/macos/Assets.car, app-icon/macos/Kirpich.icns, app-icon/windows/kirpich.ico and"
echo "app-icon/linux/kirpich-window-icon.png."
