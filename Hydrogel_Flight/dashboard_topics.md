# Dashboard topics

The supplied `HydrogelExperiment.json` creates the control widgets. Telemetry
topic IDs are assigned by the MicroLab dashboard after the device first sends
data, so telemetry graphs must be connected to the topic names below in the
dashboard UI.

| Topic | Type | Meaning |
|---|---|---|
| `phase` | number | Flowchart phase 1-5; 0 means fault |
| `step` | number | Flowchart step 2-14; 0 means fault |
| `state` | text/state | Exact firmware state |
| `fault_code` | number/state | Fault code from the table in `README.md` |
| `temperature_c` | number | SHT30 temperature in degrees Celsius |
| `humidity_pct` | number | SHT30 relative humidity percent |
| `fan_on` | state | Cooling fan command |
| `optical_dark_v` | number | Detector voltage with both measurement LEDs off |
| `optical_led1_v` | number | Detector voltage with LED 1 on |
| `optical_led2_v` | number | Detector voltage with LED 2 on |
| `turbidity_pct` | number | Relative attenuation from the pre-gel reference |
| `pump_a_on` | state | Water-pump command |
| `pump_b_on` | state | PBS-pump command |
| `mixer_on` | state | Vibration-motor command |
| `valve_on` | state | Blockage-clearing valve command |
| `inlet_clear` | state | Debounced inlet-clear input |
| `mix_uniform` | state | Vision pin or dashboard uniformity verdict |
| `elapsed_s` | number | Seconds since the current experiment started |
| `event` | event | State transitions and warnings |

There are 19 unique outgoing topics, below the MicroLab library limit of 20.
Each regular telemetry frame contains 18 writes. The remaining queue space is
used for transition events.
