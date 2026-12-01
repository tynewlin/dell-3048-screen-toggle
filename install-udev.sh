#!/usr/bin/env bash
set -euo pipefail

if [[ "$EUID" -ne 0 ]]; then
    printf 'Run this script with sudo: sudo %s\n' "$0" >&2
    exit 1
fi

target_user="${SUDO_USER:-}"
if [[ -z "$target_user" || "$target_user" == root ]]; then
    printf 'Run this script with sudo from the desktop user account.\n' >&2
    exit 1
fi

project_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
group_name="dell-aio-hotkeys"
rules_file="/etc/udev/rules.d/71-dell-3048-wmi-hotkeys.rules"

if ! getent group "$group_name" >/dev/null; then
    groupadd --system "$group_name"
fi

usermod --append --groups "$group_name" "$target_user"
install -D -m 0644 "$project_dir/udev/71-dell-3048-wmi-hotkeys.rules" "$rules_file"
udevadm control --reload-rules
udevadm trigger --subsystem-match=input --action=change
udevadm settle

printf 'Installed the Dell AIO input rule and added %s to %s. Log out and back in before starting the helper.\n' \
    "$target_user" "$group_name"
