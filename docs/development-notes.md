# E2Mix 0.12 для E2x2 (152a:8752)

## Что нового в 0.12

- Физические переключатели MON, 48V и INST обоих входов синхронизируются по аппаратным событиям. Диагностика на E2x2 подтвердила 0x2101/0x2102/0x2103 и 0x2201/0x2202/0x2203. До первого события отображаются значения открытого файла или последнее программное изменение. При получении событий приложение не отправляет их обратно на карту.
- Сигнал IN2 (0x2205) подтверждён на реальной E2x2. Analog 1/2 показывает расчётный уровень после цифрового Gain 0…+20 дБ и учитывает Mute/Solo. Тонкая серая полоска соответствует исходному HID-уровню, основная — оценке после Gain.
- Цифровой Gain использует преобразование в Q25 с той же точностью, что оригинальное приложение. Физический предусилитель регулируется ручкой на аудиокарте. Проверка изменения записи OBS через Analog 1/2 продолжается. Отдельный аппаратный уровень записи через USB Audio Class не изменяется автоматически.
- На записанных данных проверено 7499 HID-пакетов без ошибок, все шесть переключателей, расчёт Gain, импорт черновиков и интерфейс.

## Что нового в 0.11

- В Mix A/B/C индикаторы всех входов и Playback показывают расчётный уровень после фейдера, Mute и Solo. Тонкая серая полоска соответствует исходному HID-уровню.
- На твоей E2x2 подтверждены реальные адреса 0x4201/0x4202 (Playback 3/4), 0x4301/0x4302 (Playback 5/6) и 0x1102 (физическое переключение усиления наушников). Вся диагностика — 7500 валидных пакетов без ошибок. Физическое нажатие Gain обновляет кнопку HP GAIN после получения события. До первого события отображается состояние из файла или последнее программное изменение.
- Снизу показано, куда направляется открытый Mix. Если Output 1/2 выбран Playback 1/2, аппаратный Mix A не участвует в этой цепи, поэтому Mute и фейдеры Mix A не меняют звук на основном выходе. Для проверки убавь физическую громкость, выбери Output 1/2 → Mix A, вкладку MIX A, и изменяй фейдеры. Для Loopback тот же принцип. Никакой автоматической смены маршрута.
- Запись команд Mix сверена с локальным оригинальным протоколом; тесты проверяют пары L/R для каждого источника и каждого микса. Фактическое изменение звука ещё проверяется на карте.

## Что нового в 0.10

- Mix A/B/C показывают входной сигнал IN1 и IN2. Показания дополнительных каналов воспроизведения отображаются только при получении соответствующих HID-пакетов. Адрес IN2 подтверждён в 0.12. Loopback 3/4 требует дополнительной проверки. Playback 3/4 и 5/6 подтверждены в 0.11.
- Loopback показывает расчётный уровень после фейдера (POST (est.)), с учётом Mute. Тонкая серая полоска отображает исходное показание карты. Это оценка по HID-телеметрии и значениям фейдеров, а не независимое измерение после обработки.
- Для IN1/IN2 реализованы цифровой Gain 0…+20 дБ, Mute, Solo, инверсия полярности, MON, INST, 48V. HP GAIN переключает усиление наушников. Новые команды выведены из локального протокола оригинального приложения и требуют аппаратной проверки. Включай 48V только для совместимого микрофона, предварительно убавив громкость. Программа запрашивает подтверждение перед включением 48V и повышением HP GAIN.
- E2MIX2 сохраняет новые параметры входов и наушников, старые E2MIX1 читаются. Открытие файла не применяет настройки к карте.

## Output и Loopback

Сначала убавь физическую громкость. Закрой ToppingPro, чтобы два приложения не меняли настройки одновременно. Изменения отправляются сразу. При выборе входа или микса с микрофоном проверь, нет ли обратной связи через колонки.

Для Output 1/2 и обеих пар Loopback можно выбрать Mix A/B/C, Playback или входы и менять уровень до 0 дБ. LINK связывает фейдеры. Для Loopback доступны MUTE, для основного выхода — LINE и PHONES. В Mix A/B/C работают фейдеры, панорама, инверсия, Mute и Solo.

Device is connecting означает ожидание данных HID. После ошибки открытия или потери соединения E2Mix повторяет подключение примерно раз в две секунды. Запуск, переподключение и открытие файла не отправляют настройки на карту. Начальные значения берутся из файла или настроек по умолчанию. USB sent подтверждает отправку, состояние большинства регуляторов с карты не считывается. HP GAIN синхронизируется по полученным событиям. Изменения в ToppingPro не синхронизируются.

Проверка на Windows без записи на карту охватывает интерфейс, кодирование команд и разбор пакетов. Новые функции требуют проверки на E2x2. Для Linux Mint нужен доступ к hidraw.

## Размер окна

Открой SETTINGS вверху справа и выбери масштаб в процентах. Окно фиксированное. Доступны размеры, которые помещаются на рабочем экране. В Windows выбор сохраняется в %LOCALAPPDATA%\E2Mix.ini. Параметр --test проверяет размеры и фейдеры без подключения к карте.

## WINDOWS
Вкладка WINDOWS рядом с MIX C управляет системными выходами. Под Playback 1/2, 3/4 и 5/6 доступны громкость в процентах и MUTE для всей пары. Эти настройки действуют на все приложения данного выхода.

## System Audio

Windows позволяет выбрать системную громкость и Mute для каждой доступной пары E2x2. ASIO может обходить системные настройки.

В Mint установи также pulseaudio-utils и python3. В профиле Pro Audio выбери System Audio → Start stereo pairs. Затем доступны громкость и Mute для виртуальных выходов. Частота и квант меняются для всей сессии PipeWire. Сброс выполняется отдельно через Reset. При закрытии временные пары отключаются.

## Windows x64

Распакуй архив и открой E2Mix-0.17.exe. Установка не нужна. Программа пробует прочитать самый свежий файл .TPwork в стандартной папке Control Center 1.13. OPEN открывает другой .TPwork или черновик .e2mix. SAVE DRAFT сохраняет только черновик. Перед сменой файла и закрытием сохрани изменения вручную.

Выбери Mix A, B или C, перетащи фейдер или панораму. M означает Mute, S означает Solo, Ø меняет полярность. LINK связывает уровни пары. Для проверки переключись между миксами, сохрани и снова открой черновик.

Кнопка HID перезапускает чтение. Зелёный счётчик показывает принятые пакеты, включая пустые. Loopback 1/2 проверен на записи HID. Для Loopback 3/4 адреса предварительные. Адреса 2105, 4101/4102 и 3103/3104 предварительно отнесены к IN1, Playback 1/2 и Output 1/2. Шкала ориентировочная. E2Capture.exe по запросу записывает три секунды входящих HID-отчётов рядом с программой в e2x2-input.txt с перезаписью. Для работы микшера эта утилита не нужна. При ошибке 5 закрой оригинальный микшер, включая значок в трее, и повтори проверку. Причиной также могут быть ограничения доступа. Для диагностики в PowerShell из папки распакованного архива запусти .\probe.exe. Утилита пытается прочитать до восьми входящих пакетов без отправки команд. Отсутствие пакетов само по себе не означает поломку. Не запускай от администратора.

Сборка из Developer Command Prompt с MSVC и Windows SDK с C++/WinRT

    build.cmd main.cpp /Fe:E2Mix.exe /link /SUBSYSTEM:WINDOWS
    build.cmd capture.cpp /Fe:E2Capture.exe
    build.cmd test_hid.cpp
    test_hid.exe
    build.cmd probe.cpp
    build.cmd test.cpp
    test.exe "path-to-workspace.TPwork"

## Linux Mint на базе Ubuntu 24.04 или новее

Исходники для проверки. Сборка и работа на Mint ещё не подтверждены.

    sudo apt install build-essential cmake pkg-config qt6-base-dev libhidapi-dev pipewire-bin
    cmake -S . -B build
    cmake --build build
    ./build/E2Mix

Отдельная утилита mint.py работает с PipeWire текущего пользователя без sudo. В профиле Pro Audio сначала выполни проверку

    python3 mint.py inspect

При наличии ровно шести каналов AUX0–5 в обе стороны можно временно создать стереопары. Порядок Analog и Loopback предположительный, проверь до записи. Для остановки нажми Ctrl+C.

    python3 mint.py pairs

Настройка частоты и кванта меняет всю текущую сессию PipeWire, возможен краткий перерыв звука. Пример и сброс принудительных значений в автоматический режим

    python3 mint.py clock --rate 48000 --buffer 128
    python3 mint.py reset

Это не ASIO Safe Mode. Параметры могут быть ограничены системой и картой. Скрипт не устанавливает служб и не меняет конфигурационные файлы.






## 0.13 — Sample Rate / Buffer

Windows: RATE uses the installed TOPPING driver API. Reading and changing the rate are only enabled if exactly one device is enumerated and its returned properties contain the exact model name E2x2. The list comes from the driver. A change requires confirmation and is read back. Error 5 means the API denied access; no sample-rate write is issued. ASIO BUFFER opens the official control center; direct buffer read/write is not yet implemented. No vendor DLL is bundled. No clock setting is restored from a draft. Windows driver access must be checked on the actual desktop; automated integration runs could enumerate but not open the driver.

Linux: RATE / QUANTUM show PipeWire settings and the automatic/forced state, not per-stream ALSA hardware parameters. Automatic values are the graph defaults from metadata; individual streams can negotiate different actual values. The controls affect the entire user PipeWire graph, not just E2x2. Select Automatic to release each forced value. The helper confirms settings metadata after a change. Direct ALSA and JACK latency behaviour requires real Linux testing. No persistent system configuration is modified by E2Mix.

    python3 mint.py clock-status
    python3 mint.py clock --rate 0
    python3 mint.py clock --buffer 0

The Windows UI, HID replay and routing tests passed. The PipeWire parser was tested with sample metadata; Linux compilation and device tests are pending.

## 0.14 — local session and clock diagnostics

The last E2Mix session is saved automatically (Windows: `%LOCALAPPDATA%/E2Mix/last-session.e2mix`; Linux: the E2Mix application configuration directory). On restart it restores UI values, not hardware registers. This prevents unexpected routing, gain or phantom-power changes when starting the program. Hardware button events still override cached button values when received. On the first Windows launch, the latest imported TOPPING workspace is used if available. The file is not a full hardware readback and may differ from externally changed settings.

Windows RATE also accepts the exact USB identity VID 152A / PID 8752 obtained from the driver. To investigate native ASIO buffer support, open ASIO BUFFER → Save read-only clock diagnostic. The program appends one snapshot to `e2x2-clock.txt` next to the executable. It reads the installed driver's API and exact TOPPING ASIO instance only. It never writes driver settings, and does not record audio. Two snapshots with different known preferred buffer sizes are useful to identify the buffer fields. The direct Windows ASIO buffer setter remains disabled until verified. No changes were made to Linux clock behaviour in this version.

## 0.15 — native Windows ASIO buffer control

The Windows ASIO preferred buffer is now read from and set through the installed TOPPING API (verified ABI version 0x5000D, registered vendor ASIO GUID, one identified E2x2). The driver-reported size list is used, not a hardcoded selection. A buffer change preserves the current ASIO mode flags and uses the reported nominal rate. A mismatched hardware/ASIO rate, unsupported size or unexpected data prevents writing. The UI confirms changes by rereading the driver. This is the preferred buffer size, not guaranteed active DAW buffer. Changing it can interrupt playback. The original control center remains accessible as a fallback only. Two real desktop diagnostic snapshots at 2048 and 512 frames confirmed the readback field and supported sizes. The write requires testing from the real desktop; it is not exercised by automated tests. Linux remains untested on hardware.

## 0.16 — physical Monitor Mix and ASIO Safe mode

Monitor Mix is a read-only indicator in Output 1/2. It shows the real HID report 0x1101 (0 = input, 100 = playback), not an adjustable software fader. It stays unknown until a valid reading is received, then follows physical changes. It clears on USB disconnect. No host command to alter this potentiometer is allowed. A hardware capture verified the full range and the final centre position (50). E2MonitorCapture.exe is an optional read-only 20-second diagnostic; it writes e2x2-monitor.txt next to itself and records control/level reports, not audio.

Windows: ASIO menu now has a Safe mode checkbox. Both checked and unchecked states were verified in the official control center and driver snapshots (mode 0x10000 / 0). Changing this flag keeps the current preferred buffer and nominal rate, and rereads the result. It can interrupt playback and must be confirmed. Safe mode belongs to the installed Windows ASIO driver, not Linux PipeWire. Linux still requires real system tests.

Added automated checks for monitor readback, strictly rejecting host writes to its address, independent channels, linked levels, phase inversion and Solo across every mix bus. No hardware writes are exercised by the automated tests.

## 0.17 — connection handshake and synchronization

The E2x2 startup connection request (0x1006 = 1) is verified in the official control center code and in a real capture of its startup response. E2Mix sends this exact request once per fresh connection, with at most one retry if no acknowledgement is received. No gain, routing, phantom power, playback mix or cache is automatically written on startup or reconnect. Hardware version, firmware version and Monitor Mix are parsed from the real response; full fader/routing readback has not been observed. The program continues to use last-known local mixer values for those registers and does not claim they are hardware readback.

The HID reader automatically reconnects; every successful connection has a new generation. Pending mixer writes are discarded on disconnect or loss of fresh reports, and writes from stale generations are blocked at transport time. No queued edits are intentionally replayed to a new connection. A brief freshness timeout also blocks new hardware edits when telemetry stops. When a physical switch state is unknown, the button shows `?`; select the desired state explicitly. `*` indicates an accepted local command without a fresh hardware event; a real hardware event removes the marker. 48 V and high headphone gain still require confirmation when enabling. Disconnect/reconnect timing and the startup request itself require a desktop test. Linux remains untested on actual hardware.

Optional `E2SyncCapture.exe` collects 30 seconds of read-only HID reports while launching the official app; it saves `e2x2-startup.txt` locally, no audio. The reference startup replay (7499 valid frames) and monitor replay (4998 valid frames) passed the parser tests. The UI and routing tests passed with no device writes.

## 0.18 - optional startup workspace application

Settings > Apply last workspace on startup is disabled by default. When enabled the next launch restores the last saved E2Mix workspace after the first validated E2x2 connection handshake. The mixer sends only validated, previously implemented report types; master gains are temporarily muted while routes and levels are restored. 48 V and high headphone gain are never enabled without confirmation. Manual interaction before the handshake cancels pending automatic application. The option never replays automatically after a later disconnect, and does not restore driver clock or physical monitor potentiometer. A partial write is reported and may leave an output muted. Windows build and non-writing tests passed. Linux compilation and actual hardware behavior remain unverified; see LINUX.md for native build, packaging and first-test steps.


## 0.19 - selectable analog input mode and mix synchronization

Linux SYSTEM AUDIO > Analog 1/2 input mode selects Stereo, Mono IN1, or Mono IN2. The setting is persistent; capture uses AUX0 or AUX1 for a real mono source (MONO), or AUX0/AUX1 for stereo. The existing e2mix.rec0 node name is retained; only the analog source process is restarted on mode change, not the five other bridges. OBS may need to reopen its existing source. No volume or gain processing is applied by the mono bridge.

Every explicit source selection now temporarily mutes the destination, initializes the complete selected mix matrix, switches the source, then restores both saved master gains. On the first edit of an unsynchronized mix, all sixteen coefficients are sent even when local values appear unchanged. Synchronization markers are reset on connection changes, workspace import and write failures. This addresses a suspected stale-cache cause of silent mixes until Mute is toggled; hardware results still need confirmation.

No confirmation dialogs for direct control clicks or clock changes. Unknown switches are toggled relative to their displayed cached state; question marks still distinguish unavailable hardware readback. The separate startup option for restoring enabled 48V and high headphone gain is disabled by default; enable only with suitable hardware and low headphone volume. Windows build, route activation tests, UI self-test and seven Python tests passed. Linux 0.19 build and live audio not yet validated.


## 0.20 - stable Analog 1/2 and direct mono controls

Linux Analog 1/2 has three direct controls on its channel strip: STEREO, MONO 1, MONO 2. The capture/playback loopback nodes retain the same names, two-channel FL/FR format and identity while the helper changes its two private capture links with pw-link. AUX0 maps to both channels in Mono 1; AUX1 maps to both channels in Mono 2. The source remains available to OBS during the switch. Only changed links are modified, one input side at a time; a short audio gap/click is possible. The app persists the selected mode and reports verified graph changes, with a rollback attempt on failure. No alternate system profile or other app links are changed. The new route has ten passing Python unit tests, including mocks verifying that OBS-facing links remain untouched, and the Windows UI build/self-test passed; real PipeWire graph creation and Linux UI compilation have not been independently tested.


## 0.21 - background operation and login startup

The installed Mint application now starts in the desktop tray on login by default through an XDG autostart entry. Close hides the mixer; the tray and Settings expose an explicit Quit action. Launching again activates the existing instance using a per-user runtime lock and local socket. USB handshake, telemetry processing, startup workspace restore and session saving continue while hidden; the hidden refresh interval is reduced to 200ms. A tray menu reports/controls audio pairs; they now start automatically and retry when PipeWire or E2x2 is unavailable. An explicit Stop disables retries until Start. Analog and the other five bridges recover independently to avoid unnecessarily dropping an active recording. The helper also cleans up managed children if its GUI parent exits. No automatic Pro Audio profile change is made. Login startup and automatic pair startup are separately configurable. The Debian package installs the application icon, desktop launcher and login entry, and reloads udev rules without starting the GUI as root. The optional install-linux.sh builds, tests and installs the package. Windows compile/self-test and twelve Python unit tests passed; the Linux tray, XDG desktop login and actual DEB installation remain to be verified on Mint.

## 0.22 - device controls and signal meters

- Hardware settings for 152a:8752: brightness 0x100A (0/1/2), automatic standby 0x100B and mobile applications 0x100C (0/1). Address and observed startup readings verified against local capture and E2x2-specific vendor handlers. Explicit commands only; no automatic changes at startup. Unknown/sent/readback states are distinguished.
- HID dBFS vs POST (est.) meter button, per-channel numeric readings, explicit missing/stale readings. Per-mix post levels remain estimates; no independent post-fader protocol is confirmed.
- Existing ALSA/PipeWire bridge, workspace and startup behavior unchanged. Physical Linux test pending. See LINUX.md.

## 0.23 - Output meter correction

- POST (est.) is the default display mode. Output 1/2 now follows the master gain as well as the other strips. The closed master (-90 dB, zero coefficient) and muted channels show -inf, without a residual raw signal reference. Raw HID remains available through the meter toggle.
- The user observed that the Output HID report stays at -19 dB with the master fully closed, while the actual output LED turns off. The intermediate POST values are still estimates, not an independent hardware measurement.
- No changes to HID writes or audio routing.

## 0.24 - live presets

- Preset folder, quick selection, Save Preset, import/apply, draft-only import, file manager access. Preset application uses the existing complete validated mixer transaction, serialized after outstanding edits. 48V and headphone gain remain unchanged by default. No automatic apply on reconnect added.
- Hardware and firmware versions shown from observed HID identity reports.
- Offline hardware save is deliberately not enabled; plain E2x2-specific write command not established. No changes to firmware, ALSA or PipeWire.

## 0.24.1 - preset connection fix

Explicit preset application uses the existing live HID readiness and generation guards, not the optional connection acknowledgement. The unattended startup restore still requires ACK. Regression tests cover recent valid data without ACK, stale readings, disconnection, and valid ACK.

## 0.25 - verified Linux connection announcement

- Captured both same-handle and separate-handle 17-byte connect writes and six device status replies on Mint, with no explicit ACK. Accept a complete, validated post-request announcement or ACK, only after successful write, during a 3.5-second response window on the same connection. No fictitious ACK. Startup restore uses the verified connection response.
- Settings displays connection response type.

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
