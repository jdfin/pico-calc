# pico-calc power and charging: how it works

Written 2026-12-03 from power.kicad_sch as saved at 15:33. Datasheet references are to the BQ24075 datasheet (TI SLUS810N, Oct 2021).

## Parts and nets

| Ref | Part | Role |
|---|---|---|
| J2 | USB-C receptacle | 5 V input on **VUSB**. R10 and R11 (5.1 kΩ on CC1 and CC2) make it a USB sink. |
| J3 / J4 | JST-PH 2-pin | Battery on **BATT+**. Fit one or the other, not both: JLCPCB places J3 and J4 is hand-soldered if the packaging needs it. |
| U4 | BQ24075 | Li-ion charger with power-path management. IN = VUSB, BAT = BATT+, OUT = **VSYS**. |
| U5 | AP2112K-3.3 | LDO from VSYS to **+3V3**. Its EN pin is tied to VIN, so +3V3 exists whenever VSYS does. |
| SW4 | C&K JS202011 DPDT slide switch | The ON/OFF switch. |
| R16 | 1 MΩ, BATT+ to SYSOFF | Pulls SYSOFF high, which means "off". |
| Q4 + R15 | DMG1012T N-FET, 100 kΩ gate pull-down | Lets the firmware hold SYSOFF low (PWR_KEEP). |
| Q2, Q3, R12, R13, R14 | Battery-voltage sense switch and divider | Gives BATT2 = BATT+ / 2 on the ADC, only while PWR_KEEP is high. |

### MCU pins (U1, RP2350)

| Net | GPIO | Direction | Meaning |
|---|---|---|---|
| CHARGE | GPIO0 | in, internal pull-up | BQ24075 ~CHG (open drain). Low = charging. |
| PGOOD | GPIO1 | in, internal pull-up | BQ24075 ~PGOOD (open drain). Low = valid USB power present. |
| PWR_SW | GPIO26 | in, internal pull-up | SW4 position. Low = switch ON, high = switch OFF. |
| PWR_KEEP | GPIO28 | out | High turns Q4 on and holds SYSOFF low, which keeps the battery connected and charging enabled. Also turns on the battery-sense switch (Q2). |
| BATT2 | GPIO29 / ADC3 | analog | Battery voltage ÷ 2, valid only while PWR_KEEP is high. |

## BQ24075 configuration

| Pin | Connection | Result |
|---|---|---|
| EN1 (6) | VSYS (high once OUT is up) | EN1 = 1 and EN2 = 0 select **USB500** mode: input current limit 450–500 mA, with VIN-DPM at 4.5 V, so a weak USB port isn't dragged down. |
| EN2 (5) | GND | (see EN1) |
| ILIM (12) | R17 1.5 kΩ to GND | Not used in USB500 mode. It would set about 1.07 A in EN2=1/EN1=0 mode. **Keep it**: the datasheet says an open ILIM "disables all charging", and ILIM is checked for shorts at every power-up. |
| ISET (16) | R18 1.8 kΩ to GND | Fast charge ICHG = 890 / 1800 ≈ **494 mA** (443–542 mA). Precharge = 88 / 1800 ≈ 49 mA. Termination = 10 % of ICHG ≈ 49 mA. |
| TMR (14) | R22 68 kΩ to GND | Safety timers: precharge 68 × 48 s ≈ 54 min (41–68 min); fast charge 10 × 68 × 48 s ≈ **9.1 h** (6.8–11.3 h). Both timers run slower while DPPM, VIN-DPM or thermal regulation is reducing the charge current. |
| TS (1) | R19 10 kΩ to GND | Fixed "normal temperature". **There is no battery temperature protection**, so use a cell with its own protection circuit. |
| ~CE (4) | GND | Charger always enabled. SYSOFF does the switching instead. |
| SYSOFF (15) | R16 to BATT+, SW4 pin 5, Q4 drain | Power switch (see below). |
| ~PGOOD (7) | GPIO1 | Status. |
| ~CHG (9) | GPIO0 | Status. |

Other fixed BQ24075 behaviour:
- **Charge voltage** 4.20 V.
- **Recharge** starts when the battery drops below about 4.10 V.
- **OUT voltage:**
  - With USB present, OUT is regulated to 5.5 V, so in practice it sits just below VUSB.
  - On battery only, OUT ≈ VBAT − 50 mV.
- **Sharing the 500 mA (DPPM):** the system load always gets first claim on the input current, and the charger uses what's left.
  - If OUT sags to about 4.3 V, the charge current is reduced.
  - If the load needs more than USB can give, the battery tops it up ("supplement mode"), but only if the battery FET is on, which means SYSOFF must be low.

## What SYSOFF does (the key to the whole circuit)

| SYSOFF | Battery to OUT FET | Charging | USB to OUT |
|---|---|---|---|
| Low | on | enabled | on (if USB present) |
| High | **off** | **disabled** | **still on** (if USB present) |

With SYSOFF high and no USB, OUT is dead and the battery draws only the BQ24075 shutdown current (IBAT(PDWN) 4.3 µA typ, 6.5 µA max). That means the off-state drain is about 5 µA, which is decades for a 2000 mAh cell, so the cell's self-discharge dominates.

**SYSOFF goes low in two ways, which act as a wired OR:**
1. **SW4 in the ON position.** Pin 5 connects to pin 4 (GND), so SYSOFF is pulled low. The other pole connects pin 2 to pin 3 (GND), so PWR_SW reads low.
2. **The firmware drives PWR_KEEP high**, which turns Q4 on and pulls SYSOFF low.

In the OFF position, SW4 pins 5 and 2 go to the unconnected pins 6 and 1. SYSOFF is pulled high by R16, and PWR_SW floats, so it reads high through the GPIO pull-up.

**R15 is essential.** Whenever the MCU is unpowered, in reset, or hung and reset by the watchdog, GPIO28 is high-impedance or weakly pulled down. R15 makes sure Q4 is off, so the switch has the final say.

## Operating cases

### 1. Switch OFF, no USB
Everything is off. The battery draws about 5 µA.

### 2. Switch ON, no USB (normal calculator use)
1. SYSOFF is low, so the battery connects to OUT, VSYS rises to about VBAT, U5 makes +3V3, and the RP2350 boots.
2. The firmware reads PWR_SW = low, so it runs the calculator.
3. Flipping the switch OFF pulls SYSOFF high, and power dies instantly unless the firmware is holding PWR_KEEP. See the "graceful shutdown" option below.

### 3. Switch ON, USB plugged in
- The system runs from USB through the input FET, and the battery charges with whatever is left of the 500 mA.
- PGOOD = low.
- CHARGE = low until the charge terminates, then high-Z (reads high).

### 4. Switch OFF, USB plugged in (charge-only mode)
1. USB powers OUT even though SYSOFF is high, so +3V3 comes up and the RP2350 boots.
2. The firmware reads PWR_SW = high, which means "the user wants it off". It shows charge status instead of running the calculator.
3. The firmware drives **PWR_KEEP high**. Q4 pulls SYSOFF low, which connects the battery and **enables charging**.
   - Until this step the battery is isolated and not charging.
   - CHARGE reads high while SYSOFF is high, so read CHARGE only after asserting PWR_KEEP.
4. The firmware watches the inputs:
   - **PGOOD goes high (USB unplugged):** the battery now holds OUT up through the BQ24075's battery FET, which is on because Q4 is holding SYSOFF low. Release PWR_KEEP. SYSOFF goes high and everything shuts off.
   - **PWR_SW goes low (user switched ON):** go to calculator mode. PWR_KEEP can be released, because the switch now holds SYSOFF low.
5. If the firmware hangs, the watchdog reset releases GPIO28, and R15 turns Q4 off.
   - With USB still present, the MCU simply reboots and goes back to step 2.
   - Without USB, power shuts off.

### 5. Switch flipped ON to OFF while USB is plugged in
SYSOFF goes high, but USB keeps OUT powered, so **the calculator keeps running** and the battery stops charging. The firmware should therefore also watch PWR_SW while running. When PWR_SW goes high, it switches to charge-only mode (case 4, step 3 onward).

### Optional: graceful shutdown (firmware choice, no hardware change)
1. While running in calculator mode, keep PWR_KEEP high.
2. When PWR_SW goes high, save state, then release PWR_KEEP. SYSOFF goes high and power dies.

The cost: if the firmware hangs while holding PWR_KEEP, the switch can't turn the unit off. The watchdog is the only rescue, so always enable the watchdog when using this.

## Status signals

**~PGOOD (GPIO1):** low when VBAT + about 80 mV < VUSB < 6.6 V (over-voltage). High-Z otherwise.

**~CHG (GPIO0):**

| State | CHG |
|---|---|
| First charge cycle after USB plug-in (or after leaving over-voltage) | Low |
| Charge done, charging disabled (SYSOFF high), or no USB | High-Z |
| Automatic recharge ("refresh") while left plugged in | High-Z: refresh charges are **not** shown |
| Safety timer fault (precharge or 9 h fast-charge timer expired) | **Flashes at about 2 Hz** |

Notes on reading CHG:
- **Timer fault:** firmware can detect it by seeing CHARGE toggle. It clears when USB is unplugged and replugged. ~CE can't be toggled because it's tied to GND.
- **"Fully charged"** = PGOOD low and CHARGE high, with PWR_KEEP asserted (or the switch ON).

## Battery voltage (BATT2 / ADC3)

1. When PWR_KEEP is high, Q2 turns on and pulls Q3's gate low (otherwise R12 holds it at BATT+).
2. Q3 then connects BATT+ to the 100 k / 100 k divider, so **BATT2 = VBAT / 2**.
3. With PWR_KEEP low, BATT2 reads about 0 V.

Current drain:
- With PWR_KEEP low (including power off), Q3 is off, so the divider draws nothing.
- While PWR_KEEP is high, the sense circuit draws about 30 µA (21 µA divider + 9 µA in R12).

**Why Q2's gate is on PWR_KEEP and not +3V3 (changed 2026-12-17).** On rev-1 boards, Q2's gate was tied to +3V3, and the circuit could latch on after power-off:
1. Q3 conducts through R13 into BATT2.
2. GPIO29's ESD diode feeds that current into the unpowered +3V3 rail, holding it at about 1.0 V.
3. 1.0 V is enough to keep Q2 (Vgs(th) 0.5–1.0 V) on, so Q2 keeps holding Q3 on.

The battery drained at 50–80 µA instead of 1.5 µA. R15 holds PWR_KEEP low whenever the MCU is unpowered, so the loop can't form. Rework on rev-1: cut Q2's gate trace from +3V3 and run a jumper to PWR_KEEP.

Reading the battery:
- After driving PWR_KEEP high, C6 (100 nF) charges through R13‖R14 (50 kΩ, τ = 5 ms). Wait about 40 ms before trusting a 12-bit reading.
- In normal battery use, PWR_KEEP is held high (see "graceful shutdown"), so readings are always available.
- In charge-only mode (case 4), PWR_KEEP is already high once charging is enabled.
- If firmware does *not* use graceful shutdown, it must pulse PWR_KEEP for each reading. That briefly holds power on even if the switch is OFF.

Reading tips:
- While charging, the reading is raised by the charge current and sits near 4.2 V during the constant-voltage phase. Judge state of charge from readings taken with no USB connected.
- U5 drops out as the battery runs low. +3V3 starts to sag below roughly 3.4–3.5 V on the battery. A firmware low-battery warning or shutdown around 3.5 V is sensible. The cell's own protection circuit cuts off much lower.

## Notes and gotchas

- **EN1 is tied to VSYS rather than a fixed rail.** At a cold USB plug-in with the battery isolated, OUT starts at 0 V, so EN1 reads low and the chip starts in USB100 mode (100 mA). Once OUT passes about 1.4 V, EN1 goes high and the limit becomes 500 mA. This is harmless: just a brief 100 mA start-up.
- **Charge time.** 2000 mAh at about 494 mA is roughly 4 h at constant current plus about 1 h at constant voltage, about 5 h total. That is inside the 6.8 h minimum timer. If the calculator is running heavily during the charge, DPPM reduces the charge current, but the timer slows down in proportion.
- **ILIM.** Keep R17 even though USB500 mode doesn't use it (see the table above).
- **No battery temperature protection.** TS is a fixed 10 kΩ.
- **R16 drain while ON.** With the switch ON, R16 sinks 4.2 V / 1 MΩ ≈ 4 µA into the switch. This is negligible.
