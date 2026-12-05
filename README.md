# Prepaid Energy Meter with Cut-off (PIC18F4620)

A microcontroller-based **prepaid energy meter**. It measures the load current, integrates it into energy (mWh), compares the result with a user-defined limit, and **cuts the load through a relay** (with a buzzer alarm) once the limit is reached.

- **MCU:** PIC18F4620
- **Clock:** 4 MHz crystal (XT)
- **Compiler:** MPLAB XC8
- **Author:** Yamen

---

## Features

- Current measurement on an analog input (256-sample averaging, zero calibration)
- Energy accumulation in mWh with a 1 ms Timer1 time base
- Adjustable energy limit through the serial port (`L###`)
- Automatic relay cut-off and 3-beep alarm when the limit is reached
- 16x2 LCD showing available energy, used energy, current, and relay state
- Two operating modes, switched with a push button
- Serial commands for zero calibration and reset

---

## Hardware

| Function | Pin | Notes |
|---|---|---|
| Relay | RC0 | Active high = load connected |
| Buzzer | RC1 | Active high |
| Mode button | RB0 | Active low, internal pull-up enabled |
| Voltage input (Mode 1) | RA0 / AN0 | Potentiometer, 0-5 V |
| Temperature input (Mode 1) | RA1 / AN1 | Assumed 10 mV/°C sensor (e.g. LM35) |
| Current sensor | RA2 / AN2 | Sensor output, centered at about VDD/2 |
| Serial TX / RX | RC6 / RC7 | EUSART, settings in `my_ser.c` |
| LCD 16x2 | see `lcd_x8.h` | Wiring defined in the LCD library |

Recommended extras: flyback diode across the relay coil, 100 nF + 100 uF decoupling on VDD, and an RC filter (1 k + 100 nF) at the current sensor output.

---

## Project Files

| File | Description |
|---|---|
| `BP.c` | Main application: configuration bits, Timer1, ISR, both modes, `main()` |
| `lcd_x8.h` | LCD library |
| `my_adc.h` / `my_adc.c` | ADC helper functions (10-bit, right justified) |
| `my_ser.h` / `my_ser.c` | Serial port helper functions |

---

## Operating Modes

Press the button on **RB0** to switch between the two modes. Every switch clears the LCD and triggers a zero calibration.

### Mode 1: Test / Monitor

- **Line 1:** voltage on AN0 and temperature on AN1, e.g. `V=2.34V  T=25.3C`
- **Line 2:** text received over serial
- Serial commands:
  - `$` clears line 2 and starts a new text
  - `B` toggles the buzzer

### Mode 2: Energy Meter

- **Line 1:** `Av:xxxmWh I:xxxmA` (available energy and current)
- **Line 2:** `U:xxxmWh OK` or `U:xxxmWh CUT` (used energy and relay state)
- Measurement runs every 200 ms.
- When used energy reaches the limit:
  1. The relay turns off (load disconnected)
  2. The buzzer sounds 3 beeps
  3. The state changes to `CUT` until reset

---

## Serial Commands (Mode 2)

Commands are case-insensitive.

| Command | Action |
|---|---|
| `Z` | Perform zero calibration (**disconnect the load first**) |
| `R` | Reset used energy, reconnect the relay, stop the buzzer |
| `L###` | Set a new limit in mWh using exactly 3 digits, e.g. `L005` = 5 mWh, `L120` = 120 mWh |

Setting a new limit also resets the used energy and reconnects the relay. `L000` is ignored. The default limit is **60 mWh**.

---

## How It Works

### Time base

Timer1 runs from the internal clock with a 1:1 prescaler and generates an interrupt every 1 ms:

```
n     = (time x Fosc) / (4 x prescaler) = (0.001 x 4,000,000) / 4 = 1000
start = 65536 - 1000 = 64536 = 0xFC18
```

The ISR reloads the start value and increments `sys_ms`.

### Current measurement

1. 256 ADC samples are summed (`read256()`); the maximum possible sum is `1023 x 256 = 261888`.
2. The sum is compared with the calibrated zero value (taken as the average of 4 sums while no load is connected).
3. The difference is converted to millivolts, then to milliamps:

```
current_mA = diff_mV x 1000 / (60 x turns)       (turns = 20)
```

Differences below a small threshold (`diff < 62`) are treated as zero to reject noise. The factor `60 mV per turn-amp` depends on the sensor; adjust it for your hardware.

### Energy calculation

```
energy_acc += current_mA x V_load(mV) x dt_ms        (unit: uW x ms)
1 mWh = 3,600,000,000 of these units
```

Each time `energy_acc` reaches that value, `used_mwh` is incremented. The load voltage is assumed constant at `vl = 5000 mV`.

---

## Build and Run

1. Open the project in **MPLAB X IDE** with the **XC8** compiler and device **PIC18F4620**.
2. Add `BP.c`, `my_adc.c`, `my_ser.c`, and the LCD library to the project.
3. Build and program the chip.
4. Open a serial terminal at the baud rate configured in `my_ser.c` (8 data bits, no parity, 1 stop bit).
5. Start in Mode 1 to verify the LCD, ADC inputs, and serial link, then press the button to enter Mode 2.

---

## Calibration

1. Disconnect the load.
2. Press `Z` in Mode 2 (or switch modes with the button).
3. Wait for calibration to finish (about 1024 ADC samples).
4. Connect the load and check the displayed current against a reference meter.
5. If needed, adjust `turns`, the `60` sensitivity factor, and `vl` in `part2_run()` to match your sensor and supply.

---

## Known Limitations

- Calibration is wrong if the load is connected while it runs, because the load current is taken as zero.
- Energy and limit are stored in RAM only and are lost on power loss (EEPROM storage is a possible improvement).
- The buzzer alarm uses `delay_ms()`, which blocks the program for about 1.5 seconds.
- ADC readings are relative to VDD, so supply fluctuations (for example when the relay switches) appear as current noise.
- The measurement assumes a fixed load voltage rather than measuring it.
- Serial reception is polled, so bytes may be missed during long blocking operations.

---

## Possible Improvements

- Store `used_mwh` and `limit_mwh` in internal EEPROM
- Non-blocking buzzer pattern using `sys_ms`
- Serial reception through interrupts with a ring buffer
- Watchdog timer enabled for fail-safe operation
- True RMS measurement for AC loads
- Pre-cut warning when the remaining energy is low

---

## License

Add your preferred license here (for example MIT).
