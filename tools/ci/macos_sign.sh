#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Michi71
#
# Signs the macOS bundles in a build's artefacts folder (VST3, AU, CLAP and the
# standalone app) with the hardened runtime, and notarizes and staples them when
# the notary's key is given. See docs/signing.md.
#
#   tools/ci/macos_sign.sh <artefacts folder>
#
# None of the bundles needs entitlements: the app has no audio input and loads no
# foreign library.
#
# SIGN_IDENTITY: the "Developer ID Application" identity in a keychain, or "-"
#   to sign ad hoc (to try this script; nothing is notarized then).
# NOTARY_KEY_PATH, NOTARY_KEY_ID, NOTARY_ISSUER_ID: an App Store Connect API
#   key; without them the bundles are signed only.
set -euo pipefail

folder=${1:?the artefacts folder}
identity=${SIGN_IDENTITY:?SIGN_IDENTITY}

bundles=()
for b in "$folder"/VST3/*.vst3 "$folder"/AU/*.component "$folder"/CLAP/*.clap "$folder"/Standalone/*.app; do
  [ -e "$b" ] && bundles+=("$b")
done
[ ${#bundles[@]} -gt 0 ] || { echo "no bundles in $folder" >&2; exit 1; }

timestamp=--timestamp
[ "$identity" = "-" ] && timestamp=--timestamp=none

for b in "${bundles[@]}"; do
  codesign --force --options runtime $timestamp --sign "$identity" "$b"
  codesign --verify --strict --verbose=2 "$b"
done

if [ "$identity" = "-" ] || [ -z "${NOTARY_KEY_PATH:-}" ]; then
  echo "Signed; not notarized."
  exit 0
fi

: "${NOTARY_KEY_ID:?NOTARY_KEY_ID}" "${NOTARY_ISSUER_ID:?NOTARY_ISSUER_ID}"
work=$(mktemp -d)
mkdir "$work/bundles"
for b in "${bundles[@]}"; do ditto "$b" "$work/bundles/$(basename "$b")"; done
ditto -c -k --keepParent "$work/bundles" "$work/notarize.zip"
xcrun notarytool submit "$work/notarize.zip" --key "$NOTARY_KEY_PATH" --key-id "$NOTARY_KEY_ID" \
  --issuer "$NOTARY_ISSUER_ID" --wait --timeout 30m --output-format json | tee "$work/result.json"
if ! grep -q '"status" *: *"Accepted"' "$work/result.json"; then
  id=$(sed -n 's/.*"id" *: *"\([^"]*\)".*/\1/p' "$work/result.json" | head -1)
  [ -n "$id" ] && xcrun notarytool log "$id" --key "$NOTARY_KEY_PATH" --key-id "$NOTARY_KEY_ID" --issuer "$NOTARY_ISSUER_ID"
  echo "Notarization was not accepted." >&2
  exit 1
fi
for b in "${bundles[@]}"; do
  xcrun stapler staple "$b"
  xcrun stapler validate "$b"
done
spctl --assess --type execute --verbose=2 "$folder"/Standalone/*.app
rm -rf "$work"
echo "Signed, notarized and stapled."
