# Changelog

All notable changes to this project will be documented in this file.

---

## 2026-12-10

- **New: Standby switch (EP50).** On puts the RoCon in Standby (operating mode 1, only frost
  protection active), off restores the operating mode read before (Heating if none was read).
  Meant for periods away from home, for example from a Home Assistant automation. The
  operating mode (`operating_mode`) is added to the curated writable parameters. The quirk
  names the switch "Standby". The device must be removed and added again in ZHA to see the
  new endpoint
- Tested on hardware on 10/12: on wrote operating mode 1 and the RoCon answered 1, off wrote 3
  (the mode read before) and the RoCon answered 3
- **Known:** when ZHA "Reconfigure" is pressed, some bind requests from ZHA fail (OnOff,
  AnalogOutput, AnalogInput, BinaryInput); reporting configuration succeeds. Values still
  reach Home Assistant, because the bridge sends its reports to the coordinator address.
  Cause not verified (probably a full binding table)
- Binaries rebuilt from this source

---

## 2026-12-06

- **New: DHW time program from Home Assistant (EP38–49).** Start and end of the three DHW
  cycles, one set for weekdays (Mon–Fri, EP38–43) and one for the weekend (Sat–Sun, EP44–49),
  as numbers in hours with 15-minute steps. A change rewrites the three cycles of every day
  of the block. The commands (`FA 17 DK`, values in quarter hours, `80` = empty cycle) are
  not in the reference projects: they were found by sniffing the bus while changing the
  program from the panel. The device must be removed and added again in ZHA to see the new
  endpoints
- **Fix:** after a restart of the bridge, Home Assistant could keep showing an old state for
  the maintenance switches (for example LOG off while the Bluetooth log was on). The one-shot
  state report of EP20–23 failed (`ESP_FAIL`): in esp-zigbee-lib 2.0.5 a one-shot report is
  refused when the attribute has no reporting configuration, and EP20–23 had none. Now the
  firmware configures reporting and binding for EP20–23 too, sends the configuration requests
  in groups of 4 every 100 ms (sent all at once, the last ones were lost: EP22–23 still
  failed) and sends the state report only once the configuration is done. Tested on hardware
  on 06/12: the four reports succeed
- The bus sniffer (`SNIFF_MODE_ENABLED`) prints with the log system, so its lines also reach
  the live log over Bluetooth (LOG switch)
- **Docs:** README section on the DHW time program and its CAN frames
- Tested on hardware on 06/12: the 12 values match the panel; writes from Home Assistant
  (weekdays 06:00–06:30 / 06:30–21:00 / 21:00–23:00, weekend 06:45–07:00 / 07:00–21:00 /
  21:00–23:00) were sent with no failed frame and the following reads from the RoCon kept
  the new values
- Binaries rebuilt from this source

---

## 2026-12-02

- **Changed:** Zigbee manufacturer name `Scavenrage` instead of `Handmade!` (the quirk matches
  the new name). Update the quirk in Home Assistant, flash, then remove and add the device
  again in ZHA so that the new name is read and the quirk applies
- Binaries rebuilt from this source

---

## 2026-11-30

- **New entities (read-only, EP34–37):** heat produced by the backup heater for heating
  (`ehs_for_ch`) and for DHW (`qboh`), room temperature set value (`target_room1_temperature`,
  shifts the heating curve) and day heating limit (`heating_limit_day`). The firmware already
  read them from the bus. The device must be removed and added again in ZHA to see them
- Electrical energy (`total_electrical_energy`, EP33) was tried and removed: on the author's
  unit it always reads 32768 (0x8000, value not provided), so a COP needs an external meter
- **Quirk:** the two backup-heater energy counters are marked as increasing totals. Seen in
  Home Assistant: Analog Input entities keep the firmware description as name, the quirk
  `fallback_name` is not used for them (comment on EP32 corrected)
- **Fix:** the flow rate is sent in L/min (the RoCon value in l/h divided by 60) with the
  BACnet unit "liters per minute". With the unit "liters per hour" Home Assistant showed the
  l/h number labelled "L/min" (for example 922 L/min instead of 922 l/h ≈ 15.4 L/min). After
  the update reload or re-add the device in ZHA so that the new unit is read
- **Docs:** README photos of the assembled and installed board, new Home Assistant screenshot
- 27/11 → 30/11: no freeze and the bridge never unavailable; heating demand follows the room
  thermostat wired to the RoCon (living room)
- Tested on hardware on 30/11 and 02/12: EP34–37 show plausible values (backup heater 24 and
  359 kWh, room set value 21.5 °C, heating limit 19 °C), flow rate 12.8 L/min with the pump at 50 %
- Binaries rebuilt from this source

---

## 2026-11-27

- **Fix:** the compressor status showed short false "on" pulses (≈ 110 ms, two every 7 minutes,
  even with the compressor off). Frames sent by other nodes on the bus (the bus is shared with
  the RoCon panel) were decoded as values when they carried the same parameter index. Now a
  value is accepted only from the CAN ID of the node that answers that parameter: 0x180 for
  `31 …` requests, 0x300 for `61 …`, 0x500 for `A1 …` (the same `can_id` values as the Trunks1982
  project). Seen in the BLE log of the night of 26–27/11
- Night of 26–27/11 (first full night with the 2026-11-26 build): no freeze, a single clock
  check, minimum free heap stable at ≈ 49.9 KB, no CAN errors
- **Docs:** "Energia totale" (`total_energy_produced`, QWP in the RoCon manual p. 51, "total
  amount of heat in the heat pump") is consistent: it grows by the same amount as heating + DHW
  (26/11 17:01 → 27/11 07:27: +26 kWh = +18 + 8), but counts from a reset of unknown cause, so
  it is lower than the sum of the two counters. It is not unreliable, as first written
- **Docs:** behaviour of "Mandata richiesta" (`target_supply_temperature`) described in the README:
  0 with no demand, heating curve value in heating, 40 °C during defrost, DHW target during DHW
- Tested on hardware on 27/11 (≈ 08:49–10:07): no false compressor pulses with the compressor
  off (two stops of ≈ 20 minutes); the changes seen during a defrost (mode 3) are real stops of
  about one minute. Outdoor temperature, compressor and the other values still update

---

## 2026-11-26

- **Fix (important) — values frozen in Home Assistant for hours.** The daily RoCon clock check
  was scheduled with a single Zigbee scheduler alarm lasting many hours. The esp-zigbee-lib 2.x
  scheduler works with 32-bit timers, so that delay overflowed: the alarm fired every
  ≈ 71.6 minutes (2³² µs) instead of once a day, in several copies, and at one of those firings
  the other alarms stopped running (sending values every 2 s, keepalive). The bridge stayed
  connected and still accepted commands, but sent no more values until it was restarted. Seen
  in the BLE log on 25–26/11: both freezes started exactly at a clock check
  - No Zigbee alarm is longer than 5 minutes any more: the time of the next clock check is kept
    with `esp_timer` (64-bit) and checked every 60 s; the clock is synchronised once a day
    (20:00) as intended
  - Only one answer per time request is accepted (up to 6 were arriving), and a new request
    cancels the previous one
- **New:** watchdog on the alarm chains: if sending values (every 2 s) or the keepalive
  (every 60 s) stops for more than 3 minutes, the bridge enters deep sleep for 3 s and restarts
  keeping the credentials
- **Fix:** a steering request refused by the stack was never retried; it is now retried after
  30 s and counted as a steering failure
- **New:** if the bridge stays not connected for more than 15 minutes it enters deep sleep
  for 3 s and restarts keeping the credentials
- **Changed:** the daily RoCon clock check runs at 20:00 instead of 03:30 (on the night of a
  DST change the clock is corrected the same evening, or at once if the bridge restarts)
- **Fix:** right after a restart Home Assistant showed 0 / off for a few seconds. Zigbee now
  starts only after the first full round of CAN readings (≈ 27 s, at most 60 s if the bus does
  not answer), and the values already read are written to the attributes as soon as the stack
  starts
- **New entities (read-only):** flow, return, target flow and backup-heater flow temperatures,
  RoCon outdoor temperature, flow rate, circulation pump speed, compressor and heating pump
  status, compressor hours, energy produced for heating / DHW / total, operating mode code,
  DHW hysteresis, heating curve slope and the mixer-circuit flow offset ("Slope Offset")
  (EP12–19, EP24–32). The device
  must be removed and added again in ZHA to see them
- **Quirk:** names for the temperature sensors; compressor hours and energy counters marked as
  increasing totals (long-term statistics, Energy dashboard)
- Free heap and its minimum are printed in the 5 s status line
- **Docs:** `supply_temperature_adjustment_heating` is the "Slope Offset" of the RoCon manual
  (flow raise for a mixer circuit, 0–50 K, factory 5 K), not a parallel shift of the heating
  curve as first written; the firmware describes it as "Slope Offset". Counter names
  ("Ore compressore", "Energia …") added to the quirk
- Tested on hardware from 26/11 to 30/11 (see the entries above)

---

## 2026-11-18

- **Fix (important):** when the coordinator stayed unreachable for 6 consecutive keepalive
  pings (≈ 4–5 minutes) the firmware erased the Zigbee credentials. Switching off the
  coordinator for a few minutes (Home Assistant maintenance, faulty USB stick) therefore
  un-paired the bridge. Now the bridge enters deep sleep for 3 s and restarts **keeping the
  credentials**; at boot the stack retries the rejoin with the stored network data, and the
  cycle repeats until the coordinator is back. The erase after steering remains only for the
  invalid short address 0xFFFF
- Tested with the coordinator switched off for 10 minutes: the bridge rejoined by itself
  when it came back, without pairing again
- Binaries rebuilt from this source

---

## 2026-11-16

First published version: esp-zigbee-lib 2.0.5 (1.x compatibility layer), joins on any channel
(11–26), DHW control and sensors, RoCon clock sync, maintenance switches EP20–23 with the
Web Bluetooth pages, ZHA quirk.
