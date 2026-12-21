#!/bin/bash
# Installs (or updates) every World Is Bond plugin on this Mac, with no Apple warning.
# Files downloaded by curl are never flagged by macOS, unlike browser downloads.
# Usage:  curl -fsSL https://raw.githubusercontent.com/armyzennbeats-sys/lowflow/main/install.sh | bash
set -e

# repo:PluginName - add new plugins here
PLUGINS="lowroll:LowRoll lowflow:LowFlow cordz:Cordz thedrop:TheDrop carve:CARVE"

VST3="$HOME/Library/Audio/Plug-Ins/VST3"
AU="$HOME/Library/Audio/Plug-Ins/Components"
mkdir -p "$VST3" "$AU"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

for entry in $PLUGINS; do
  repo="${entry%%:*}"
  name="${entry##*:}"
  echo "Downloading $name..."
  if ! curl -fsSL -o "$TMP/$name.zip" "https://github.com/armyzennbeats-sys/$repo/releases/latest/download/$name-macOS.zip"; then
    echo "  $name could not be downloaded, skipped"
    continue
  fi
  ditto -x -k "$TMP/$name.zip" "$TMP/$name"
  rm -rf "$VST3/$name.vst3" "$AU/$name.component"
  cp -R "$TMP/$name/$name/$name.vst3" "$VST3/"
  cp -R "$TMP/$name/$name/$name.component" "$AU/"
  xattr -cr "$VST3/$name.vst3" "$AU/$name.component"
  echo "  $name installed"
done

# Clear the flag from any copies that were downloaded with a browser earlier
for f in "$HOME/Downloads"/*/*.vst3 "$HOME/Downloads"/*.vst3; do
  [ -e "$f" ] && xattr -cr "$f" 2>/dev/null || true
done

# Older copies in the Mac-wide folder (/Library) win over the new ones in FL Studio; remove them.
OLD=""
for entry in $PLUGINS; do
  name="${entry##*:}"
  for f in "/Library/Audio/Plug-Ins/VST3/$name.vst3" "/Library/Audio/Plug-Ins/Components/$name.component"; do
    [ -e "$f" ] && OLD="$OLD $f"
  done
done
if [ -n "$OLD" ]; then
  echo ""
  echo "Removing old copies from the Mac-wide plug-in folder:$OLD"
  echo "macOS will ask for your Mac login password (nothing shows while you type)."
  sudo rm -rf $OLD < /dev/tty && echo "  old copies removed" || echo "  could not remove them; see INSTALL.txt"
fi

killall -9 AudioComponentRegistrar 2>/dev/null || true
echo ""
echo "ALL INSTALLED. In FL Studio: Options > Manage plugins > Find installed plugins."
