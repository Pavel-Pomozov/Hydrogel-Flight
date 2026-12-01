# Hydrogel Flight Software

This folder contains the complete experiment sketch, its configuration,
dashboard controls, the supplied MicroLab library, and a host-side verification
suite. It implements the five-phase process in the project flowchart:

1. initialize the board, camera, SD-backed telemetry path, and temperature check;
2. inject water, vibrate, photograph, and repeat until mixing is reported uniform;
3. establish an optical reference, rest the mixture, regulate temperature, and
   detect the calibrated gelation threshold;
4. verify the PBS inlet, try the upward clearing valve when blocked, and inject
   dyed PBS in low-turbulence pulses; and
5. record swelling photographs, optical readings, and thermal telemetry.

The firmware is complete, but the pin numbers and calibration constants are
theoretical. Pump ON-time, fluid volume, sensor polarity, optical threshold,
temperature limits, and every pin must be checked on the assembled system
before any flight or unattended run.

This repository is arranged like `~/S3-Flight`: the editable Arduino sketch is
in one named sketch directory, required libraries live under `libraries/`, and
everything can be compiled or uploaded from Terminal.

## Terminal quick start on this Mac

```bash
cd ~/Hydrogel-Flight

# Verify Arduino CLI and the installed MicroLab board core.
./scripts/doctor.sh

# Compile without connecting a board.
./scripts/compile.sh

# Show connected Arduino/MicroLab ports.
./scripts/list-ports.sh

# Compile and upload. The port argument can be omitted when exactly one
# MicroLab-compatible USB serial port is connected.
./scripts/upload.sh /dev/cu.YOUR_MICROLAB_PORT
```

Equivalent short commands are available through `make`:

```bash
make doctor
make test
make compile
make ports
make upload PORT=/dev/cu.YOUR_MICROLAB_PORT
```

The scripts automatically use Arduino CLI from Arduino IDE and target the
installed `ISS300:rp2040:microlab_rp2350` board definition.

## OMEGA72 VGA camera-pairs sketch

The separate `OMEGA72_VGA_CameraPairs/` folder holds the camera-pairs sketch
from the supplied ZIP. It uses the MicroLab library already included here and
does not replace the Hydrogel experiment sketch. It requests a red-LED photo
and then a camera-flash photo. At VGA resolution (setting `8`), the camera API
requires at least 25 seconds between photos, so a pair takes roughly 50 seconds
or longer.

Compile or upload this sketch from Terminal by selecting its folder with
`SKETCH_DIR`:

```bash
cd ~/Hydrogel-Flight
SKETCH_DIR=OMEGA72_VGA_CameraPairs ./scripts/compile.sh
SKETCH_DIR=OMEGA72_VGA_CameraPairs ./scripts/upload.sh /dev/cu.YOUR_MICROLAB_PORT
```

For Arduino IDE, open
`OMEGA72_VGA_CameraPairs/OMEGA72_VGA_CameraPairs.ino`. The ZIP's `identity.h`
contains private upload credentials; it is kept locally and ignored by Git.
If the IDE upload flow requires that file, keep the supplied `identity.h` next
to the sketch on your Mac. Never force-add it to GitHub. The source has not
been checked on a physical MicroLab board, so confirm the camera lighting,
photo sequence, and board behavior on the actual simulator before relying on
it.

## Project contents

```text
Hydrogel-Flight/
├── Hydrogel_Flight/
│   ├── ExperimentConfig.h
│   ├── Hydrogel_Flight.ino
│   ├── HydrogelExperiment.json
│   ├── dashboard_topics.md
│   └── identity.h.template
├── OMEGA72_VGA_CameraPairs/
│   ├── OMEGA72_VGA_CameraPairs.ino
│   └── README.md
├── libraries/
│   └── MicroLab/                 supplied MicroLab Arduino library
├── scripts/
│   ├── compile.sh
│   ├── doctor.sh
│   ├── list-ports.sh
│   ├── monitor.sh
│   ├── test.sh
│   └── upload.sh
├── tests/
│   ├── mocks/
│   ├── mock_runtime.cpp
│   ├── run_tests.sh
│   └── test_firmware.cpp
└── VALIDATION.md
```

## Assumed pin map

| Function | GPIO | Electrical expectation |
|---|---:|---|
| I2C `Wire1` SDA | 2 | SHT30 SDA with correct pull-ups |
| I2C `Wire1` SCL | 3 | SHT30 SCL with correct pull-ups |
| Pump A - water | 4 | Active-high external driver input |
| Pump B - dyed PBS | 5 | Active-high external driver input |
| 850 nm optical LED 1 | 6 | Active-high LED-driver input |
| 850 nm optical LED 2 | 7 | Active-high LED-driver input |
| Vibration motor | 8 | Active-high external driver input |
| Cooling fan | 9 | Active-high external driver input |
| Upward clearing valve | 10 | Active-high external driver input |
| Inlet-clear result | 11 | Active-high 3.3 V digital input |
| Mixing-uniform result | 12 | Active-high 3.3 V digital input |
| OPT101 analog output | 28 | 0-3.3 V ADC input |

GPIO 20 and 21 are deliberately unused because the MicroLab library reserves
them for its 500 kbaud coprocessor UART.

Never connect a pump, motor, solenoid valve, fan, or high-current LED directly
to a GPIO. Each output pin must control a correctly sized MOSFET/driver stage.
Use flyback protection on inductive loads, share the required signal ground,
and keep all MCU inputs within the board's 3.3 V limits. Confirm the actual
flight hardware rules with the MicroLab provider.

## Assumed sensors and signals

- Temperature is read from an SHT30 at I2C address `0x44`. The code verifies
  both SHT30 CRC bytes and faults after three consecutive failed transactions.
- Optical clarity uses two 850 nm LEDs aimed through different, symmetric paths
  at one analog OPT101-style photodiode/amplifier. The LEDs are never on at the
  same time. Each cycle records dark, LED 1, and LED 2 voltage.
- `PIN_INLET_CLEAR` is a theoretical digital result from the selected blockage
  detector or limit logic. The firmware debounces it.
- `PIN_VISION_UNIFORM` is a theoretical digital verdict from an external vision
  processor. The MicroLab camera API can save images but cannot give image
  pixels to the RP2350, so this firmware cannot honestly compute uniformity
  from those images. The `mix_uniform_cmd` dashboard control is a manual
  alternative and works even when the pin is enabled.

## Optical calculation

Immediately after mixing, the firmware averages eight reference cycles. For
each beam it subtracts the dark reading:

```text
signal = LED-on counts - dark counts
transmission = current signal / pre-gel reference signal
turbidity percent = 100 * (1 - mean transmission)
```

This is a relative transmission/attenuation measurement, not a calibrated NTU
nephelometer. The default 35 percent gel threshold is only a bench placeholder.
Determine the threshold from repeated Earth controls using the final chamber,
optics, hydrogel recipe, and temperature profile. Five consecutive readings
must pass the threshold, and the first minute of gelation is ignored.

## Safe startup and operation

`AUTO_START_ON_BOOT` is `false`. On power-up the sketch configures every
actuator OFF, starts the MicroLab connection and camera, checks temperature,
and waits in `waiting_for_start`. Import `HydrogelExperiment.json` as a control
view and send `start = 1` only after the fluid system is ready.

The important controls are:

| Topic | Default | Allowed range |
|---|---:|---:|
| `water_ms` | 3000 ms | 100-30000 ms |
| `pbs_ms` | 5000 ms | 100-60000 ms |
| `mix_cycle_ms` | 30000 ms | 30000-300000 ms |
| `gel_target_pct` | 35% | 1-95% |
| `gel_max_min` | 60 min | 1-720 min |
| `capture_min` | 180 min | 1-2880 min |

The firmware clamps dashboard values to those limits. `abort = 1` immediately
turns off both pumps, the mixer, valve, and optical LEDs. `reset = 1` returns to
the initial temperature check. To repeat a one-shot dashboard action, return
its widget to 0 before selecting 1 again.

During normal operation, PBS is applied as 1 second ON / 0.5 second OFF pulses.
If the inlet becomes blocked, the pump stops, the clearing valve opens for 1.5
seconds, and the inlet is rechecked. Three failed clearing attempts cause a
latched fault. The amount already delivered is preserved across a successful
recovery.

Telemetry is sent through `MicroLab.write()`. The MicroLab coprocessor adds
mission and absolute timestamps and writes the data to its normal SD-backed
path. Camera methods save images through that same platform. The main MCU does
not directly open SD-card files. See `Hydrogel_Flight/dashboard_topics.md`
for all 19 outgoing topics.

## Fault codes

| Code | Meaning | Automatic output response |
|---:|---|---|
| 0 | No fault | Normal control |
| 1 | Duplicate pin or reserved GPIO 20/21 used | Hazardous outputs OFF |
| 2 | Dashboard topic link failed | Hazardous outputs OFF |
| 3 | Three consecutive SHT30 failures | Hazardous outputs and fan OFF |
| 4 | Temperature at or above 40 C | Hazardous outputs OFF; fan ON |
| 5 | Required camera setup failed | Hazardous outputs OFF |
| 6 | Repeated camera failure or response timeout | Hazardous outputs OFF |
| 7 | Mixing exceeded 10 minutes | Hazardous outputs OFF |
| 8 | Either optical reference beam was too weak | Hazardous outputs OFF |
| 9 | Gel threshold not reached by `gel_max_min` | Hazardous outputs OFF |
| 10 | Inlet remained blocked after three attempts | Hazardous outputs OFF |
| 11 | Operator abort | Hazardous outputs OFF |

A fault remains latched until `reset = 1` or a power cycle.

## Edit, compile, and upload

The main editable firmware is:

```text
~/Hydrogel-Flight/Hydrogel_Flight/Hydrogel_Flight.ino
```

Hardware assumptions and timing/calibration values are in:

```text
~/Hydrogel-Flight/Hydrogel_Flight/ExperimentConfig.h
```

Open the repository in a terminal editor with `nano`, or in VS Code if the
`code` command is installed:

```bash
cd ~/Hydrogel-Flight
nano Hydrogel_Flight/Hydrogel_Flight.ino
# or: code .
```

`./scripts/compile.sh` creates ignored build artifacts under `build/`.
`./scripts/upload.sh` compiles the current source first and uploads only if that
compilation succeeds. With more than one serial device connected, provide the
port printed by `./scripts/list-ports.sh` as the first argument.

If the MicroLab upload workflow requires identity credentials, copy
`Hydrogel_Flight/identity.h.template` to `Hydrogel_Flight/identity.h` and
replace both placeholders. `identity.h` is excluded from Git so credentials
are not accidentally committed.

The sketch calls `MicroLab.beginDebugSerial(115200)`, which sends debug text to
the board's Serial1 pins. Viewing that stream may require a separate 3.3 V
USB-to-UART adapter; the USB upload port is not necessarily the debug port.

## Git and GitHub workflow

This local folder is connected to
`https://github.com/Pavel-Pomozov/Hydrogel-Flight.git` on the `main` branch.
After editing a sketch, review the changes and push only the source and
documentation files you intend to share. Do not stage `identity.h`.

```bash
cd ~/Hydrogel-Flight
git status
git diff
git add OMEGA72_VGA_CameraPairs/OMEGA72_VGA_CameraPairs.ino OMEGA72_VGA_CameraPairs/README.md .gitignore scripts/common.sh scripts/compile.sh scripts/upload.sh README.md
git commit -m "Add OMEGA72 camera-pairs sketch"
git push
```

## Required bench calibration

Before changing `AUTO_START_ON_BOOT` or running unattended:

1. Verify every GPIO and active level with loads disconnected.
2. Test the driver stages with dummy loads, including flyback behavior.
3. Measure water and PBS volume versus pump ON-time across voltage,
   temperature, tubing, and reservoir head.
4. Confirm inlet-sensor polarity and prove all three clearing attempts safely.
5. Align each 850 nm beam, confirm the OPT101 output never exceeds 3.3 V, and
   measure dark noise and clear-signal margin.
6. Establish the gel threshold and required confirmation count from repeated
   controls; optical attenuation alone is not proof of mechanical gelation.
7. Verify camera storage capacity and the VGA capture cadence for the full run.
8. Validate temperature thresholds against the hydrogel chemistry and chamber;
   the provided 28/27 C fan hysteresis and 40 C hard limit are assumptions.
9. Perform leak, bubble, maximum-runtime, power-loss, and reboot tests in the
   final sealed geometry.

## Host verification

The included tests compile the real `.ino` file against deterministic Arduino,
SHT30, camera, GPIO, and MicroLab mocks:

```bash
cd ~/Hydrogel-Flight
./scripts/test.sh
```

They exercise the full successful sequence, successful blockage recovery,
permanent blockage, gelation timeout, mixing timeout, over-temperature, and
temperature-sensor failure. The sketch also compiles successfully with the
installed ISS300 RP2350 board core and repository-local MicroLab library. These
checks do not replace hardware-in-the-loop testing.
