#!/bin/bash
# Builds Meguri.app from the already-compiled release binary and zips it.
# Run on macOS after `cargo build --release` inside launcher-app/.
#   ./build-mac.sh [version]      (default: version from Cargo.toml)
# Requires: resources/GMStart.exe (copied from the Windows build), ../packaging/mac/meguri-mac.command,
# ../assets/meguri-icon1.png.
# Env overrides: BIN (path to meguri-launcher), OUT_DIR (default ./dist).
set -euo pipefail

ROOT="$(cd "$(dirname "$0")" && pwd)"
VERSION="${1:-$(sed -n 's/^version *= *"\(.*\)"/\1/p' "$ROOT/Cargo.toml" | head -1)}"
[ -n "$VERSION" ] || { echo "Cannot determine version" >&2; exit 1; }

BIN="${BIN:-$ROOT/target/release/meguri-launcher}"
[ -f "$BIN" ] || { echo "Missing binary: $BIN (run cargo build --release first)" >&2; exit 1; }
GMSTART="$ROOT/resources/GMStart.exe"
[ -f "$GMSTART" ] || { echo "Missing $GMSTART (copy bin/GMStart.exe from the Windows build)" >&2; exit 1; }
# The app's Inject button runs this exact script; it is bundled unmodified next to GMStart.exe.
COMMAND="$ROOT/../packaging/mac/meguri-mac.command"
[ -f "$COMMAND" ] || { echo "Missing $COMMAND" >&2; exit 1; }
ICON="$ROOT/../assets/meguri-icon1.png"
[ -f "$ICON" ] || { echo "Missing $ICON" >&2; exit 1; }

OUT_DIR="${OUT_DIR:-$ROOT/dist}"
APP="$OUT_DIR/Meguri.app"
rm -rf "$APP"
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources"

cp "$BIN" "$APP/Contents/MacOS/meguri-launcher"
chmod +x "$APP/Contents/MacOS/meguri-launcher"
cp "$GMSTART" "$APP/Contents/Resources/GMStart.exe"
cp "$COMMAND" "$APP/Contents/Resources/meguri-mac.command"
chmod +x "$APP/Contents/Resources/meguri-mac.command"
sed "s/__VERSION__/$VERSION/g" "$ROOT/macos/Info.plist" > "$APP/Contents/Info.plist"

# App icon from the PNG shared with the in-game menu.
ICONSET="$OUT_DIR/AppIcon.iconset"
rm -rf "$ICONSET"
mkdir -p "$ICONSET"
for size in 16 32 128 256 512; do
    sips -z "$size" "$size" "$ICON" --out "$ICONSET/icon_${size}x${size}.png" >/dev/null
    double=$((size * 2))
    sips -z "$double" "$double" "$ICON" --out "$ICONSET/icon_${size}x${size}@2x.png" >/dev/null
done
iconutil -c icns "$ICONSET" -o "$APP/Contents/Resources/AppIcon.icns"
rm -rf "$ICONSET"

# Ad-hoc signature: enough for Apple Silicon to run it, not notarized (Gatekeeper warns on first open).
codesign --force --deep --sign - "$APP"

ZIP="$OUT_DIR/Meguri-macOS-v$VERSION.zip"
rm -f "$ZIP"
ditto -c -k --keepParent "$APP" "$ZIP"
sha256sum "$ZIP" 2>/dev/null || shasum -a 256 "$ZIP"
echo "Built: $APP"
echo "Zip:   $ZIP"
