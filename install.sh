#!/usr/bin/env bash
set -euo pipefail

project_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
build_dir="$project_dir/build"
install_dir="$HOME/.local"
application_dir="$install_dir/share/applications"
desktop_dir="$HOME/.config/autostart"

cmake -S "$project_dir" -B "$build_dir" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$install_dir"
cmake --build "$build_dir" --parallel
cmake --install "$build_dir"

mkdir -p "$application_dir" "$desktop_dir"
cat > "$application_dir/dell-3048-screen-toggle.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=Dell Inspiron 20 3048 Screen Toggle
Comment=Toggle the Dell all-in-one display power when its button is pressed
Exec=$install_dir/bin/dell-3048-screen-toggle --background
TryExec=$install_dir/bin/dell-3048-screen-toggle
Terminal=false
StartupNotify=false
EOF
cp "$application_dir/dell-3048-screen-toggle.desktop" "$desktop_dir/dell-3048-screen-toggle.desktop"
cat >> "$desktop_dir/dell-3048-screen-toggle.desktop" <<'EOF'
X-KDE-autostart-enabled=true
EOF

if command -v kbuildsycoca6 >/dev/null 2>&1; then
    kbuildsycoca6 --noincremental >/dev/null
fi

printf 'Installed. The helper starts on next login; start it now with:\n  %s/bin/dell-3048-screen-toggle --background\n' "$install_dir"
