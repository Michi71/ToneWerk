#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Michi71
#
# Installs the plugins of this zip for the current user: ./install.sh
# Run it again with a newer zip to update.
set -eu

if [ -n "${SUDO_USER:-}" ]; then
  echo "Run this without sudo: it installs into your home folder." >&2
  exit 1
fi

cd "$(dirname "$0")"
found=
for plugin in VST3/*.vst3 CLAP/*.clap LV2/*.lv2; do
  [ -e "$plugin" ] || continue
  found=1
  name=${plugin##*/}
  dir=$HOME/.${name##*.}
  mkdir -p "$dir"
  # Copy first, then swap: a full disk keeps the old version, and a running host keeps the file it has open.
  rm -rf "$dir/.$name.new"
  cp -R "$plugin" "$dir/.$name.new"
  rm -rf "${dir:?}/$name"
  mv "$dir/.$name.new" "$dir/$name"
  echo "Installed $dir/$name"
done
[ -n "$found" ] || { echo "No plugins next to $0: unpack the whole zip first." >&2; exit 1; }

echo "Rescan the plugins in your host. The standalone app needs no installation, start it from the folder Standalone."
