#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
fail() { echo "$*" >&2; exit 1; }
sign=()
suffix="-LOCAL-ONLY"
mode=${1:-}
case $mode in
  local) ;;
  unsigned) suffix="" ;;
  release)
    : "${DEVELOPER_ID:?Set the certificate name suffix including (TEAMID)}"
    : "${NOTARY_PROFILE:?Set the notarytool Keychain profile}"
    sign=(--sign "Developer ID Installer: $DEVELOPER_ID" --timestamp)
    suffix=""
    ;;
  *) fail "Usage: $0 local|unsigned|release" ;;
esac

build=${BUILD_DIR:-build}
if [[ $mode != local ]]; then
    grep -qx 'SHAPERSHELL_INSTALL_AFTER_BUILD:BOOL=OFF' "$build/CMakeCache.txt" ||
        fail "Configure with -DSHAPERSHELL_INSTALL_AFTER_BUILD=OFF first"
    cmake --build "$build" --config Release --target ShaperShell_AU ShaperShell_VST3
fi
src="$build/src/plugin/ShaperShell_artefacts/Release"
out="$build/packages"
mkdir -p "$out"
tmp=$(mktemp -d "$out/.stage.XXXXXXXX")
trap 'rm -rf "$tmp"' EXIT
version=$(awk '/^project\(ShaperShell VERSION / {print $3}' CMakeLists.txt)
[[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || fail "Missing project version"

component() {
    local format=$1 folder=$2 ext=$3 id=$4
    local root="$tmp/$format" name="Unbox.$ext"
    local bundle="$root/$name" plist="$tmp/$format.plist"
    mkdir "$root"
    ditto --norsrc --noextattr "$src/$format/$name" "$bundle"
    [[ $(plutil -extract CFBundleShortVersionString raw "$bundle/Contents/Info.plist") == "$version" ]] || fail "Rebuild $format for $version"
    lipo "$bundle/Contents/MacOS/Unbox" -verify_arch arm64
    if [[ $mode == release ]]; then
        codesign --force --options runtime --timestamp --sign "Developer ID Application: $DEVELOPER_ID" "$bundle"
    fi
    codesign --verify --strict "$bundle"
    pkgbuild --analyze --root "$root" "$plist"
    plutil -replace 0.BundleIsRelocatable -bool NO "$plist"
    pkgbuild --root "$root" --component-plist "$plist" --identifier "com.seto.shapershell.$id" \
        --version "$version" --install-location "/Library/Audio/Plug-Ins/$folder" "$tmp/$format.pkg"
}
component AU Components component au
component VST3 VST3 vst3 vst3

name="Unbox-$version-arm64$suffix.pkg"
pkg="$tmp/$name"
productbuild --distribution packaging/Distribution.xml --resources packaging/resources \
    --package-path "$tmp" ${sign[@]+"${sign[@]}"} "$pkg"
pkgutil --expand-full "$pkg" "$tmp/check"
for pair in AU:component VST3:vst3; do
    format=${pair%:*}
    bundle="Unbox.${pair#*:}"
    unpacked="$tmp/check/$format.pkg/Payload/$bundle"
    diff -qr "$tmp/$format/$bundle" "$unpacked"
    codesign --verify --strict "$unpacked"
done
[[ $(installer -dominfo -pkg "$pkg") == CurrentUserHomeDirectory ]] || fail "Unexpected install domain"
installer -showChoicesXML -pkg "$pkg" -target CurrentUserHomeDirectory > "$tmp/choices.plist"
for format in AU VST3; do
    grep -Fq "#$format.pkg" "$tmp/choices.plist" || fail "Inactive package: $format"
done
if [[ $mode == release ]]; then
    pkgutil --check-signature "$pkg"
    xcrun notarytool submit "$pkg" --keychain-profile "$NOTARY_PROFILE" --wait --no-progress --output-format plist > "$tmp/result.plist"
    plutil -p "$tmp/result.plist"
    [[ $(plutil -extract status raw "$tmp/result.plist") == Accepted ]] || fail "Notarization failed"
    xcrun stapler staple "$pkg"
    xcrun stapler validate "$pkg"
    spctl --assess --type install --verbose "$pkg"
fi
mv "$pkg" "$out/$name"
(cd "$out" && shasum -a 256 "$name" > "$name.sha256")
echo "$out/$name"
