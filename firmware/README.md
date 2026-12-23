# PickleReef V2 firmware

Firmware for the control board (ESP32-S3-WROOM-1U-N16R8), plus a desktop simulator for trying out the control logic and the LCD menu without hardware.

## Layout

| Path | What |
|---|---|
| `lib/reef_core/` | All the control logic and the 1602 menu, in plain C++ with no Arduino code. The ESP32 build and the simulator both compile it. |
| `lib/reef_core/hal.h` | The only interface the logic uses to reach hardware. |
| `lib/reef_core/mcf8316_regs.h` | MCF8316D registers and fault bits, from the datasheet (SLLSFX9A). |
| `lib/reef_core/hublink.cpp` | The controller's ReefNet description: subsystems, sensors, settings, alarms and commands. The shared ReefNet library (`../../ReefNet`) does the protocol. |
| `src/` | ESP32 only: pin map (`pins.h`, from `docs/io-table.md`), the board's `Hal` (`hal_esp32.cpp`), the shared I2C bus and mux (`i2c_bus.cpp`), the MCF8316D and INA226 drivers (`drive_chips.cpp`), the serial console (`console.cpp`), the LCD driver, `main.cpp`. |
| `sim/` | Windows console simulator: the same logic against a simulated tank. |

## ESP32

```
pio run -e esp32s3                 # build
pio run -e esp32s3 -t upload       # flash over the USB-C (J20 or the panel USB)
pio device monitor
```

## Simulator

Needs the Visual Studio 2022 C++ build tools, and the shared ReefNet library in `Projects/ReefNet`, next to this project. The ESP32 build needs it there too.

```
sim\build.bat run     # build and run
sim\build.bat test    # build and run the scripted self-test (exit code 0 = pass); works with the simulator open
```

The simulated tank holds 150 L. It has:
- two 150 W heaters;
- evaporation of 6 mm an hour, topped up by the ATO;
- a fleece that clogs in about 20 minutes;
- pumps that spin up with a lag.

Time runs at x1 to x600; turning or pushing the menu knob drops it back to x1. Settings and latched alarms are saved to `reefsim-settings.txt` (one `key hex-bytes` line each), in the folder you run it from.

| Key | Does |
|---|---|
| ← ↑ / → ↓ | Turn the menu knob one click anticlockwise / clockwise |
| Enter (or space) | Push the menu knob |
| `+` `-` | Simulation speed |
| `1` / `2` | Stick the ATO low float dry / the max float tripped |
| `r` / `R` | Clog the fleece now / roll used up |
| `j` | Jam the roller motor (the encoder stops) |
| `4` | Skimmer overflow float |
| `p` `a` `b` | Lock the return pump / gyre A / gyre B motor (drive fault) |
| `v` | Drive 24 V off (fuse blown) |
| `5` `6` `7` | Unplug heater 1 / heater 2 / ambient probe |
| `o` | Probe 2 drifts 1 °C high |
| `h` / `H` | Both heater elements dead / heater 1's SSR welded on |
| `[` `]` | Room temperature down / up |
| `c` | ReefNet hub up / down |
| `n` | Block the return (no flow) |
| `e` | Drop the sump 5 mm |
| `w` | ATO reservoir empty |
| `q` | Quit |

## Front panel

- **Status pages:** turn the knob to step through temperatures, return pump, gyres, ATO and roller, skimmer and outlet, and alarms.
- **Menu:** a push opens it; turn to move (clockwise goes down the list), push to select. The items are feed mode, temperature setpoint, return pump %, Gyres > (mode, gyre A %, gyre B %, ramp, hold, pause, overlap, low %), ATO max run, outlet, skimmer float (on/off), new roll, clear alarms and back.
- **Editing:** turn to change the value (clockwise = more, one step per click, so spin it for big changes). A push saves.
- **Timeout:** an idle menu returns to the status pages after 30 s.

## Behaviour

**Heaters**
This is the PickleHeat logic (see its RELAY_LOGIC.md). Only overheating stops the heat; running cold raises an alarm but never turns the heaters off.
- **One unit.** The two heaters are a redundant pair and switch together. The two probes are a redundant pair: control uses the colder one.
- **PI control.**
  - Proportional plus integral control, with no derivative term.
  - Kp is 40 %/°C, Ki is 0.02 %/(°C·s), and the control period is 60 s.
  - Once a period, the loop works out a duty from the colder probe. Both SSRs are on for that share of the period, from the start of the period.
- **Anti-windup.** The integral isn't accumulated while it would push a saturated output further. Its share is also clamped to −20…120 %.
- **Saved integral.** The integral is saved every 5 min, so a restart carries on where it left off. Use "Reset integral" after something changes the heat load, for example a long pump stop.
- **Kp auto-tune.** Each time the duty falls below 5 %, the loop watches the peak.
  - If the peak goes more than 0.05 °C over the setpoint + band/2, Kp drops 5 %.
  - If it stays under, Kp rises 5 %.
  - Kp is clamped to 1–200 and saved. Ki isn't auto-tuned.
- **Master relay.** It closes with any duty. It opens only after 5 min at 0 %, so it doesn't click every period. Opening it also cuts a welded SSR.
- **SSR stuck on → relay mode.**
  - **Detection:** the check watches the 5 min hold, while the SSRs are off and the master relay is still closed. It adds up how much the water rises between minute 2 and minute 5 of each hold. A hold with no rise, or 2 h with no hold, starts the count again.
  - **Trigger:** when the total reaches 0.1 °C, the "SSR stuck on" alarm latches.
  - **Relay mode:** the master relay then does on/off control: on below setpoint − band/2, off at setpoint + band/2. The PI loop and the good SSR carry on while it's closed.
  - **Unaffected:** a warm room can't trigger this, because nothing is counted while the master relay is open. The ceiling and runaway stops still apply.
  - **Ending it:** "Clear alarms" ends relay mode; if the SSR is still stuck, the check catches it again.
- **Power-up.** "1-probe start" is on by default. Heating waits for both probes, or for one probe once the 45 s probe timeout passes; both heaters then run on that probe. Turned off, heating waits for both probes.
- **Heater menu** ("Heater >"): setpoint, Kp, Ki, control period, Kp autotune, 1-probe start, Reset integral.
- **Probe offline.** A probe is offline after 45 s with no valid reading; one bad read is ignored. Both heaters carry on, controlled by the remaining probe. Alarm "Probe 1" / "Probe 2". Only losing both probes stops the heat.
- **Probes differ.** If the probes are 0.7 °C or more apart, the alarm shows but heating carries on.
- **Heat stopped.** The master relay and both SSRs go off when:
  - the hotter probe reaches 27.5 °C (instant);
  - the hotter probe stays above the setpoint + band/2 + 1 °C for 15 min (runaway);
  - both probes are offline.
- **Auto-reset.** Once the cause has gone, heat comes back after 5 min, then 10, then 15 for later stops, retried forever. Six hours without a stop resets the backoff to 5 min. "Clear alarms" resets it at once, but only when the cause has gone.
- **No heat rise.** If the duty stays over 80 % for 4 h without a 0.15 °C rise, this alarm shows. It is advisory: the heaters keep running.
- **Low temp.** If the colder probe stays 1 °C or more under the setpoint for 10 min, this alarm shows. It is a warning only, and it clears once the water is 0.2 °C above that limit.
- **Room heat needed.** This is a request to Home Assistant (through ReefNet) to heat the room when the heaters can't keep up. It isn't an alarm and doesn't show on the LCD.
  - **On:** for 15 min the water hasn't risen 0.05 °C in 10 min, while the heaters are either at 90 % duty or more, or 0.3 °C or more under the setpoint.
  - **Off:** the duty stays under 60 % for 30 min.
  - **Never on:** during a heat stop, or with no probes. A normal warm-up doesn't trigger it, because the water is rising.

**ATO (top-off)**
- A fill band between the two floats: the low float reading dry for 5 s starts a top-up, which runs until the max float trips. It then waits for the low float to go dry again.
- The board's Q6 also cuts the pump in hardware when the max float trips.
- A top-up longer than the ATO max run (menu, default 120 s, 10 s to 30 min) locks the ATO out: reservoir empty, float stuck or a leak. Set it comfortably above a normal min-to-max fill.
- Low float dry with the max float tripped can't happen with real water, so after 3 s it latches "ATO floats" and locks the ATO out: a stuck low float, or an unplugged or broken max float (which reads tripped).

**Roller**
- When the float has been high for 1 s, the roller advances 30 mm of fleece, measured on the encoder.
- Motor on but the encoder still for 1.5 s: stopped, "Jammed/no encodr" alarm.
- Float still high after 5 advances in a row: "Roll used up?" alarm.
- Fleece used is kept across restarts; under 1 m left raises "Roll low". "New roll" in the menu resets it.

**Skimmer overflow float** (J22, mounted at the level where the skimmer would overflow)
- High for 1 s: the skimmer is cut and a latched alarm is raised.
- It comes back on only once the level has been normal for the skimmer restart delay (2 minutes).
- Fail-safe: an open float (or a broken wire) counts as high.
- "Skimmer float" off in the menu ignores J22 entirely, so it can be used for something else (left unplugged with the float on, it would keep the skimmer off).

**Drives** (MCF8316D + INA226 per block)
- Each chip is found by scanning its mux channel.
- **Speed survives an ESP32 restart.** The speed is written into the chip over I2C (`ALGO_DEBUG1` override, rewritten every ~300 ms), so a reset, crash or update of the ESP32 leaves the pumps and gyres running at their last speed; the controller takes over again on its first tick and never zeroes them at boot. The SPEED pin carries the same speed as PWM: if the chip itself restarts (24 V dip) it drops the override and follows the pin, still at the same speed.
- **Reliability profile** (`mcf::kProfile` in `lib/reef_core/mcf8316_regs.cpp`), held in every chip's shadow registers and checked every 5 s:
  - lock faults (motor lock, current-limit lock, hardware lock) clear by themselves after 5 s, up to 7 tries;
  - overcurrent retries after 500 ms; supply under/over-voltage recovers when the supply is back in range;
  - anti-voltage surge on, so ramp-downs don't pump the 24 V rail up; 34 V overvoltage protection on;
  - standby (never sleep), external watchdog off: a hung ESP32 never stops a motor.
  - an I2C packet with a bad CRC is dropped and reported, not a latched stop (the chip's default); the firmware clears the report at once, with no alarm. EEPROM faults stay latched: better stopped than driving on corrupt motor settings;
  - buck at 3.3 V with AVDD fed from VM (TI only supports AVDD-from-buck with a 5 V buck), internal clock, external FG / nFAULT pull-ups (internal ones off), PWM input range 325 Hz-100 kHz for the 20 kHz speed signal.
  - The FG divider (`DRIVE_FG_DIV`) is held the same way.
- **Fault recovery.** A drive fault is a latched alarm with the chip's reason. If the chip's own retries don't fix it, the firmware clears it after 1 min, then 2, 5, 10 min, then every 15 min for as long as it lasts. Once it runs again the alarm stays, reading "Auto-cleared xN", until you clear it. Ten minutes healthy restarts the back-off.
- A fault shows the chip's own reason on the LCD (overcurrent, motor locked, no motor, ...).
- A drive that should run with its supply under 18 V gives one "No 24V" alarm instead of a fault per drive.
- **Dry run.** If the return pump's power stays below `pumpMinWatts` for 10 s (after 30 s running), the pump stops and the "Pump dry run" alarm latches. After 10 min the pump tries again, and keeps retrying every 10 min while it is still dry (about 40 s of running each time). The alarm stays latched until you clear it, so an overnight dry run still shows. "Clear alarms" restarts the pump at once. This check is off until the pump's normal power is known.
- "Clear alarms" also clears the chips' faults.

**Gyres** (`lib/reef_core/gyre.cpp`; new wave modes go there)
- Constant: each gyre at its own %.
- Alternate and Pulse run each gyre through a cycle: ramp up from the low % to its own % (ramp time), hold (hold time), ramp back down (ramp time), then wait at the low % (pause time) before repeating.
- Gyre B runs the same cycle behind A. Overlap sets how far behind, as a share of A's ramp + hold + ramp: 0 % starts B as A finishes, 50 % halfway through, 100 % together. Example: 10 s ramp, 10 s hold, 50 % overlap: B starts 15 s after A.
- Alternate and Pulse each keep their own overlap (defaults 50 % and 100 %); the menu's Overlap item edits the one for the mode in use.
- The low % (default 20 %) keeps the motors turning, so they don't go through start-up every cycle.
- All of it is under "Gyres >" in the menu.

**Feed mode**
- Stops the pumps, gyres, skimmer and ATO for 10 minutes.
- The skimmer then waits another 2 minutes before restarting.

**Alarms**
- No return flow for 15 s while the pump should be running.
- A drive fault, counted only on drives that should be running.
- Some alarms are latched and stay until "Clear alarms": ATO timeout, ATO float conflict, the roller, the skimmer cut and drive faults.
- The alarm page shows "1/2 name" on the top line and the reason underneath.
- The status LED blinks red while any alarm is active.

## ReefNet (hub and Home Assistant)

The controller is a ReefNet module, `PickleReef.Controller`, speaking `reefnet.v2`. The protocol is in `Projects/ReefNet/SPEC.md`.
- **Library:** the shared ReefNet library does the protocol and the Wi-Fi link.
- **Description:** `hublink.cpp` only describes the controller: subsystems, sensors, settings with their ranges, alarms and commands.
- **Link:** the controller joins the hub's Wi-Fi ("ReefNet") and opens a WebSocket to `ws://192.168.4.1/ws`.
  - It retries every 5 s, and drops the link after one missed heartbeat pong.
  - The link runs in its own task on core 0, so a slow or dropped connection never holds up heater timing.
  - With no hub, the controller runs exactly the same.
- **On connect:** the controller sends `hello` (what it has), `config` (every setting) and `status`, then an `alarm` frame for every active alarm.
- **While connected:**
  - `status` goes out every second, with values keyed by sensor key and the list of active alarms;
  - `config` goes out after any settings change, from the hub, the menu or Kp auto-tune;
  - an `alarm` frame goes out each time an alarm comes on or clears.
- **Commands:**
  - `hello`, `config` and `status` resend that frame;
  - `time` sets the clock (`sent_at` is left out until then);
  - `set` changes settings;
  - `clear_alarms`, `feed_start`, `feed_stop`, `reset_integral` and `new_roll` work as in the menu.
- **Settings from the hub:** `set` checks each value against its type and range and rounds it to the step. It also checks that the ceiling stays at least 0.5 °C above the setpoint. Then it saves and sends `config`.
  - **All or nothing:** one bad value and nothing changes; the `ack` says why.
  - **Ranges:** these match the menu's where the menu has the setting.

**Home Assistant.** Entities come from the keys in `hello`, not from list positions, so sensors can be added anywhere. Labels can change freely; keys never.
- **Room heating:** `heater.room_heat_needed` is the room-heat request, an on/off entity. Point an HA automation at it to switch the room heating.
- **Alarms:** each alarm is its own on/off "problem" entity, named after its code.
- **Hub support:** the hub needs v2 support before any of this shows up. Until then it only understands `reefnet.v1`.

| Subsystem | Sensors | Settings (`subsystem.key`) | Alarms |
|---|---|---|---|
| `heater` | probe1, probe2, control_temp, room_temp, duty, integral, room_heat_needed, master_relay, ssr1, ssr2, retry_s | setpoint, band, kp, ki, period_s, autotune, one_probe_start, over_temp, runaway_delta, runaway_min, low_temp_delta, low_temp_min, probe_tolerance, probe_timeout_s, stall_min | probe1_offline, probe2_offline, probes_differ, heat_stopped, ssr_stuck_on, low_temp, no_heat_rise |
| `return_pump` | speed, rpm, power, supply, flow, feed_left_s | speed, feed_minutes, min_watts | pump_dry_run, no_flow, pump_fault, drive_supply |
| `gyres` | a_speed, a_rpm, a_power, a_phase, b_speed, b_rpm, b_power, b_phase | mode, a_speed, b_speed, ramp_s, hold_s, pause_s, overlap, pulse_overlap, low | gyre_a_fault, gyre_b_fault |
| `ato` | running, low_float_wet, run_s | max_run_s, low_delay_s | ato_timeout, ato_float_conflict |
| `filter_roller` | fleece_left, advances, running | advance_mm, max_runs, counts_per_m, roll_length_m | roller, roll_low |
| `skimmer` | on, float_high, restart_in_s | float_enabled, restart_delay_s | skimmer_cut |
| `outlet` | on | on | |

**Simulator.** It stands in for the hub, and `c` takes the hub down and up. The self-test checks the frames, the commands and the `set` refusals. It writes one frame of each type to `reefnet-sample.jsonl`.

## Saved across restarts

Everything is kept in NVS (namespace `reef`) on the ESP32, one key per value.

- **Settings:** each setting has its own key, listed in `kSettingFields` in `lib/reef_core/settings.cpp`.
  - **Firmware updates:** an update keeps every value it still knows. A new setting starts at its default, and a key that's unknown or the wrong size is ignored.
  - **Changing a setting:** to change a setting's meaning or type, give it a new key. Never reuse an old one.
  - **Key rules:** keys must be 15 characters or fewer and must not repeat; this is checked at compile time.
- **When values are written:** only values that changed are written:
  - menu edits;
  - Kp auto-tune;
  - the PI integral, at most every 5 min;
  - fleece used, after each advance.

  A typical 6 h run in the simulator writes about 90 values.
- **Alarm state:**

  | Key | What it holds |
  |---|---|
  | `st.latched` | Latched alarms: ATO lockouts, roller, SSR stuck on (relay mode), no heat rise, skimmer cut, pump dry run |
  | `st.heatStop` | Heat stop latch |
  | `st.dryStop` | The pump's dry-run stop |
  | `st.resets` | The heat stop's auto-reset backoff count |

  - **Writes:** each key is written only when it changes.
  - **After a restart:** the restored alarms show "Before restart". The heat stop and dry-pump waits start again from power-up, so a reboot never shortens them.
  - **Alarm numbering:** latched alarms are stored as a bitmask by alarm number, so add new alarms at the end and never renumber.
- **Not saved:** feed mode, the skimmer start delay (it always restarts), ATO and roller timers, the gyre wave position and probe start-up qualification.
- **Upgrading:** the first boot after the old single-block format removes the old `settings` key, so everything starts from its defaults once.

## Drive console (bench setup)

Over the USB serial port (`pio device monitor`), type `help`. Drive letters: `p` return pump, `a` gyre A, `b` gyre B.

| Command | Does |
|---|---|
| `status` | Address, supply volts / amps / watts, state and fault reason for every drive |
| `rd <d> <reg>` / `wr <d> <reg> <val>` | Read / write a 32-bit register (hex) |
| `dump <d>` | The shadow registers 0x80-0xAE |
| `load <d>` / `save <d>` | EEPROM to shadow / shadow to EEPROM (motor stopped). `save` writes the reliability profile too |
| `profile` | Whether every drive holds the reliability profile, and the first register that doesn't |
| `maxspeed <d> <rpm> <pole pairs>` | Set MAX_SPEED |
| `mpet <d>` | Measure the motor (R, L, Ke, mechanics) into the shadow registers. The motor spins. |
| `params <d>` | The measured values |
| `clear`, `scan` | Clear every drive's faults; look for the chips again |

First run on each motor, one at a time, on the bench:
1. `status`: the chip is found and the supply reads about 24 V.
2. `maxspeed`: the motor's top speed and pole pairs.
3. `mpet`, then `status` until it reads "MPET done", then `params`.
4. Run it from the menu at low speed and check `status` for faults; then stop it and `save`, so the profile is in the chip's EEPROM from its own power-up too. `profile` should then read OK.
5. Put the pole pairs into `DRIVE_FG_DIV` in `src/pins.h` so the tach reads true rpm.

The current limits and start-up settings live in the same registers; TI's MCF8316D tuning guide covers them. Active braking (`ACTIVE_BRAKE_EN`) is left off: it needs its own Kp / Ki and current limit tuned first.

Before trusting a motor with the tank, on the bench:
1. 200 starts in water, at the gyres' low % and at full speed: no failed start.
2. Hold the impeller: the drive faults, retries and runs again once released.
3. Reset the ESP32 (RST) while it runs: the motor keeps running.
4. 24 h at full power with the lid on: chip temperature (thermocouple) and the 24 V peak on ramp-downs (scope; well under 35 V).
5. Unplug the motor while it runs, then refit it: a fault, then it recovers.

## To do on real hardware

- Set the float polarities in `src/pins.h` to match the floats fitted.
- Measure each motor (above) and set `DRIVE_FG_DIV`.
- Confirm the flow sensor's pulses per litre, the roller encoder's counts per metre (`rollerCountsPerMetre`) and the LCD backpack address (0x27 or 0x3F).
- Set `pumpMinWatts` once the return pump's normal power is known.
- Once the hub speaks v2: check that the controller joins and shows up in Home Assistant, then point the room-heating automation at `heater.room_heat_needed`.
- Not done yet: logging.
