# OMEGA72 VGA Camera Pairs

This sketch is included in the Hydrogel-Flight repository as a separate
MicroLab camera experiment. It is the code from the supplied
`OMEGA72_VGA_CameraPairs.zip`.

Open `OMEGA72_VGA_CameraPairs.ino` in Arduino IDE. The adjacent `identity.h`
file is a safe placeholder, so the IDE can show it as the second tab. Replace
its placeholders only with credentials assigned to your own MicroLab/QUEST
setup. The private local file `identity.local.h` is ignored by Git and must
never be committed.

At VGA resolution 8 (640×480), the MicroLab camera API requires at least 25
seconds between photographs. The red-LED photo and camera-flash photo therefore
take roughly 50 seconds or longer as a pair.

GPIO 5 and 6 control the external LEDs through appropriate resistors or
drivers. GPIO 7 is held LOW for the vibration-motor driver. Never connect a
motor directly to an MCU GPIO.

Compile from the Hydrogel-Flight repository root with:

```bash
SKETCH_DIR=OMEGA72_VGA_CameraPairs ./scripts/compile.sh
```

The source compiles against the included MicroLab library; camera acknowledgments,
exposure, lighting, and wiring still need confirmation on the intended
simulator.
