#!/bin/bash
# Installs GPP Link for MPC 3 controller mode (VST3 and AU) for your user, so MPC 3, Logic,
# Ableton, Studio One and other DAWs find it. By BeatsbyLonza.
cd "$(dirname "$0")"
VST3="$HOME/Library/Audio/Plug-Ins/VST3"
AU="$HOME/Library/Audio/Plug-Ins/Components"
mkdir -p "$VST3" "$AU"
rm -rf "$VST3/GPP-Link.vst3" "$AU/GPP-Link.component"
cp -R "GPP-Link.vst3" "$VST3/"
cp -R "GPP-Link.component" "$AU/"
# downloaded files are quarantined by macOS; these are ours, so lift it
xattr -dr com.apple.quarantine "$VST3/GPP-Link.vst3" "$AU/GPP-Link.component" 2>/dev/null
# make Logic and GarageBand see the new AU without a restart
killall -9 AudioComponentRegistrar 2>/dev/null
echo
echo "GPP Link (for MPC 3 controller mode) is installed:"
echo "  VST3: $VST3/GPP-Link.vst3"
echo "  AU:   $AU/GPP-Link.component"
echo
echo "Restart MPC 3 (or rescan plugins), then add GPP Link by BeatsbyLonza to any track."
echo "Keep the GPP Link hub running on this computer. You can close this window."
