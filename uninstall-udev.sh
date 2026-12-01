#!/usr/bin/env bash
set -euo pipefail

if [[ "$EUID" -ne 0 ]]; then
    printf 'Run this script with sudo: sudo %s\n' "$0" >&2
    exit 1
fi

target_user="${SUDO_USER:-}"
group_name="dell-aio-hotkeys"
rules_file="/etc/udev/rules.d/71-dell-3048-wmi-hotkeys.rules"

rm -f "$rules_file"
udevadm control --reload-rules
udevadm trigger --subsystem-match=input --action=change
udevadm settle

if [[ -n "$target_user" && "$target_user" != root ]] && getent group "$group_name" >/dev/null; then
    gpasswd --delete "$target_user" "$group_name" || true
fi

if getent group "$group_name" >/dev/null; then
    groupdel "$group_name"
fi

printf 'Removed the Dell AIO input rule and helper group. Log out and back in.\n'
