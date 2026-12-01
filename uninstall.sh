#!/usr/bin/env bash
set -euo pipefail

rm -f "$HOME/.config/autostart/dell-3048-screen-toggle.desktop"
rm -f "$HOME/.local/share/applications/dell-3048-screen-toggle.desktop"
rm -f "$HOME/.local/bin/dell-3048-screen-toggle"
printf 'Removed the helper and its autostart entry. Log out and back in to stop it.\n'
