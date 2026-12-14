#!/bin/bash
# Builds C64Wizard.app for release and packs it in a DMG. See docs/DISTRIBUTION.md.
#
#   scripts/package-macos.sh [build-dir] [output-dir]
#
# Defaults: build-release/ and dist/ in the repository.
#
# Environment (all optional):
#   C64W_CODESIGN_IDENTITY    "Developer ID Application: Name (TEAMID)"; without it the app is
#                             signed ad hoc ("-"), which runs on this Mac only
#   C64W_NOTARY_PROFILE       a notarytool keychain profile (xcrun notarytool store-credentials)
#   or C64W_APPLE_ID, C64W_TEAM_ID, C64W_APP_PASSWORD
#                             notarization is only tried with a Developer ID identity and one
#                             of these; otherwise it's skipped
#   QT_PREFIX                 Qt's install prefix (default: brew --prefix qt)
#
# It never asks for or stores credentials; nothing is uploaded unless the notary variables
# are set.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="${1:-$ROOT/build-release}"
OUT="${2:-$ROOT/dist}"
IDENTITY="${C64W_CODESIGN_IDENTITY:--}"
QT_PREFIX="${QT_PREFIX:-$(brew --prefix qt 2>/dev/null || true)}"

say() { printf '\n== %s\n' "$*"; }
die() { printf 'package-macos: %s\n' "$*" >&2; exit 1; }

[[ -n "$QT_PREFIX" && -x "$QT_PREFIX/bin/macdeployqt" ]] || die "macdeployqt not found (set QT_PREFIX to Qt's prefix)"
VERSION="$(grep -m1 -E '^[[:space:]]*VERSION [0-9.]+' "$ROOT/CMakeLists.txt" | awk '{print $2}')"
[[ -n "$VERSION" ]] || VERSION="0.0.0"

say "Configuring ($BUILD)"
cmake -S "$ROOT" -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DC64W_BUILD_TESTS=OFF -DCMAKE_PREFIX_PATH="$QT_PREFIX" >/dev/null

say "Building"
cmake --build "$BUILD" --target C64Wizard

APP_SRC="$BUILD/bin/C64Wizard.app"
[[ -d "$APP_SRC" ]] || die "$APP_SRC was not built"
mkdir -p "$OUT"
STAGE="$OUT/stage"
rm -rf "$STAGE"
mkdir -p "$STAGE"
APP="$STAGE/C64Wizard.app"
cp -R "$APP_SRC" "$APP"

say "Adding the Qt frameworks (macdeployqt)"
"$QT_PREFIX/bin/macdeployqt" "$APP" -always-overwrite >"$OUT/macdeployqt.log" 2>&1 || {
  cat "$OUT/macdeployqt.log"; die "macdeployqt failed"; }
# Homebrew's Qt brings plugins for modules C64Wizard doesn't use (SVG and PDF images, the
# virtual keyboard); macdeployqt copies them without their frameworks. Drop such plugins.
FW="$APP/Contents/Frameworks"
while IFS= read -r -d '' plugin; do
  for fw in $(otool -L "$plugin" | awk '/@rpath\/Qt[A-Za-z]*\.framework/ {print $1}' | sed 's|@rpath/\([^/]*\.framework\).*|\1|'); do
    if [[ ! -d "$FW/$fw" ]]; then
      echo "dropping ${plugin#$APP/} (needs $fw)"
      rm -f "$plugin"
      break
    fi
  done
done < <(find "$APP/Contents/PlugIns" -name '*.dylib' -print0)
# and the frameworks only those plugins needed (QML, Quick ...), until nothing is unused
while :; do
  removed=0
  for fwdir in "$FW"/*.framework; do
    name="$(basename "$fwdir")"
    used=0
    while IFS= read -r -d '' bin; do
      [[ "$bin" == "$fwdir"/* ]] && continue
      otool -L "$bin" 2>/dev/null | grep -q "/$name/" && { used=1; break; }
    done < <(find "$APP/Contents/MacOS" "$FW" "$APP/Contents/PlugIns" -type f \( -path '*/Versions/A/*' -o -name '*.dylib' -o -path '*/MacOS/*' \) ! -path '*/Resources/*' ! -path '*/Headers/*' -print0)
    if [[ $used == 0 ]]; then echo "dropping unused $name"; rm -rf "$fwdir"; removed=1; fi
  done
  [[ $removed == 1 ]] || break
done
# every library the app loads must now be inside it
missing=0
while IFS= read -r -d '' bin; do
  file -b "$bin" | grep -q 'Mach-O' || continue
  while read -r dep; do
    case "$dep" in
      /usr/lib/*|/System/*) ;;
      @rpath/*) [[ -e "$FW/${dep#@rpath/}" ]] || { echo "unresolved: $dep in ${bin#$APP/}"; missing=1; } ;;
      @executable_path/*|@loader_path/*) ;;
      *) echo "outside the bundle: $dep in ${bin#$APP/}"; missing=1 ;;
    esac
  done < <(otool -L "$bin" | tail -n +2 | awk '{print $1}' | grep -vxF "$(otool -D "$bin" | tail -n +2)")
done < <(find "$APP/Contents/MacOS" "$APP/Contents/Frameworks" "$APP/Contents/PlugIns" -type f -print0)
[[ $missing == 0 ]] || die "the bundle still needs libraries from outside it (see above)"

say "Signing ($([[ "$IDENTITY" == "-" ]] && echo "ad hoc" || echo "$IDENTITY"))"
if [[ "$IDENTITY" == "-" ]]; then
  codesign --force --deep --sign - "$APP"
else
  codesign --force --deep --options runtime --timestamp --sign "$IDENTITY" "$APP"
fi
codesign --verify --deep --strict "$APP"

DMG="$OUT/C64Wizard-$VERSION.dmg"
say "Making $DMG"
ln -s /Applications "$STAGE/Applications"
rm -f "$DMG"
hdiutil create -volname "C64Wizard $VERSION" -srcfolder "$STAGE" -fs HFS+ -format UDZO -ov "$DMG" >/dev/null
[[ "$IDENTITY" == "-" ]] || codesign --force --timestamp --sign "$IDENTITY" "$DMG"

notary_args=()
if [[ -n "${C64W_NOTARY_PROFILE:-}" ]]; then
  notary_args=(--keychain-profile "$C64W_NOTARY_PROFILE")
elif [[ -n "${C64W_APPLE_ID:-}" && -n "${C64W_TEAM_ID:-}" && -n "${C64W_APP_PASSWORD:-}" ]]; then
  notary_args=(--apple-id "$C64W_APPLE_ID" --team-id "$C64W_TEAM_ID" --password "$C64W_APP_PASSWORD")
fi
if [[ "$IDENTITY" != "-" && ${#notary_args[@]} -gt 0 ]]; then
  say "Notarizing (this uploads the DMG to Apple)"
  xcrun notarytool submit "$DMG" "${notary_args[@]}" --wait
  xcrun stapler staple "$DMG"
  xcrun stapler validate "$DMG"
else
  say "Not notarized (needs C64W_CODESIGN_IDENTITY and notary credentials; see docs/DISTRIBUTION.md)"
fi

rm -rf "$STAGE"
say "Done: $DMG"
