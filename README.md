# Daikin Altherma (RoCon) — Zigbee bridge (ESP32-H2)

A bridge between the **RoCon CAN bus** of a Daikin Altherma heat pump (EHSX08P30BB with the
Rotex RoCon B1 control panel) and **Home Assistant (ZHA)** over Zigbee, built on an **ESP32-H2**.
It reads the heat pump parameters over CAN, exposes the useful ones as standard Zigbee
entities, lets Home Assistant change the domestic hot water (DHW) settings, and keeps the RoCon
clock in sync with Home Assistant.

![Home Assistant device page](ha/ha.png)

## Features

- **Reads 106 RoCon parameters** in a round-robin poll over CAN (one request every 250 ms).
- **Exposed to Home Assistant**: DHW tank temperature, water pressure, error code, operating
  mode (DHW / heating / cooling / defrost), flow / return / target flow temperatures, RoCon
  outdoor temperature, flow rate, pump speed, compressor and pump status, compressor hours,
  produced energy (heating, DHW, total), backup-heater energy (heating, DHW),
  DHW hysteresis, heating curve slope, mixer-circuit flow offset, room temperature set value,
  heating limit.
- **Writable from Home Assistant**: "1x hot water" (one-shot DHW boost), **Standby** (for
  periods away from home: only frost protection stays on), the three DHW
  setpoints (35–70 °C, 0.5 °C steps) and the **DHW time program** (start and end of the three
  cycles, one set for weekdays and one for the weekend, 15-minute steps). The time program
  commands are not documented by the projects listed in [Credits](#credits): they were captured
  on the bus while changing the program from the panel.
- **Clock sync**: reads the local time from the Zigbee coordinator (DST included) at start-up
  and every day at 20:00, and corrects the RoCon date and time when they differ by more than
  2 minutes. Writing the RoCon clock is not documented by the projects listed in
  [Credits](#credits): the commands were captured on the bus while setting the clock from the panel.
- **Maintenance switches** in Home Assistant: firmware update over Bluetooth, serial download
  mode, Zigbee factory reset, live log over Bluetooth (see [Maintenance switches](#maintenance-switches)).
- Only a curated list of parameters can be written; every other parameter is read-only in the
  firmware, even if the RoCon accepts writes.
- **Zigbee router**, joins a network on any channel (11–26).

## Repository layout

| Path | Content |
|---|---|
| `firmware/` | ESP-IDF project (ESP32-H2) |
| `firmware/main/` | `main.c` (CAN polling task), `can_bus.c` (TWAI driver), `rocon_params.c` + `rocon_table.h` (parameter table, decode, write builder), `zigbee.c` (Zigbee/ZHA), `timesync.c` (RoCon clock), `ble_update.c`, `ble_log.c`, `maint.c` (maintenance), `led.c` |
| `firmware/tools/gen_rocon_table.py` | Generates `rocon_table.h` from the parameter list of the Trunks1982 project |
| `tools/` | Web pages for Bluetooth update and Bluetooth log (`ble_update.html`, `ble_log.html`) |
| `ha/` | ZHA quirk (`altherma_quirk.py`) and Home Assistant screenshot |
| `hardware/` | EasyEDA Pro schematic and PCB (`.epro2`), schematic and PCB images, photos of the assembled and installed board |
| `binaries/` | Ready-to-flash firmware (see [Flashing without ESP-IDF](#flashing-without-esp-idf)) |
| `CHANGELOG.md` | Changes between published versions |

## Hardware

![Schematic](hardware/Schematic.png)

| PCB | Assembled board | Running (LED on) |
|---|---|---|
| ![PCB](hardware/PCB.webp) | ![Assembled board](hardware/Board.jpg) | ![Board running](hardware/Board_LED.jpg) |

The design files `hardware/Schematic.epro2` and `hardware/PCB.epro2` are **EasyEDA Pro** projects:
open them with EasyEDA Pro (desktop app or the web editor at [pro.easyeda.com](https://pro.easyeda.com)).
`hardware/Schematic.png` is an export of the schematic and `hardware/PCB.webp` a view of the
PCB layout, for quick viewing.

The bridge plugs into connector **J13** of the RoCon BM1 board, which carries the CAN bus and a
+20 V supply.

> **Safety:** the heat pump is mains powered. Switch the whole system off before opening it
> and connecting the bridge.

### Mounting on J13

U5 mates with the original J13 connector **rotated by 180°**. Inside the heat pump the
connectors face so that their cables leave towards the inside of the unit; turned the other
way round, the plug still fits, and the PCB sits right in front of the connector, out of the way.

![Bridge mounted on J13 of the RoCon BM1 board](hardware/Installed_J13.jpg)

### Connector to the RoCon — U5 (DB301V-5.0-4P)

| U5 pin | Signal |
|---|---|
| 4 | +20 V (from the RoCon) |
| 3 | GND |
| 2 | CAN L |
| 1 | CAN H |

### Power — jumper H2

The bridge can be powered either by the heat pump or by USB, selected with the jumper on H2
(marked **20V** and **USB** on the PCB):

| Jumper | Power source |
|---|---|
| H2 1–2 (**20V**) | +20 V from the RoCon (U5 pin 4, through fuse F2) |
| H2 2–3 (**USB**) | VBUS of the USB-C connector |

H2 pin 2 feeds the input of the DC/DC converter U1. With the jumper on **20V**, the USB-C
connector can still be used for flashing and logs: its VBUS is then not connected.

### Main parts

| Ref | Part | Function |
|---|---|---|
| U3 | ESP32-H2-MINI-1-N4 | MCU, Zigbee and Bluetooth LE, 4 MB flash |
| U4 | SN65HVD230DR | 3.3 V CAN transceiver (RS to GND through R4 10 kΩ) |
| U1 | TSR 1-2433E | DC/DC converter, input from H2 (+20 V or USB 5 V) → 3.3 V |
| H2 | 3-pin header + jumper | Power source selection (20V / USB) |
| F2 | RF1343-000 | Resettable fuse on the +20 V input |
| R3 | 120 Ω | CAN termination between CAN H and CAN L |
| USB | USB4105-GF-A-120 | USB-C: ESP32-H2 native USB (flashing and logs), optional power through H2 |
| SW1 | push button | BOOT (GPIO9): factory reset / download mode |
| SW2 | push button | RESET (EN) |
| LED | yellow LED + R21 1 kΩ | Status LED (GPIO22) |

Header H1 (4 pins): 1 TX, 2 RX, 3 GND, 4 3.3 V — UART0 serial console.

### GPIO map

| GPIO | Function |
|---|---|
| 4 | CAN TX → SN65HVD230 D |
| 5 | CAN RX ← SN65HVD230 R |
| 9 | BOOT button (10 kΩ pull-up) |
| 8 | 10 kΩ pull-up (strapping pin) |
| 22 | Status LED |
| 26 / 27 | USB D− / D+ |
| TXD0 / RXD0 | Serial console (header) |

## Status LED

| Pattern | Meaning |
|---|---|
| Fast blink (100 ms) | Starting |
| Double blink every 2 s | Searching for a Zigbee network |
| Single blink every 5 s | Operational |
| Slow blink (500 ms on/off) | Bluetooth update mode |
| 3 fast blinks every 3 s | CAN bus not working, or no frame received for 10 s |
| Steady on | Factory reset in progress |

## Zigbee endpoints (ZHA)

Manufacturer `Scavenrage`, model `AlthermaBridge`, router. Joins a network on any channel (11–26).

| EP | Cluster | RoCon parameter | Home Assistant |
|---|---|---|---|
| 1 | On/Off | `1_dhw` | Switch "1x hot water" (one-shot DHW boost) |
| 2 | Analog Output | `target_hot_water_temperature_1` | Number, DHW setpoint 1 (35–70 °C) |
| 3 | Analog Output | `target_hot_water_temperature_2` | Number, DHW setpoint 2 (35–70 °C) |
| 4 | Analog Output | `target_hot_water_temperature_3` | Number, DHW setpoint 3 (35–70 °C) |
| 5 | Temperature Measurement | `tdhw1` | DHW tank temperature |
| 6 | Analog Input | `water_pressure` | Water pressure (bar) |
| 7 | Analog Input | `error_code` | RoCon error code |
| 8 | Binary Input | `mode_of_operating` = 4 | DHW production active |
| 9 | Binary Input | `mode_of_operating` = 1 | Heating active |
| 10 | Binary Input | `mode_of_operating` = 2 | Cooling active |
| 11 | Binary Input | `mode_of_operating` = 3 | Defrost active |
| 12 | Temperature Measurement | `tv` | Heating flow temperature |
| 13 | Temperature Measurement | `tr` | Heating return temperature |
| 14 | Temperature Measurement | `tvbh` | Flow temperature after the backup heater |
| 15 | Temperature Measurement | `target_supply_temperature` | Target flow temperature requested now (see below) |
| 16 | Temperature Measurement | `temperature_outside` | Outdoor temperature seen by the RoCon |
| 17 | Analog Input | `flow_rate` | Flow rate (L/min; the RoCon gives l/h, the firmware divides by 60) |
| 18 | Analog Input | `circulation_pump` | Circulation pump speed (%) |
| 19 | Binary Input | `status_kompressor` | Compressor running |
| 20 | On/Off | — | BLE (maintenance) |
| 21 | On/Off | — | PROG (maintenance) |
| 22 | On/Off | — | RESCRED (maintenance) |
| 23 | On/Off | — | LOG (maintenance) |
| 24 | Binary Input | `status_kesselpumpe` | Heating pump running |
| 25 | Analog Input | `runtime_compressor` | Compressor running hours (h) |
| 26 | Analog Input | `qch` | Energy produced for heating (kWh) |
| 27 | Analog Input | `qdhw` | Energy produced for DHW (kWh) |
| 28 | Analog Input | `total_energy_produced` | Total heat produced by the heat pump (kWh), see below |
| 29 | Analog Input | `operating_mode` | Selected operating mode, as a code (see below) |
| 30 | Analog Input | `hp_hyst_tdhw` | DHW hysteresis (K) |
| 31 | Analog Input | `heating_curve` | Heating curve slope |
| 32 | Analog Input | `supply_temperature_adjustment_heating` | "Slope Offset": flow raise for a mixer circuit (K), see below |
| 34 | Analog Input | `ehs_for_ch` | Heat produced by the backup heater for heating (kWh) |
| 35 | Analog Input | `qboh` | Heat produced by the backup heater for DHW (kWh) |
| 36 | Analog Input | `target_room1_temperature` | Room temperature set value (°C): shifts the heating curve |
| 37 | Analog Input | `heating_limit_day` | Heating limit, day (°C): summer switch-off |
| 38–43 | Analog Output | DHW program, Mon–Fri | Numbers "ACS feriali F1/F2/F3 inizio/fine" (h, 0–24) |
| 44–49 | Analog Output | DHW program, Sat–Sun | Numbers "ACS festivi F1/F2/F3 inizio/fine" (h, 0–24) |
| 50 | On/Off | `operating_mode` = 1 | Switch "Standby" (see below) |

EP1 also has a **Time** cluster client, used to read the local time from the coordinator for
the clock sync. Analog Output, Analog Input and Binary Input entities take their name from the
ZCL `description` attribute; the temperature sensors have none, so the quirk in `ha/` names
them, together with the maintenance switches EP20–23. EP12–19, EP24–32 and EP34–37 are
read-only. EP33 is not used: `total_electrical_energy` was tried and removed, because on the
author's unit it always reads 32768 (0x8000, value not provided); a COP needs an external meter.

`operating_mode` codes (from the Trunks1982 table): 1 standby, 3 heating, 4 reduced,
5 summer, 11 automatic 1, 12 automatic 2, 17 cooling. Units and dividers of all values come from
the same table; on some units a counter may read a "not available" value (for example −40.0 °C
for an absent probe).

`target_supply_temperature` is the flow temperature the RoCon requests at that moment, so it
follows what the heat pump is doing (seen in Home Assistant on 26–27/11): 0 °C with no demand,
the heating curve value while heating (27–29 °C at 0–2 °C outdoor, slope 0.40), 40 °C during a
defrost, the DHW target during a DHW cycle (40.5 / 48 °C).

`total_energy_produced` is QWP in the RoCon manual (p. 51, "total amount of heat in the heat
pump"). It grows by the same amount as `qch` + `qdhw` (26/11 17:01 → 27/11 07:27: +26 kWh =
+18 + 8), but it counts from a reset whose cause is not known, so it is lower than the sum of
the two counters. The quirk marks it as an increasing total, so a reset does not spoil the
long-term statistics.

Checked in the RoCon installer manual (FA ROTEX RoCon HP 01/2016):
- **`supply_temperature_adjustment_heating` is the "Slope Offset"** (p. 54): the increase of the
  heat pump flow target compared to the flow temperature requested by a *mixer* circuit
  (RoCon M1), 0.0–50.0 K, factory 5.0 K. It is **not** a parallel shift of the heating curve of
  the direct circuit.
- **The heating curve** (p. 22–23, fig. 3-15) depends on the outdoor temperature, the slope
  (`Heat-Slope`, 0.0–3.0, factory 0.5; suggested 0.5–0.9 for underfloor heating) and the
  **room temperature set value**: changing the room setpoint shifts the curve in parallel. The
  automatic parallel shift from the measured room temperature (`Room Influence`) needs the
  RoCon U1 room station.

The three DHW setpoints are the three switching cycles of the RoCon DHW time program.

**Standby (EP50).** On writes operating mode 1 (Standby) to the RoCon; off writes back the
last operating mode read from the bus before the standby (Heating if none was read yet). The
switch also follows the RoCon: it shows on when Standby is selected on the panel. In Standby
heating and DHW are off and only frost protection stays active (RoCon manual p. 48: pumps on
below [T-Frost Protect], heating when a flow, tank or room sensor drops below 7 °C / 5 °C,
p. 24–25). Frost protection is missing if [T-Frost Protect] is set to Off, or while an energy
supplier blocks the heat pump (HT/NT or SMART GRID, p. 25). The tank is cold after a long
Standby: switch it off a few hours before coming back. The operating mode write
(`30 00 FA 01 12 VV 00`) is the select of the Trunks1982 project.

**DHW time program (EP38–49).** Each cycle has a start and an end, in hours with 15-minute
steps (6.25 = 06:15, 24 = 24:00). The RoCon has a program for every day of the week; the
bridge exposes two blocks: *feriali* (weekdays, read from Monday) and *festivi* (weekend, read
from Saturday). Changing one value from Home Assistant rewrites the three cycles of every day
of that block (Monday–Friday or Saturday–Sunday), the same way the panel writes one day.
Different times for single days are not supported: set them on the panel, and note that the
next write from Home Assistant overwrites the whole block again.
- An empty cycle ("--:--" on the panel) reads 0 for both start and end. To empty a cycle,
  set start = end.
- A start later than the end is refused, and the entity goes back to the RoCon value within
  about a minute. To move a cycle later, set the end first, then the start.
- The values are read again after each full poll cycle (about 28 s).

### Exposed entities vs. what the RoCon offers

The entities above are **only part** of what is available: the ones useful to follow domestic
hot water and heating.

- **Already read, not exposed.** The firmware polls all **106 parameters** of the table
  (a full cycle takes about 27 s) and decodes every reply, but only 29 are sent to Home
  Assistant. The others include the night heating limit and the cooling limits, quiet mode,
  smart grid, backup heater settings, legionella protection, room setpoints 2 and 3 of the
  automatic modes. The full list is in
  `firmware/main/rocon_table.h`.
- **Adding one** means a line in the `s_map` table and an endpoint in `create_endpoints()`
  (`firmware/main/zigbee.c`). To make it writable it must also be added to
  `s_curated_writable` in `firmware/main/rocon_params.c`: the `writable` flag of the table alone
  is not enough, on purpose.
- **Not reverse-engineered yet.** The RoCon has more than these 106 parameters. Known gaps:
  the heating time programs (only the DHW program is decoded, see above); the panel reads at
  least one parameter that is not in the table (`FA C0 B4`); after a "1x hot water" command four unknown values (`0A 5D`, `79 5D`, `0A 5E`,
  `0A 53`) were seen changing for about 2 s; sending a room temperature, as a RoCon U1 room
  station does, is not possible today.
- **Clock and DHW program are new.** Date and time are read-only in the projects in
  [Credits](#credits), and the time programs are not in their tables; the commands used here
  were found by sniffing the bus while changing them from the panel.

To look for more, set `SNIFF_MODE_ENABLED` to 1 in `firmware/main/config.h`: the bridge stops
polling and prints every frame on the bus (time, ID, data, parameter name when known), so you
can change a setting on the panel and see which frame it sends.

### ZHA quirk

`ha/altherma_quirk.py` names the temperature sensors (EP5, EP12–16) and the maintenance
switches BLE, PROG, RESCRED and LOG (EP20–23), and marks the compressor hours and the energy
counters (EP25–28) as increasing totals, so they can be used in long-term statistics and in
the Energy dashboard. Copy it into your custom quirks folder (`zha: custom_quirks_path:` in
`configuration.yaml`) and restart Home Assistant. Without the quirk the device works the same;
those entities only have generic names and plain measurement statistics.

## Maintenance switches

Four virtual switches let you maintain the bridge from Home Assistant, without opening the
heat pump. Each action starts 1.5 s after the command, so that the Zigbee reply is sent first.

| Switch | EP | What it does |
|---|---|---|
| **BLE** | 20 | Restarts in **Bluetooth update mode**: Zigbee and CAN are not started, only Bluetooth LE for 10 minutes, then the bridge restarts normally. Use it with `tools/ble_update.html`. |
| **PROG** | 21 | Restarts in **serial download mode** (ROM bootloader), ready for `esptool` over USB. |
| **RESCRED** | 22 | **Zigbee factory reset**: erases the Zigbee credentials and restarts; the bridge must be paired again. Same as holding BOOT for 5 s. |
| **LOG** | 23 | **Log over Bluetooth**: ON starts Bluetooth LE next to Zigbee and sends the firmware log to `tools/ble_log.html`; it stays on after restarts until it is switched OFF (or BOOT is pressed briefly, 0.3–5 s). Switching it on or off restarts the bridge. |

After every restart the bridge reports the real state of these switches to Home Assistant, so
they do not stay ON in the UI.

### Bluetooth web pages

The pages in `tools/` use **Web Bluetooth**: open them in **Chrome or Edge** (desktop or Android),
directly from disk or from any web server. Firefox and Brave do not support Web Bluetooth.

**Firmware update — `tools/ble_update.html`**

1. Turn on the **BLE** switch in Home Assistant. The LED starts blinking slowly; you have
   10 minutes.
2. Open `ble_update.html`, click **Choose the .bin file…** and choose the application image
   (`altherma_bridge.bin`, the same file flashed at `0x20000`).
3. Click **Find device and send** and pick the device named `Altherma-XXXX`.
4. At the end the image is verified and the bridge restarts with the new firmware, still paired.

The bridge refuses images of another project (the project name inside the image must match)
and images larger than the OTA partition (1.5 MB). Option: **Erase the Zigbee credentials at the
end** (the bridge must then be paired again). The **Erase Zigbee credentials** button erases them
without updating.

**Live log — `tools/ble_log.html`**

1. Turn on the **LOG** switch in Home Assistant (the bridge restarts).
2. Open `ble_log.html`, click **Connect device** and pick `AlthermaLog-XXXX`.
3. The log is shown live and the page reconnects by itself after a restart. **Save .txt**
   downloads everything received; the filter shows only lines containing the given words.
4. Turn **LOG** off when you are done (or press BOOT briefly).

The log is also available on the serial console (UART0 header and USB). On the UART0 console you
can type `prog` (download mode), `reset` (restart) or `help`.

## RoCon CAN bus — what matters

- **20 kbit/s, triple sampling**, standard 11-bit IDs.
- The bridge sends its requests with CAN ID **0x680** (the same ID used by the Trunks1982 ESPHome
  component); the replies come from ID **0x180**. The RoCon panel itself uses ID 0x10A, so the bus
  is shared by several masters: the bridge only adds its own requests.
- Read request: `31 00 FA xx yy 00 00`; write: `30 00 FA xx yy` + value. The parameter table
  (index, value offset and size, scale) is generated from the Trunks1982 project by
  `firmware/tools/gen_rocon_table.py`.
- Clock: day, month, year (2 digits), hour and minute are written with `30 00 FA 01 22..26 VV 00`.
  Frames must be spaced (the bridge waits 100 ms): with 10 ms between frames one was lost. The
  bridge reads the values back to verify them and retries up to 3 times.
- DHW time program: read with `31 00 FA 17 DK 00 00`, written with `30 00 FA 17 DK SS EE`.
  D = day (1 = Monday … 7 = Sunday), K = cycle (0–2), SS / EE = start / end in quarter hours
  (`14` = 05:00, `60` = 24:00), `80 80` = empty cycle. The board (ID 0x180) answers
  `22 xx FA 17 DK SS EE`. The panel writes the three cycles of a day about 10 ms apart; the
  bridge waits 20 ms between frames. Indices `FA 15`, `FA 16` and `FA 19` answered `80 00` on
  the author's unit; `FA 18 10` reads 05:00–21:00 (meaning not known).
- After a write from Home Assistant, readings that still carry the old value are ignored for
  30 s, because the RoCon can keep answering with the previous value for a few seconds.

## Building

- **ESP-IDF v5.5.6**, target `esp32h2`.
- **esp-zigbee-lib 2.0.5** (no ZBOSS) through its 1.x compatibility layer
  (`CONFIG_ZB_SDK_1xx=y`), NimBLE for Bluetooth LE. Components are downloaded by the IDF
  Component Manager.

From an ESP-IDF terminal, in `firmware/`:

```
idf.py set-target esp32h2
idf.py -p COMx build flash monitor
```

`sdkconfig` is generated from `sdkconfig.defaults`. Zigbee OTA is not available in the
esp-zigbee-lib 2.0.5 compatibility layer: updates are done over USB or Bluetooth.

## Flashing without ESP-IDF

The `binaries/` folder contains the firmware built with ESP-IDF 5.5.6 and esp-zigbee-lib 2.0.5,
flashed through the bridge's USB-C connector (ESP32-H2 native USB, no USB-serial adapter needed).
Checksums are in `binaries/SHA256SUMS.txt`.

| File | Offset | Use |
|---|---|---|
| `altherma-bridge-full.bin` | `0x0` | **First installation**: bootloader + partition table + app in one file |
| `bootloader.bin` | `0x0` | Separate parts (same content as the full image) |
| `partition-table.bin` | `0x8000` | |
| `ota_data_initial.bin` | `0x10000` | |
| `altherma_bridge.bin` | `0x20000` | **Update** of a bridge that is already installed (application only); also the file for the Bluetooth update |

> **Note:** the full image also overwrites the `nvs` area, so the Zigbee pairing is erased:
> the bridge must be paired again in ZHA. To update a bridge that is already working, flash
> only `altherma_bridge.bin` at `0x20000`, or use the Bluetooth update.

**Option 1 — browser (Chrome or Edge, no installation)**

1. Open [ESP Tool (esptool-js)](https://espressif.github.io/esptool-js/) and click **Connect**,
   choosing the bridge's USB port.
2. Add the file and its offset from the table above (`altherma-bridge-full.bin` at `0x0`
   for a first installation).
3. Click **Program**, then reset the bridge.

**Option 2 — esptool (Python)**

```
pip install esptool
esptool.py --chip esp32h2 --port COMx write_flash 0x0 altherma-bridge-full.bin
```

Update only:

```
esptool.py --chip esp32h2 --port COMx write_flash 0x20000 altherma_bridge.bin
```

If the board does not enter download mode automatically, use the **PROG** switch in Home
Assistant, or hold BOOT (GPIO9) while pressing RESET.

## Pairing with Home Assistant (ZHA)

1. In ZHA choose **Add device** (permit join).
2. Power the bridge: Zigbee starts after the first full round of CAN readings (about 27 s,
   at most 60 s if the bus does not answer), so that Home Assistant gets real values from the
   start. When it is not in a network it then searches automatically (LED double blink); once
   joined and the coordinator answers, the LED blinks once every 5 s.
3. Optional: install the quirk from `ha/` to name the temperature sensors and the maintenance
   switches.

After a firmware update that adds endpoints, ZHA does not see the new endpoints with
**Reconfigure**: the device must be removed and added again.

Factory reset (leave the Zigbee network): hold BOOT (GPIO9) for 5 seconds, or use the
**RESCRED** switch.

A bridge that was running a firmware based on esp-zigbee-lib 1.x keeps its pairing: the Zigbee
data is migrated once at the first start with `esp_zigbee_nvram_migrate()`.

## Network recovery

- **Coordinator keepalive**: every 5 minutes the bridge sends a ZDO request to the coordinator
  to check that the path is alive; a 40 s guard forces a failure if no answer ever arrives.
  Every successful keepalive also sends all exposed values again.
- **Coordinator unreachable**: after 6 consecutive failed keepalives (about 4–5 minutes) the
  bridge enters deep sleep for 3 s and restarts **keeping its Zigbee credentials**, then rejoins
  by itself. If the coordinator is still off (for example Home Assistant under maintenance) the
  cycle repeats until it is back: the bridge never needs to be paired again because of it.
- **Steering failures**: after 10 consecutive failed steering attempts (about 5 minutes) only
  `phy_init` (RF calibration data) is erased and the bridge restarts; the credentials are kept.
  A steering request refused by the stack is retried after 30 s and counted as a failure.
- **Not connected for too long**: if the bridge is not operational (network up and coordinator
  answering) for more than 15 minutes, it enters deep sleep for 3 s and restarts keeping its
  credentials. This covers states with no other way out.
- **Unclean reset**: after a panic, watchdog, brownout or unplanned software reset the bridge
  enters deep sleep for 3 s before starting Zigbee, because on ESP32-H2 a software reset can
  leave the 802.15.4 radio degraded. Restarts requested by the user (BLE update, LOG switch,
  factory reset, serial `reset`) skip it.
- **Zigbee watchdog**: if the Zigbee stack stops running its scheduled tasks for more than
  3 minutes, or if one of the alarm chains stops (sending values every 2 s, keepalive every
  60 s), the bridge enters deep sleep for 3 s and restarts keeping its credentials.
- **No long Zigbee alarms**: the esp-zigbee-lib 2.x scheduler uses 32-bit timers, so no alarm
  is longer than 5 minutes; longer waits (the daily clock check) are kept with the 64-bit
  `esp_timer` and checked every 60 s.
- The Zigbee credentials are erased **only** on request (BOOT held 5 s, RESCRED switch, BLE page)
  or when the stack reports the invalid short address 0xFFFF after steering.

## Credits

- [Trunks1982/Daikin-Rotex-HPSU-CAN-Seriell](https://github.com/Trunks1982/Daikin-Rotex-HPSU-CAN-Seriell)
  (MIT) — RoCon parameter list (CAN commands, offsets, scales), used to generate `rocon_table.h`.
- [Spanni26/pyHPSU](https://github.com/Spanni26/pyHPSU) — bus bitrate and CAN IDs.

## License

- Firmware, Home Assistant quirk and tools: MIT — see [LICENSE](LICENSE).
- Hardware (`hardware/`: schematics, PCB): CERN-OHL-P-2.0 — see [hardware/LICENSE](hardware/LICENSE).

Third-party: `firmware/main/rocon_table.h` is generated from data of
[Trunks1982/Daikin-Rotex-HPSU-CAN-Seriell](https://github.com/Trunks1982/Daikin-Rotex-HPSU-CAN-Seriell)
(MIT, Copyright (c) 2024 wrfz, 123Trunks); its license notice is kept in the file header.
