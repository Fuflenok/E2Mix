# Linux Mint setup

E2Mix targets Mint 22 with PipeWire/WirePlumber and the plain TOPPING E2x2 (152a:8752).

## Installation

```bash
sudo apt update
sudo apt install build-essential cmake pkg-config qt6-base-dev libhidapi-dev dpkg-dev python3 pipewire-bin pulseaudio-utils
bash install-linux.sh
```

The installer checks that E2Mix is not running, builds and tests the project, and installs the resulting Debian package. Quit E2Mix from its tray menu before updating. Keep your user session and presets; do not launch the mixer using `sudo`.

For a build without installation:

```bash
bash build-linux.sh
```

The Debian package is created in `build-linux/`. The package installs the desktop launcher, tray login entry, small Python helper and hardware-specific udev rule. If HID access is unavailable after installation, reconnect the interface, or reload the udev rules and reconnect:

```bash
sudo udevadm control --reload-rules
```

## Audio setup

When stereo pairs are enabled, E2Mix selects the **Pro Audio** profile for the E2x2 automatically and waits for all six input and output channels. Profile changes may briefly interrupt audio on the E2x2. Other sound cards are not modified; the Pro Audio profile remains selected when stereo pairs are stopped. Disable stereo pairs first if you want to select a different profile manually.

The audio helpers create named playback and capture pairs. They run in the background with the tray application. Stereo, Mono 1 and Mono 2 control the analog capture presentation. The hardware mix buses remain independent of the virtual stereo pairs. If a pair is unavailable, check the device profile and whether audio pairs are enabled in E2Mix.

The sample rate and quantum settings act on PipeWire's graph. Very small buffers at high sample rates may cause XRUNs depending on system load. The displayed HID meters are derived from hardware reports; POST mode is an estimate based on relevant software settings. Peaks from -1.0 to 0.0 dBFS use an amber warning; only positive HID levels or estimated positive post-gain levels trigger red OVER / EST OVER indicators (held for two seconds where applicable). HID does not expose a verified hardware clip flag, so these are level warnings, not proof of analog or digital waveform clipping.

## Presets and background operation

Close the window to hide it in the tray. Use **Quit E2Mix** to stop the background audio helpers entirely. Application login startup, audio-pair startup and mixer restoration are individually configurable. The software does not write presets into the interface's nonvolatile memory.

## Troubleshooting

- Verify the USB ID with `lsusb` and reconnect the device.
- If E2Mix remains on the waiting screen, check HID access and close any competing control application.
- Use `wpctl status` and `pw-top` to inspect routing and graph quantum without modifying the audio graph.
- Avoid posting unredacted diagnostic files or personal preset data.

For a historical development log, see [Linux development notes](docs/linux-development-notes.md).
