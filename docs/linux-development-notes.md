# E2Mix 0.21 — Linux Mint (first hardware test)

For the plain TOPPING E2x2 (USB 152a:8752), not E2x2 OTG.
This archive contains source and a native Mint build script, not a precompiled Linux binary. Versions through 0.21 were tested by the user on Linux Mint. The new hardware controls in 0.22 still need a physical E2x2 test. No vendor firmware or driver DLL is included.

## Build and install

Quit any older E2Mix process completely (in 0.21 and later use the tray menu > Quit E2Mix). If you already built 0.18, you can skip installing the build dependencies.

Open a terminal in the extracted directory:

```bash
sudo apt update
sudo apt install build-essential cmake pkg-config qt6-base-dev libhidapi-dev dpkg-dev python3 pipewire-bin pulseaudio-utils
bash build-linux.sh
sudo apt install ./build-linux/e2mix_0.29.0_amd64.deb
```

Alternatively, with build dependencies already installed, run bash install-linux.sh to build, test and install in one command. On other architectures use the actual filename printed by the script. It builds, runs unit tests and creates a local Debian package. If a command fails, stop and send the complete terminal output.

Reload rules and unplug/replug the E2x2 before launching the mixer:
```bash
sudo udevadm control --reload-rules
E2Mix
```

Launch E2Mix from the application menu or the terminal as your regular user. Do not use sudo to run E2Mix. The installed udev rule grants the active local desktop user access to this specific HID device only. Linux Mint 22 with PipeWire is the intended environment; on a system using PulseAudio alone, the USB mixer may work but the PipeWire audio tools will not.

## Background and login startup

The Debian package contains the application launcher, icon, udev rule, and a standard XDG desktop autostart entry. At the next desktop login E2Mix starts in the tray with audio pairs enabled by default, without opening the mixer window. Closing the window hides it while the six virtual devices remain active. Click the tray icon or launch E2Mix again from the menu to show the same instance. Tray > Quit E2Mix or Settings > Quit E2Mix exits and removes the temporary nodes. If no tray is available, the window opens normally.

Settings > Start E2Mix on login controls the desktop login entry for the current user. Settings > Start audio pairs automatically controls the automatic pair startup. Neither setting launches an application as root or switches the ALSA/PipeWire profile. Pro Audio must already be selected. The package post-install step reloads udev rules; replug the card if the rule has not yet been applied.

## Device settings and signal meters (0.22)

Settings > Device settings: Brightness (Dim / Normal / Bright), Automatic standby and Mobile applications. E2x2 startup captures report addresses 0x100A, 0x100B and 0x100C; the vendor E2x2-specific setting handlers send the same addresses. Values are range checked. A star means the command was sent but no later readback arrived; Unknown means no state was received for this connection. The app does not force any of these settings at startup. Mobile mode may alter connection behavior; leave it off unless required.

The POST (est.) / HID dBFS button switches between approximate fader/mute-adjusted indicators (default) for input, mix channels, loopbacks and Output 1/2, and the unchanged hardware HID reports. On the tested E2x2 the Output HID report remains active with the master fader fully down, unlike the physical LED. Therefore the POST estimate includes the output master attenuation. Raw readings are shared between the three mixes; the card does not provide verified separate post-fader readings for each mix. The raw signal reference is shown only in HID mode, so a muted POST meter is fully dark. Numeric readings are in dB; `--` means a report is missing or stale, not silence. A muted channel can still show its input signal in HID mode.

Test brightness visually, test standby with no active audio, and check each playback/capture pair in HID mode with a signal. In POST mode move/mute the faders, especially the Output master: at -90 dB it must indicate -inf and have no bar. Switch to HID to confirm the unmodified measurement. Report any pair showing `--` despite an active signal. The 0.23 correction needs a physical Linux test at multiple output fader positions; intermediate levels are estimates.

## Presets (0.24)

SAVE PRESET stores the local mixer workspace in the application configuration presets folder by default. PRESETS lists saved .e2mix files; selecting a preset applies all mixer/input/output/loopback settings to a connected device with valid, recent HID reports in one serialized transaction. Open and apply file imports a workspace; Load draft only retains the previous file-open behavior without writing hardware. Manage preset folder opens the file manager for renaming/deleting files. The existing sensitive-startup setting also controls explicit preset loads: by default presets leave 48V and headphone gain unchanged. The output masters are temporarily muted during apply. Save does not write to device memory. Device version information is displayed in Settings if the E2x2 supplied it during handshake.

Nonvolatile hardware save is not implemented: the exact command and supported firmware for the plain E2x2 have not been verified. No flash/firmware packets are added, and the existing ALSA/PipeWire paths are unchanged. Test creating two different presets, switching them while playing at low physical volume, reconnecting, and selecting a preset only when the device is connected.

## Test checklist

1. Lower physical output volume. Connect only one E2x2. Start the application and check HID / CONNECTED.
2. Check input gain, MON/INST, 48V only with a compatible microphone, meters and physical Monitor Mix; then routes, Mix A/B/C, playback and loopback.
3. For six-channel system playback/capture, select the E2x2 Pro Audio profile in the system audio configuration. The audio pairs start automatically when E2Mix starts (requires the E2x2 Pro Audio profile). SYSTEM AUDIO and the tray menu can stop or restart them at any time. If PipeWire or the card is not ready, E2Mix retries periodically. Explicit Stop cancels retries until Start is selected again. Use the three buttons directly beneath Analog 1/2: STEREO, MONO 1, MONO 2. Analog always presents a stereo source, named E2x2 Analog 1/2. In mono, the selected physical input is connected to both channels. The same source stays alive while only the internal input links are changed. There may be a short audio gap/click during relinking, but OBS should not need to reselect the device. Restart the old application before installing; select the new source once after the update. PipeWire clock controls change the user audio graph, not Windows ASIO driver settings.
4. Save a draft if desired. The last session also saves automatically.
5. Under Settings, enable Apply last workspace on startup (off by default). Restart E2Mix. After a successful HID connection acknowledgement, previously supported mixer commands restore the saved workspace once. Outputs briefly mute while routing and gains update. There are no confirmation dialogs for manual controls. The separate Settings > Restore 48V / high headphone gain on startup option (off by default) allows automatic enabling of those settings. Only enable it with compatible microphones and a low physical headphone volume. No automatic replay on reconnect; clock and physical Monitor Mix are not written.
6. For each of Mix A/B/C, route it to Output 1/2, adjust the playing source fader, mute/unmute, and switch between mixes again. The selected mix matrix and output gain are now sent on every route selection.
7. Close the window and confirm OBS still sees and receives the Analog and Loopback sources. Reopen using the tray icon and the launcher; only one instance should exist. Test a new desktop login (without launching E2Mix manually). Verify the pairs appear, then quit from the tray and confirm that the devices disappear. Close and reopen while disconnected/reconnected to verify behavior. If a write fails halfway through the restore, outputs may remain muted; inspect the mixer and adjust manually. The app cannot guarantee full hardware readback of stored settings.

Useful read-only diagnostics in case of failure:
```bash
lsusb -d 152a:8752
ls -l /dev/hidraw*
pactl info
pactl list short sources
pw-link -iolI
pw-dump > e2mix-pipewire.json
```

Remove the package: sudo apt remove e2mix

0.24.1 fix: explicit preset application requires live HID data and the same connection generation, not a separate startup ACK. Unattended startup restore continues to require ACK.

## Connection confirmation (0.25)

The Linux capture on 152a:8752 showed that both exact connect writes (0x1006=1) succeeded and the card replied with hardware version, firmware version, brightness, standby, mobile mode and Monitor Mix, but no 0x1006 echo. The app now accepts either a valid ACK or all six valid status fields within 3.5 seconds of a successfully sent request on the current HID generation. Mere meter reports cannot confirm the handshake. The Settings menu distinguishes ACK from status reply. Unattended workspace restore can use either confirmed response; 48V/high headphone gain policy is unchanged.

## 0.26 - Mixer reset and optional USB reconnect restore

PRESETS > Reset mixer to defaults (0 dB outputs) sends a complete live reset: 0 dB input gain, all Mix A/B/C playback faders at 0 dB with stereo pan, microphone mix faders at -90 dB (center pan, independent), no mute/solo/phase, default direct playback routes (Output 1/2 = Playback 1/2, Loopback 1/2 = Playback 3/4, Loopback 3/4 = Playback 5/6), output masters at 0 dB, MON/INST off, phantom off and headphone gain low. Both output destinations are enabled. Lower physical listening volume before resetting. Preset files, clock, scaling, audio pairs, analog mono/stereo, brightness, standby and mobile settings are unchanged. No factory reset or flash write. The command requires live HID data and does not ask for confirmation.

Settings > Restore mixer on USB reconnect (off by default) optionally applies the current mixer workspace once when a new USB connection generation receives a confirmed handshake. It does not activate on an ordinary meter timeout or on the initial connection; startup restore remains a separate setting. Manual interaction while waiting cancels the pending automatic restore. The reconnect transaction always leaves phantom power and headphone gain unchanged. No stale pending writes are replayed; a partial apply is reported without automatic retries. PipeWire pair recovery is unchanged.

## 0.26.1 - Reset input mix levels and double-click faders

IN1+2 faders now reset to 0 dB on each of Mix A/B/C, just like playback faders. Input pan remains centered; default output routing stays direct playback. Double-click any level fader in Analog, Mix A/B/C, Loopback or Output to reset just its level to 0 dB (+0 dB input gain). Linked stereo channels reset together; mute, solo, phase, pan and routing are unchanged. The reset uses the same live hardware write path as dragging. All other preset reset behavior is unchanged.

## 0.27 - Peak hold and overload-safe meters

All known CRC-valid HID meter reports update the timestamp; unusual positive or negative values are clamped for display rather than silently discarded. At or above 0 dBFS the meter shows a red overload cap and CLIP (HID CLIP in estimated POST mode). A peak marker and clip indicator hold for two seconds; on a saturated input whose reports stop briefly, the last level is held with a CLIP HOLD indication, not presented as live. POST estimates keep the independent raw HID clip indicator and show EST CLIP for an estimated full-scale peak. Muting still darkens the estimated bar and peak. Missing readings outside the hold window still show --. These changes do not alter audio or DSP levels. The exact HID behavior during severe clipping still requires a real capture; 0 dBFS is a full-scale/overload warning, not a proof of analog clipping.

If a meter still disappears, keep E2Mix running, disconnect headphones and switch off speakers, and use the read-only capture tool: `python3 /usr/lib/e2mix/meter-capture.py --output ~/e2x2-meters.txt`. Capture while reproducing the issue for 15 seconds, then share the text file. It records only raw HID frames, decoded values and timing, not audio. No USB writes.

## 0.28 - Studio interface

A complete native re-layout: separate input cards and four taller mixer cards above three horizontally operated loopback/output cards. The matte graphite/mint theme uses rounded controls and segmented meters with the existing peak/clip behavior. Numeric gain and signal readout zones are separate from fader travel. Fixed DPI-aware scaling and all existing HID, PipeWire, clock, routing, preset and background functionality are retained. The logical canvas is 1340 x 740, so a smaller screen may auto-select a lower scale. Clicking a dB value opens an inline integer entry (Enter applies, Esc cancels); existing range validation, Link and HID generation guards are reused. Double-click a level fader for 0 dB, or a pan knob for the original center/hard-left/hard-right default. Pan knobs respond to relative dragging. Monitor Mix remains read-only. No new audio processing, external libraries, fonts or artwork. The Windows --preview mode renders a synthetic offline screenshot with no device I/O; no screenshot or sample state is used at runtime. Actual Linux Qt compilation and hardware behavior still need user verification.

## 0.28.1 - Studio popup menus

Qt menus, submenus and tray menus now use a shared graphite/mint stylesheet with padded items, readable headings, checked indicators, hover states and separator spacing. Standard disabled heading actions replace tightly rendered section separators. Popup placement is constrained to the active screen's working area and large scale lists are moved into a Settings submenu. Native Windows menus remain unchanged. No audio or hardware control changes.

## 0.28.2 - Cascading menu positioning

Device settings now have a single submenu: brightness choices and direct checkbox controls for standby/mobile mode. If hardware state is unknown, both explicit On and Off choices remain available instead of guessing. The popup position reserves room for a child menu on the right where the screen width permits it, so Qt does not have to clamp a submenu over its parent at the edge. No HID protocol or audio changes.

## 0.28.3 - Connection waiting screen

The mixer is hidden and input is blocked until valid E2x2 HID data is available. If automatic workspace restore is enabled, interactive controls remain unavailable until restoration finishes or a verified response times out. Unplugging returns to the waiting screen and cancels in-progress input edits. The tray, background audio bridges and the existing reconnect policy are unchanged.

## 0.29.0 - Mixer interaction polish

Mouse wheel over a fader or gain field changes the gain in 1 dB steps (Shift: 5 dB); click a meter to clear its peak/clip hold without changing audio. Destination selectors highlight routes from the displayed Mix and identify direct sources. Gain fields use dB, meter readouts use dBFS, and the meter mode and window position are remembered. Output 1/2 has independent Mute L/R controls (Link still applies), and the rejected-frame counter is hidden while zero. Ctrl+S opens the preset save dialog. Ctrl+Z (also Presets > Undo last change) reverses the last mixer edit or applied preset/reset; a drag is one gesture. Undo is scoped to the current USB connection and does not restore physical input switches or headphone gain. Undo of a preset/reset uses a safe full mixer transaction, briefly muting destinations. No tooltips were added.
