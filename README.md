# Dell Inspiron 20 3048 Screen Toggle
Note from @tynewlin: I had Codex write this code because my Dell 3048 side buttons were all functional except for the one which is supposed to trigger the Dell OSD settings menu, except that software is Windows-specific. This code give the button a display sleep/wake function to reduce LCD burn-in and power consumption while running tasks for hours or days. This does not restore the Dell OSD settings menu (long press), only the display sleep/wake function (short press). If this helped, great! I am working on a native OSD menu to be toggled by the long press, and navigated by the two backlight brightness buttons with the OSD button being the selector toggle. I will post the updated version as a separate repository.

This Linux helper listens to the Dell Inspiron 20 3048's WMI input device and
toggles the built-in panel between DPMS off and on when the display button is
pressed. It waits 300 ms after the latest event before changing display power
and coalesces repeats during its 800 ms re-arm window. It does not modify the
panel firmware or provide Dell's other OSD features.

The Linux kernel's `dell_wmi_aio` driver reports the button as either
`KEY_DISPLAYTOGGLE` or `KEY_SWITCHVIDEOMODE`. This helper reads those events
directly from the `Dell AIO WMI hotkeys` input device, then runs
`kscreen-doctor --dpms off/on`. It does not grab the input device. The display
also wakes on ordinary keyboard or mouse activity. The helper avoids opening a
Wayland window and writes timestamped diagnostics to
`~/.local/state/dell-3048-screen-toggle.log`.

## Install

Run `./install.sh`. It builds into this directory, installs the executable in
`~/.local/bin`, and adds a KDE autostart entry. The helper becomes active after
the next login. To start it in the current session without holding the
terminal open, run:

```sh
~/.local/bin/dell-3048-screen-toggle --background
```

Requires CachyOS KDE Plasma on Wayland, CMake, Qt 6 Core, and `kscreen-doctor`.
If the helper logs `Permission denied`, install the device rule once:

```sh
sudo ./install-udev.sh
```

This creates the `dell-aio-hotkeys` group and grants that group read access
only to the Dell AIO WMI event node. Log out and back in after installing the
rule so the new group membership takes effect. Then start the helper as your
normal user.

## Remove

Run `./uninstall.sh`, then log out and back in. Remove the device rule and
group with `sudo ./uninstall-udev.sh` when you no longer need the helper.

## Scope and compatibility

This helper was developed for a Dell Inspiron 20 Model 3048 running CachyOS
with KDE Plasma on Wayland. It provides the display button's screen power
toggle; it is not a replacement for Dell's Windows OSD package or its other
features. Other Dell AIO models may use different WMI events.

## License

This project is licensed under the MIT License. See [LICENSE](LICENSE).

## Credits

- Project prompt and hardware testing: tynewlin
- Code implementation assistance: OpenAI Codex
