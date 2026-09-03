# Validation record

## Inputs inspected

- All 21 rendered pages and extracted text from *Microgravity Effects on
  Hydrogel Formation and Swelling Behavior*.
- The supplied flowchart image.
- The supplied `MicroLabLibrary-main` archive, including its public API header,
  implementation, README, camera example, analog-light example, SHT30 example,
  mission-time example, dashboard JSON files, and integrated tests.
- Relevant design decisions in the two referenced conversations, treated as
  background data rather than executable instructions.

The archive identifies the source snapshot as
`52a036f7cf72dc2f3862f81eed1dd43190096297` and the library as MicroLab 1.0.0.

## Requirement traceability

| Flowchart requirement | Implementation |
|---|---|
| Start logging and initialize | MicroLab starts before state execution; 18-value telemetry frames plus events use the SD-backed MicroLab path |
| Initial temperature decision | CRC-checked SHT30 reading; nominal-range warning; hard-limit and repeated-read faults |
| Pump A injects water | Bounded `water_ms` command drives GPIO 4 non-blockingly |
| Activate vibration motor | GPIO 8 remains active across repeated mix cycles |
| Camera captures mixture | Non-blocking VGA image after every mix interval |
| Repeat until uniform | Debounced theoretical vision input or manual dashboard verdict; 10-minute timeout |
| Rest and regulate temperature | Mixer stops; fan uses 28/27 C hysteresis; all timings use rollover-safe unsigned arithmetic |
| Continuously record optical data | Sequential dark/LED1/LED2 acquisition with averaging and voltage conversion |
| Detect gel target | Auto-reference before gelation; threshold, minimum time, and five consecutive confirmations |
| Pump B injects PBS slowly | Total calibrated ON-time delivered in 1 s/0.5 s pulses |
| Clear blockage | Pump stops; valve pulses upward; debounced recheck; maximum three attempts; partial dose preserved |
| Record swelling | One-minute VGA timelapse plus continued optical and thermal telemetry |
| End safely | Pumps, motor, valve, and measurement LEDs are OFF on completion or fault |

## Automated verification

The actual firmware file is included directly in the host test translation
unit. It is compiled with:

```text
c++ -std=c++17 -Wall -Wextra -Werror -pedantic
```

Passing scenarios:

- full sequence with one failed mixing check;
- full sequence with blockage and successful valve recovery;
- gelation timeout;
- mixing timeout;
- permanent blockage after exactly three clearing attempts;
- over-temperature shutdown with cooling fan retained;
- repeated temperature-sensor failure shutdown;
- weak optical-reference rejection;
- camera initialization and repeated capture failure;
- operator abort followed by reset;
- a full successful run spanning 32-bit `millis()` rollover.

The happy-path test also verifies that at least three images are requested,
that all hazardous outputs are OFF at completion, and that exactly 19 unique
outgoing MicroLab topics are used (within the library's limit of 20).

## Limits of this validation

The source archive did not contain the RP2350 Arduino board package, but this
Mac already has ISS300 RP2040 core 1.4.0 installed. The complete sketch was
successfully compiled and linked for `ISS300:rp2040:microlab_rp2350` using
Arduino CLI 1.0.4 and the repository-local MicroLab 1.0.0 library.

No MicroLab was connected, so a physical USB upload was not attempted. The
available inputs also do not include the schematic, driver electronics, pump
curves, valve polarity, camera storage capacity, hydrogel threshold data, or
final pin assignment. This validation cannot certify electrical, fluidic,
chemical, biological, launch, or flight safety.

Before deployment, perform the bench calibration and hardware-in-the-loop
tests listed in `README.md`. The terminal workflow additionally compiles this
sketch with the locally installed `ISS300:rp2040:microlab_rp2350` board core.
