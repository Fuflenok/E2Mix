# E2Mix

A native, unofficial control application for the **TOPPING E2x2** USB audio interface on Linux, written in C++20 with a Qt 6 interface and a small Python helper for PipeWire.

![E2Mix 0.29.0 Studio interface (offline demonstration, Windows build)](docs/studio-preview.png)

## Features

- Three hardware mixer buses (Mix A/B/C), per-channel gain, pan, mute, solo, phase and stereo linking.
- Routing for Analog 1/2, Playback 1/2, 3/4 and 5/6, Loopback 1/2 and 3/4, and Output 1/2.
- Input gain, MON, 48V and INST, headphone gain, line/headphone enable, and read-only physical Monitor Mix position.
- Live HID signal meters, estimated post-gain levels, peak/clip hold, preset save/restore and USB reconnect handling.
- PipeWire stereo playback/loopback devices, stereo or mono analog capture, sample rate and quantum controls, optional login startup and tray operation.
- Fixed interface scaling, precise numeric input, wheel adjustment and one-step mixer undo.

## Compatibility

- Intended for Linux Mint 22 with PipeWire and WirePlumber; ALSA's existing USB audio driver carries the audio stream.
- Tested on the plain E2x2 (USB VID:PID **152a:8752**). E2x2 OTG and other TOPPING models are not supported.
- Hardware control uses HID, not a replacement kernel driver. Some state is last-known or command-sent rather than full device readback; POST meters are estimates, not calibrated hardware post-fader measurements.
- A Windows development build is retained for protocol/UI tests. It does not replace the proprietary Windows audio driver.

Development version: **0.29.0**. Automated Windows UI, HID, routing and Python tests passed for this version; the Linux build and hardware behavior of this latest version still require verification on Mint.

## Install on Linux Mint

Clone this repository or download its source, then open a terminal in the project directory:

```bash
sudo apt update
sudo apt install build-essential cmake pkg-config qt6-base-dev libhidapi-dev dpkg-dev python3 pipewire-bin pulseaudio-utils
bash install-linux.sh
```

Quit any older E2Mix instance via its tray menu before installing. Unplug and reconnect the audio interface after installation if needed. Run E2Mix as your regular user, select the device's **Pro Audio** profile where required, and open the mixer from the application menu.

See [Linux setup and troubleshooting](LINUX.md) for additional information. The installer builds a local `.deb`; there is no vendor firmware, Windows driver DLL, or binary package committed to this repository.

## Build and tests

```bash
bash build-linux.sh
```

This builds the application, runs the native tests and Python unit tests, and produces a Debian package under `build-linux/`. No attached E2x2 is required for these tests; physical verification is separate.

On Windows, Visual Studio Build Tools with C++20 support and the Windows SDK are required. The existing `build.cmd` can build `main.cpp` for Windows development testing.

## Project structure

| Path | Purpose |
| --- | --- |
| `main.cpp`, `layout.inc`, `platform.inc` | Native Studio interface and application lifecycle |
| `model.h`, `routing.h`, `routing.inc`, `live.h` | Mixer state, tested HID commands and serialized writes |
| `telemetry.h`, `device.h` | E2x2 identification and HID telemetry |
| `mint.py`, `pipewire.inc` | Linux audio graph and system control |
| `workspace.h`, `startup.inc` | Presets, session persistence and reconnect |
| `test_*.cpp`, `test_clock.py` | Offline tests |
| `e2mix-update.py` | Optional local ZIP updater |

See [development history](docs/development-notes.md) for historical implementation notes.

## License

GPL-3.0-only. See [LICENSE](LICENSE). E2Mix is an independent project and is not affiliated with or endorsed by TOPPING. TOPPING and E2x2 names are used solely to identify compatible hardware.
