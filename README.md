# JK BMS Monitor for ESP32-C3 / ESP32-S3

**English** · [Українська](README.uk.md)

Ready-to-flash firmware for a small ESP32-C3 or ESP32-S3 board that reads one or two JK BMS (Jikong) battery
management systems over Bluetooth and shows them on a web page styled after the JK app — with
daily statistics, an exact *end of charge* log, CSV export and MQTT auto-discovery for Home Assistant.
No ESPHome, no YAML, no compiling required: flash one file, connect to the setup Wi-Fi, done.

*Developed with the help of [Claude](https://claude.ai) (Anthropic) — firmware, web interface, tests and documentation.*

<p>
<img src="docs/images/status-all.png" width="64%" alt="Status page, two batteries side by side">
<img src="docs/images/phone-status.png" width="26%" alt="Status page on a phone">
</p>

<!-- TODO: add photos of the assembled device in the printed case (docs/images/device-*.jpg) -->

## Features

- **Two batteries at once** (up to three with a compile-time option), each over Bluetooth LE
  or — experimental — over the BMS GPS port (UART).
- **Status page** like the JK app: SOC, charge/discharge/balance switches, voltage, current, power,
  capacity, cycles, temperatures, every cell voltage with min/max highlighting and balance wire
  resistance, BMS alarms in plain words.
  - **All** view: every battery side by side. **Single** view: one battery in full detail.
- **Statistics** per battery and per day: time on battery, energy discharged/charged, number and
  longest discharge periods, SOC range, data coverage. Every state transition is logged with the
  exact time — including **when charging finished**, at what SOC and how long it took.
  CSV export for Excel/LibreOffice. Stored in flash, survives reboots — on the ESP32-C3 about 2 years
  of daily records, on the ESP32-S3 N16R8 10 years of daily records and 100 000 transitions.
- **Fit to screen**: on a PC the Status and Statistics pages scale so the whole page fits the window
  without scrolling — handy for a wall-mounted monitor or tablet. Manual zoom 80–200 % as well.
- **Responsive**: PC, tablet and phone layouts; pages stop polling when hidden.
- **Browser tab icon** and a home-screen icon for phones and tablets (“Add to Home Screen”).
- **MQTT + Home Assistant discovery**: every battery appears as its own device; separate topics per
  value plus a JSON topic; energy counters ready for the HA Energy dashboard.
- **Easy setup**: open Wi-Fi access point with captive portal on first start; Wi-Fi scan, BMS scan
  and auto-search; OTA firmware updates from the settings page.
- **Interface language**: English or Ukrainian, switchable in Settings.
- **Read-only**: the firmware never writes anything to the BMS.

## Tested hardware

| Device | Connection | Status |
|---|---|---|
| ESP32-C3 SuperMini (4 MB flash) | — | used for all tests |
| ESP32-S3 N16R8 CAM (16 MB flash, 8 MB PSRAM) | — | ⚠️ firmware builds; **not tested on the board yet** |
| JK-BD4A24S10P (HW 19H, SW 19.20, 15S) | Bluetooth | ✅ works, protocol detected automatically (JK02_32S) |
| 2 × JK-B1A8S10P, both at the same time | Bluetooth | ✅ works; on the ESP32-C3 it may be somewhat unstable (see below) |
| any JK BMS over the GPS port (UART) | wired | ⚠️ **implemented but not tested on real hardware yet** |

Other JK BMS models with the JK02 Bluetooth protocol (JK-B2A24S, B2A8S, B2A20S, BD6A…, hardware
6.x and newer) should work as well. Old JK-B2A16S with hardware 3.x (JK04 protocol) are not
supported. Reports for other models are welcome — please include the output of `/api/raw?b=0`.

## What you need

- An **ESP32-C3 SuperMini** (4 MB flash) or an **ESP32-S3 N16R8 CAM** board (16 MB flash, 8 MB PSRAM;
  the camera is not used). See [Supported boards](#supported-boards).
- **Power**: USB 5 V, or a DC-DC step-down from the battery rated for the full pack voltage with a
  good margin. Never connect battery voltage to the board directly.
- Optional: a **3D-printed case** — the C3 SuperMini fits this one from Printables:
  <https://www.printables.com/model/1129840-time-of-flight-case-esp32-c3-super-mini-vl53l1x-ti>

For Bluetooth no wires between the board and the BMS are needed.

## Supported boards

The same firmware is built for two boards; the PlatformIO environment selects the board.

| | ESP32-C3 SuperMini | ESP32-S3 N16R8 CAM |
|---|---|---|
| PlatformIO environment | `esp32c3` | `esp32s3cam` |
| Release files | `jk-bms-esp32c3-<version>-…` | `jk-bms-esp32s3cam-<version>-…` |
| Flash / PSRAM | 4 MB / — | 16 MB (QIO) / 8 MB (OPI) |
| Firmware slots (OTA) | 2 × 1.9 MB | 2 × 6 MB |
| Statistics storage | 128 KB: 800 daily records, 1500 transitions | 3.9 MB: 7300 daily records (10 years for two batteries), 100 000 transitions |
| USB port for flashing and log | the only USB-C | **COM** (CH340 bridge); the second port, *USB*, is the chip's native USB |
| BOOT button / status LED | GPIO 9 / GPIO 8 | GPIO 0 / GPIO 2 |
| UART for the GPS port | 1 (2 with the console on USB) — default RX 20, TX 21 | 2 — default RX 41, TX 42; selectable 1, 14, 21, 38–42, 47 |
| Wi-Fi TX power by default | 8.5 dBm (SuperMini quirk) | 19.5 dBm |

On the S3 board the camera pins (GPIO 4–13, 15–18), PSRAM (35–37), USB (19, 20) and the console (43, 44)
are never used. GPIO 38–40 are offered for UART, but they are taken by the SD card slot if a card is
inserted. Free memory, its minimum since start, the largest free block and PSRAM are shown in
*Settings → System*.

The *Firmware update* page checks the chip in the uploaded file and refuses firmware built for the other
board.

## Installing the firmware

Ready binaries are attached to every [release](../../releases) (and are built into the `release/` folder
when you build from source, see [Building from source](#building-from-source)):

| File | Use |
|---|---|
| `jk-bms-<board>-<version>-full.bin` | first installation on a blank board, written at address **0x0** |
| `jk-bms-<board>-<version>-ota.bin` | updates of an installed board via *Settings → System → Firmware update* |

`<board>` is `esp32c3` or `esp32s3cam` — always take the files for your board.

**From the browser** (Chrome or Edge on a computer):

1. Open [espressif.github.io/esptool-js](https://espressif.github.io/esptool-js/).
2. Connect the board over USB (ESP32-S3 CAM: the **COM** port), click **Connect** and choose the port.
   If no port appears: hold BOOT, tap RESET, release BOOT.
3. Optionally click **Erase Flash** (removes all saved settings).
4. Set Flash Address to `0x0`, select `…-full.bin`, click **Program**, then press RESET on the board.

**From the command line:**

```bash
pip install esptool
esptool.py --chip esp32c3 write_flash 0x0 jk-bms-esp32c3-<version>-full.bin       # ESP32-C3 SuperMini
esptool.py --chip esp32s3 write_flash 0x0 jk-bms-esp32s3cam-<version>-full.bin    # ESP32-S3 N16R8 CAM
```

## First setup

1. After the first start the board opens a Wi-Fi network `JK-BMS-Setup-XXXX` without a password.
2. Join it from your phone. The settings page opens automatically (captive portal), otherwise
   open `http://192.168.4.1/settings`.
3. Pick the interface language at the top of the page if needed.
4. Click **Scan networks**, choose yours, enter the password, **Save and connect**.
5. The board restarts and is available at `http://jkbms.local` (or the IP address from your router).
   The name can be changed in *Settings → System*.
6. The first battery is found automatically (strongest Bluetooth device named `JK…`) and its address
   is remembered. With several BMS nearby, pick the right one with **Find nearby BMS**.
7. For a second battery: *Settings → Battery 2 → Connect this battery*, give it a name, select the
   BMS or leave the MAC empty for auto search, **Save**.

While the board is connected to a BMS over Bluetooth, the JK phone app cannot connect to that BMS —
the BMS accepts only one Bluetooth connection. To use the app, power the board off for a moment.

## Using the web interface

- **Status** — live data. With two batteries the **All / Single** switch above the batteries chooses
  between both batteries side by side and one battery in full detail (with cell resistances, SOH,
  balancing current). Click a battery name to open it in Single view.
- **Statistics** — the same **All / Single** switch. *All*: a card per battery with today's totals,
  transitions and the last 7 days. *Single*: full statistics of one battery with a 14-day table
  (more on request), click a day to see its transitions, CSV export.
- **Settings** — language, Wi-Fi, batteries, MQTT, page zoom, system (hostname, Wi-Fi TX power,
  firmware update, restart, factory reset).
- **Zoom** — the `− Fit +` buttons in the header next to the tabs (on phones and in the narrow layout
  they sit above the batteries). *Fit* (default) scales Status and Statistics on a PC so the whole
  page fits the window (80–200 %); − / + set a fixed zoom; clicking the value returns to *Fit*.
  Phones and windows narrower than 1100 px always use 100 % with the mobile layout. The zoom is
  stored in the browser, so every device keeps its own.

<p>
<img src="docs/images/status-single.png" width="49%" alt="Single view of one battery">
<img src="docs/images/statistics-all.png" width="49%" alt="Statistics, two batteries">
</p>
<p>
<img src="docs/images/settings.png" width="49%" alt="Settings page">
<img src="docs/images/phone-statistics.png" width="22%" alt="Statistics on a phone">
</p>

### Interface language

*Settings → Language* switches between English and Ukrainian. It applies to the web pages, messages
from the board and CSV headers; the page reloads immediately, no restart needed.
New installations start in English; boards updated from older (Ukrainian-only) versions keep
Ukrainian. Home Assistant entity names are always English. Battery names you entered are never
changed; the default names (“Battery 2”) follow the language.

## Statistics: how it works

- The state is decided by power **with hysteresis**:

  | Transition | Condition |
  |---|---|
  | Idle → Charge | power above **+20 W** |
  | Idle → Discharge | power below **−20 W** |
  | Charge → Idle | power falls to **+10 W** or less |
  | Discharge → Idle | absolute power falls to **10 W** or less |

  Between 10 and 20 W the state does not change: an ongoing charge or discharge continues, and an idle
  battery stays idle. Without hysteresis a battery whose power hovers around the threshold would flip
  between Discharge and Idle many times a day. This happens with batteries in parallel: the load is
  shared unevenly, and at low consumption one of them may deliver only 10–30 W.
- A new state is accepted after its condition holds for 30 s, and the log records the moment the
  condition *started* — so the end of charge is recorded exactly, and short spikes and dips are ignored.
- The indicator on the Status page (Charging / Discharging / Idle) shows the instantaneous state at
  the 20 W threshold without hysteresis, so at 10–20 W it may differ from the state in the statistics.
- *On battery* is the total time in the Discharge state.
- Energy is integrated from U·I of every frame (once per second). While Idle, energy is not counted,
  so current-sensor noise does not accumulate; during a charge or discharge it is counted down to the
  10 W exit threshold. This is DC energy of the battery; at the inverter output expect 5–10 % less.
- Gaps in data longer than 60 s are not counted; *BMS data* shows how much of the day was covered.
- The day closes at local midnight. **The time zone is set in `include/config.h` (`TZ_INFO`) and
  defaults to Kyiv** — change it and rebuild if you are elsewhere (see Known limitations).
- Time comes from the internet (NTP). Until the clock is set no statistics are collected; without
  internet the board takes the time from your browser when you open a page.
- Data is written to flash every 10 minutes, at midnight and before a restart from the web page;
  a sudden power loss loses at most 10 minutes. Capacity for all batteries together (LittleFS):
  ESP32-C3 — 800 daily records and 1500 transitions (128 KB); ESP32-S3 N16R8 — 7300 daily records and
  100 000 transitions (3.9 MB). When a new firmware changes the capacity, the existing records are
  carried over (if they do not fit, the newest are kept). Looking up the transitions of any day is fast
  even with a full log.
- CSV: `;` separator and decimal comma (opens directly in Excel with European settings). The
  transitions CSV has *Previous state* and *End of charge* columns to filter all charge endings.

### Moving statistics to another board

**Settings → Transfer statistics** downloads a backup (`*.jkstats`) and restores it on another board,
for example when replacing an ESP32-C3 with an ESP32-S3. The backup holds everything: daily totals,
charge/discharge transitions, the current day and the all-time energy counters.

1. On the old board: update to 1.3.1 or newer (OTA, `…-ota.bin`), open **Settings** and click
   **Download backup**.
2. On the new board: wait until the clock is set (the status line shows the time), choose the file under
   **Restore from a backup file** and click **Restore**. The merge runs on the board and takes a few
   seconds; the result appears under the button.

How records are merged:

- Records are added to what the new board already has. Duplicates are dropped; a day recorded by
  both boards (the day of the swap) is summed.
- Battery 1 in the backup becomes battery 1 on the new board, battery 2 becomes battery 2. Batteries
  that the new board does not have (`BMS_COUNT`) are skipped.
- The current day and the energy counters of the backup are added to the current ones, so each
  backup can be restored only once — a second attempt is refused.
- A board's own backup can be restored onto the same board (for example after **Erase Flash**):
  then nothing is summed twice, and the energy counters come back only if they were lost.
- If the new board holds less (ESP32-S3 → ESP32-C3), the newest records are kept.

## Wired connection via the GPS port (UART) — experimental

> ⚠️ This mode is implemented and unit-tested against the protocol documentation, but **has not been
> tested with a real BMS yet**. Bluetooth is the tested way.

Instead of Bluetooth a battery can be wired to the 4-pin GPS connector of the BMS (JST 1.25 mm,
UART-TTL 3.3 V, 115200 baud). Bluetooth of the BMS then stays free for the phone app.

| BMS GPS connector | Goes to |
|---|---|
| TX | board RX (default GPIO 20 on the C3, GPIO 41 on the S3) |
| RX | board TX (default GPIO 21 on the C3, GPIO 42 on the S3) |
| GND | board GND and DC-DC input minus |
| VBAT | **only** to the DC-DC input (battery voltage — the DC-DC must be rated for it with margin) |

Enable it in *Settings → Battery N → Connection: UART (GPS port)*, choose the pins, **Save**; the
board restarts. Up to two batteries can use UART: the ESP32-S3 has UART1 and UART2 free (the console
stays on UART0); on the ESP32-C3 the second UART is available because the console runs over USB.

- The board ground is then the battery minus (B−). Do **not** flash it over USB from a mains-powered
  computer while it is connected to the BMS — use OTA updates.
- Over the GPS port the BMS reports less than over Bluetooth: **no** balance wire resistances,
  balancing current, SOH, heating or precharge state; current with 10 mA resolution, temperatures
  in 1 °C; a different set of 14 alarm bits. Missing fields are hidden and not published to MQTT.
- Protocol: `4E 57` frames, command 0x06 “read all” once per second, layout per
  `docs/protocol-design-uart-ttl-gps-port.md` of syssi/esphome-jk-bms.

## Wi-Fi behaviour

| Situation | What happens |
|---|---|
| No network configured | open access point + captive portal |
| Could not connect within 20 s at start | access point; retry every minute (when nobody is connected to the AP) |
| Wi-Fi lost | retries every 20 s; after 2 minutes the access point starts as well |
| Connected | the access point turns off after a minute |
| BOOT button held for 5 s | Wi-Fi settings are cleared, restart into AP mode |

The reason of the last failed attempt (wrong password, network not found, weak signal) is shown on
the settings page and in the serial log.

**ESP32-C3 SuperMini and Wi-Fi.** At full TX power (19.5 dBm) these boards often fail to connect or
keep dropping off, especially together with Bluetooth and a DC-DC supply. The default is therefore
8.5 dBm (changeable in *Settings → System*). A 100–470 µF capacitor between 5V and GND and keeping
wires away from the antenna also help.

Status LED (GPIO 8 on the C3, GPIO 2 on the S3): fast blinking — access point; slow — not all BMS online; a short flash every
3 s — everything works.

## MQTT and Home Assistant

Configured in *Settings → MQTT*. Default base topic `jkbms/<id>`; every battery has its own branch
`<base>/bat1/…`, `<base>/bat2/…`.

| Topic | Content |
|---|---|
| `<base>/status` | `online` / `offline` — the board itself (LWT, retained) |
| `<base>/batN/bms_online` | `ON` / `OFF` — fresh data from this BMS |
| `<base>/batN/voltage`, `current`, `power`, `soc`, `soh` | main values |
| `<base>/batN/capacity_remaining`, `capacity_nominal`, `cycles`, `cycle_capacity` | capacity and cycles |
| `<base>/batN/cell_avg`, `cell_delta`, `cell_max`, `cell_min`, `cell_max_index`, `cell_min_index` | cell statistics |
| `<base>/batN/temp_mos`, `temp_1`, `temp_2`, `balance_current`, `runtime` | temperatures, balancing |
| `<base>/batN/charging`, `discharging`, `balancing`, `heating`, `precharging` | `ON` / `OFF` |
| `<base>/batN/errors`, `errors_bitmask` | alarm text and bit mask |
| `<base>/batN/cell_01` … `cell_NN`, `cell_01_r` … | cell voltages (V), balance wire resistances (Ω) |
| `<base>/batN/json` | all data of the battery as one JSON (same as `/api/data?b=N-1`) |
| `<base>/batN/energy_out_today`, `energy_in_today` | energy today, kWh |
| `<base>/batN/battery_time_today` | time on battery today, min |
| `<base>/batN/energy_out_total`, `energy_in_total` | lifetime energy counters, kWh (HA Energy dashboard) |
| `<base>/batN/flow` | `charge` / `idle` / `discharge` / `unknown` |

With discovery enabled every battery appears in HA as a separate device named as in the settings.
HA derives entity IDs from that name, so set the names before the first connection to HA. When a
BMS is offline its sensors become *unavailable* instead of showing stale values; disabling a
battery removes its device from HA. Discovery is re-published when HA restarts. Wire-resistance
sensors are created disabled.

## HTTP API

| Method and path | Purpose |
|---|---|
| `GET /api/all` | data of all enabled batteries in one request |
| `GET /api/data?b=N` | data of battery N (0-based) and a short list of all batteries |
| `GET /api/status` | Wi-Fi, BMS, MQTT state, memory, uptime, clock, storage |
| `GET /api/config` | settings (passwords are never returned) |
| `GET /api/wifi/scan[?start=1]`, `/api/ble/scan[?start=1]` | Wi-Fi / Bluetooth scan |
| `POST /api/config/wifi`, `/bms`, `/mqtt`, `/system`, `/lang` | save settings (form-urlencoded) |
| `POST /update` | firmware update (`…-ota.bin`) |
| `GET /api/raw?b=N` | last raw BMS frames in HEX, for diagnostics |
| `GET /api/stats?b=N&days=31` | statistics: today and recent days |
| `GET /api/events?b=N&date=YYYYMMDD` | transitions of one day |
| `GET /api/stats.csv?b=N&type=days\|events` | CSV export |
| `POST /api/time` | set the clock from the browser (only while it is not set) |
| `GET /api/backup` | statistics backup (`*.jkstats`, binary) |
| `POST /api/restore` | restore from a backup (multipart upload); `GET /api/restore` — progress and result |

## Building from source

[PlatformIO](https://platformio.org/) (VS Code extension or CLI):

```bash
pio run -e esp32c3 -t upload        # ESP32-C3 SuperMini: build and flash over USB
pio run -e esp32s3cam -t upload     # ESP32-S3 N16R8 CAM: build and flash over the COM port
pio device monitor -e esp32s3cam    # serial log
```

In VS Code choose the environment in the status bar (`env:esp32c3` / `env:esp32s3cam`). Every build
also writes `release/jk-bms-<environment>-<version>-full.bin` and `-ota.bin`; the version comes from
`FW_VERSION` in `include/config.h`. The S3 partition table is `partitions_s3_16mb.csv`. For a C3 board
with a separate USB-UART chip (CH340/CP2102) remove the `ARDUINO_USB_MODE` and
`ARDUINO_USB_CDC_ON_BOOT` lines from `[env:esp32c3]`; on the S3 set `ARDUINO_USB_CDC_ON_BOOT=1` to get the
log on the native *USB* port instead of *COM*.

Settings in `include/config.h` (board-specific values are in `#if BOARD_S3` blocks): pins, number of batteries (`BMS_COUNT`, 1–3; for 3 also raise
`CONFIG_BT_NIMBLE_MAX_CONNECTIONS` in `platformio.ini`), time zone `TZ_INFO`, statistics thresholds
(`STATS_IDLE_W` 20 W, `STATS_EXIT_W` 10 W and other `STATS_*`), default language (`DEFAULT_LANG`), Wi-Fi timings.

**Translations.** Page texts in `src/web_ui.h` are written in Ukrainian; English comes from the
dictionary in `tools/i18n/en.py`. After changing page texts run

```bash
python3 tools/i18n/build.py
```

It lists any untranslated text (and fails) and regenerates `src/web_i18n.h`. Messages produced by the
board itself use `L("…", "…")` in the C++ code.

**Icon.** The tab and home-screen icons come from `tools/icons/icon.svg`; after editing it run
`python3 tools/icons/build.py` (needs Playwright) to regenerate `src/web_icons.h`.

**Tests** of the board-independent logic (UART frame parsing, statistics, statistics backup and restore
with an in-memory file system, for both ESP32-C3 and ESP32-S3 capacities) run on a computer with g++:

```bash
cd test && ./run.sh
```

## Project structure

```
include/config.h      pins, timings, defaults (language, time zone, statistics) per board
partitions_s3_16mb.csv  flash layout of the ESP32-S3 N16R8 (2 × 6 MB firmware, 3.9 MB statistics)
src/main.cpp          start-up, button, LED
src/jk_ble.*          BMS link: Bluetooth (NimBLE, JK02 protocol) and UART, one slot per battery
src/jk_uart_proto.*   GPS-port protocol (4E 57): request, frame assembly, checksum, decoding
src/stats_core.*      charge/discharge states, energy, time on battery, day boundary
src/stats.*           statistics storage in LittleFS, JSON for the pages, CSV, MQTT values
src/net.*             Wi-Fi station, open AP, captive DNS, mDNS, network scan
src/web.*             HTTP server, API, OTA
src/web_ui.h          pages and styles (embedded, no external resources)
src/web_i18n.h        English dictionary for the pages (generated by tools/i18n/build.py)
src/web_icons.h       browser tab / home-screen icons (generated by tools/icons/build.py)
src/mqtt.*            MQTT and Home Assistant discovery
src/settings.*        settings in NVS
tools/i18n/           translation dictionary and checker
tools/icons/          icon source (SVG) and generator
test/                 host tests
```

## Protocol notes

- The frame variant (24 or 32 cells) is detected automatically by checking which layout makes the
  sum of cell voltages match the pack voltage. If data looks wrong, set the protocol manually in the
  battery settings.
- Cross-checked fields: cell voltages and resistances, voltage, current, SOC, SOH, capacities,
  cycles, T1/T2/MOS, charge/discharge switches, balancing, alarms. Sensors T3–T5 and the BMS settings
  frame (0x01) are not decoded yet.
- The firmware only reads data and never writes to the BMS.

## Known limitations

- **ESP32-C3 with two batteries over Bluetooth may be somewhat unstable**: the C3 has a single core and
  little memory, shared by Bluetooth, Wi-Fi, the web server and MQTT. Occasional reconnects of a battery
  are possible. For two batteries the ESP32-S3 has much more headroom; one battery per C3 is the most
  stable setup.
- The web interface has no password — intended for a home network.
- The time zone for the statistics day boundary is a compile-time setting (`TZ_INFO`, default Kyiv).
- Wired (UART) mode has not been tested on real hardware yet.
- JK04 (hardware 3.x) BMS are not supported.

## Credits

- JK02 Bluetooth and GPS-port protocol details from
  [syssi/esphome-jk-bms](https://github.com/syssi/esphome-jk-bms) and
  [fl4p/batmon-ha](https://github.com/fl4p/batmon-ha). Thank you!
- Developed with the help of [Claude](https://claude.ai), an AI assistant by Anthropic.
- Case: [Printables model 1129840](https://www.printables.com/model/1129840-time-of-flight-case-esp32-c3-super-mini-vl53l1x-ti) by its author.

This project is not affiliated with Jikong / JK BMS. Use at your own risk.

## License

Licensed under the [Apache License, Version 2.0](LICENSE).
