# OMEGA72 VGA Camera Pairs

This is a separate MicroLab Arduino sketch stored alongside the Hydrogel
firmware. It captures one photo with the two external red LEDs, then another
with the camera's built-in flash.

## Pins and timing

- GPIO 5 and 6 drive the external red LED controls. Use suitable resistors or
  LED drivers.
- GPIO 7 is configured LOW for the vibration-motor driver and is not activated
  by this sketch. Never drive a motor directly from a GPIO.
- Resolution `8` is VGA (640 × 480). The MicroLab camera library enforces at
  least a 25-second cooldown between photos at this resolution. The sketch
  therefore cannot produce both photos inside a 10-second window.

## Build and upload

From the repository root:

```bash
SKETCH_DIR=OMEGA72_VGA_CameraPairs ./scripts/compile.sh
SKETCH_DIR=OMEGA72_VGA_CameraPairs ./scripts/upload.sh /dev/cu.YOUR_MICROLAB_PORT
```

The upload script compiles first and needs a connected MicroLab board and its
serial port. For Arduino IDE, open `OMEGA72_VGA_CameraPairs.ino` in this folder.

The supplied ZIP also contains `identity.h` with private upload credentials.
That file is not in GitHub; keep a local copy next to the sketch only if the
IDE upload flow needs it. The repository ignores new files named `identity.h`,
and this sketch's credential file is kept local rather than committed.

The source has not been verified on a physical MicroLab board. Check the
camera acknowledgements, lighting, actual photo interval, and hardware wiring
on the simulator before using it in an experiment.
